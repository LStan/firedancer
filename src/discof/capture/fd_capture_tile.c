#include "../../disco/topo/fd_topo.h"
#include "../../util/pod/fd_pod.h"
#include "../../util/log/fd_log.h"
#include "../../tango/dcache/fd_dcache.h"
#include "../../tango/fd_tango_base.h"

#include <stdio.h>
#include <stdlib.h>

#include "../../flamenco/runtime/context/fd_capture_ctx.h"
#include "../../flamenco/capture/fd_solcap_writer.h"


/* The capture context tile is responsible for managing capture context
   for debugging runtime execution.

   The tile is enabled when capture context is enabled in the config.

   ```
   [capture]
    solcap_capture = "/path/to/filename.solcap.pcapng"
   ```

   When enabled, the each tile that writes to solcap will initalize
   a mcache/dcache pair to use as a shared buffer to communicate with
   the capture tile. Each tile that requires solcap writes will declare
   their own capture context to pass into runtime execution or post
   execution to write to the buffer via API's provided in the capture
   context and notify the capture tile. The capture tile will then
   process the messages from the link and write out to the file.

   More information about capture context in fd_capture_ctx.h

   Capture Tile:

   The capture tile is intialized with the incoming links from the
   topology, for each tile that requires solcap writes. The handling for
   messages is slightly altered from that of the normal stem run loop.

   The messages sent to the capture tile are bounded by the size of the
   10mb (size of account data) + (much smaller) header information. In
   order to handle the larger messages in an efficient manner,
   the tile providing the data will send the data in chunks of at most
   128kb, on a link ~4mb. This is in order to avoid cache trashing. This
   is done by using a custom input selection control to shuffle the
   incoming frags and origin in-link only if the current message has
   been read completely using the SOM/EOM flags.
*/

struct __attribute__((packed)) fd_capture_tile_ctx {
  ulong tile_idx;

  ulong msg_idx;
  ushort msg_set_sig;
  ulong msg_set_slot;
  uint32_t block_len;

  /* Capture context management */
  fd_capture_ctx_t * capture_ctx;
  fd_capture_link_t * capctx_buf;

  FILE * file;

  /* Incoming links for mcache/dcache processing */
  struct {
    fd_wksp_t * mem;
    ulong      chunk0;
    ulong      wmark;
    ulong      mtu;
  } in[32];
  ulong in_cnt;

  /* Custom input selection control */
  int advance_link;

};

typedef struct fd_capture_tile_ctx fd_capture_tile_ctx_t;


FD_FN_CONST static inline ulong
scratch_align( void ) {
  return 128UL;
}

FD_FN_PURE static inline ulong
scratch_footprint( fd_topo_tile_t const * tile ) {
  (void)tile;
  ulong l = FD_LAYOUT_INIT;
  l = FD_LAYOUT_APPEND ( l, alignof(fd_capture_tile_ctx_t), sizeof(fd_capture_tile_ctx_t) );
  l = FD_LAYOUT_APPEND ( l, fd_capture_ctx_align(),         fd_capture_ctx_footprint() );
  return FD_LAYOUT_FINI( l, scratch_align() );
}

/*
  fd_capctx_buf_process_msg is responsible for processing the message
  from the shared buffer. It writes the message to the solcap file using
  the solcap writer API's.
*/
uint32_t
fd_capctx_buf_process_msg(fd_capture_ctx_t * capture_ctx,
                          fd_solcap_buf_msg_t * msg_hdr,
                          char *              actual_data ) {
  uint32_t block_len = 0;
    switch ( msg_hdr->sig ) {
    case SOLCAP_WRITE_ACCOUNT_HDR:
      {
        fd_solcap_account_update_hdr_t * account_update = (fd_solcap_account_update_hdr_t *)actual_data;
        block_len = fd_solcap_write_account_hdr( capture_ctx->capture, msg_hdr, account_update );
        break;
      }
    case SOLCAP_WRITE_ACCOUNT_DATA:
      {
        ulong msg_sz = *(ulong *)actual_data;
        actual_data += sizeof(ulong);
        block_len = fd_solcap_write_account_data( capture_ctx->capture, actual_data, msg_sz );
        break;
      }
    case SOLCAP_WRITE_BANK_PREIMAGE:
      {
        fd_solcap_bank_preimage_t * bank_preimage = (fd_solcap_bank_preimage_t *)actual_data;
        block_len = fd_solcap_write_bank_preimage( capture_ctx->capture, msg_hdr, bank_preimage );
        break;
      }
    default:
      FD_LOG_ERR(( "Unknown signal: %d", msg_hdr->sig ));
      break;
  }
  return block_len;
}

static inline int
returnable_frag( fd_capture_tile_ctx_t * ctx,
                 ulong               in_idx,
                 ulong               seq,
                 ulong               sig,
                 ulong               chunk,
                 ulong               sz,
                 ulong               ctl,
                 ulong               tsorig,
                 ulong               tspub,
                 fd_stem_context_t * stem ) {
  (void)seq;
  (void)sig;
  (void)ctl;
  (void)tsorig;
  (void)tspub;
  (void)stem;

  if( FD_UNLIKELY( in_idx >= ctx->in_cnt ) ) return 0;

  if( FD_UNLIKELY( chunk < ctx->in[in_idx].chunk0 || chunk > ctx->in[in_idx].wmark || sz > ctx->in[in_idx].mtu ) ) {
    return 0;
  }

  uchar const * data = fd_chunk_to_laddr_const( ctx->in[in_idx].mem, chunk );

  int som = fd_frag_meta_ctl_som(ctl);
  int eom = fd_frag_meta_ctl_eom(ctl);

  fd_solcap_buf_msg_t msg_hdr_storage;
  fd_solcap_buf_msg_t * msg_hdr = NULL;
  char * actual_data;
  if( som ) {
    msg_hdr = (fd_solcap_buf_msg_t *)data;
    actual_data = (char *)(data + sizeof(fd_solcap_buf_msg_t));
    ctx->msg_set_slot = msg_hdr->slot;
    ctx->msg_set_sig = SOLCAP_SIG_MAP(msg_hdr->sig);
  } else {
    msg_hdr_storage.sig = ctx->msg_set_sig;
    msg_hdr_storage.slot = ctx->msg_set_slot;
    msg_hdr_storage.txn_idx = 0; /* Not used for continuation fragments */
    msg_hdr = &msg_hdr_storage;
    actual_data = (char *)data;
  }

  uint32_t block_len = fd_capctx_buf_process_msg( ctx->capture_ctx, msg_hdr, actual_data );

  if (som) {
    ctx->block_len = block_len;
  }

  /* If message you receive has the eom flag, write footer */
  if (eom) {
    fd_solcap_write_ftr( ctx->capture_ctx->capture, ctx->block_len );

    if (ctx->msg_set_sig == SOLCAP_WRITE_BANK_PREIMAGE) {
      fflush(ctx->file);
    }

    ctx->msg_idx = 0;
    ctx->block_len = 0;
    ctx->msg_set_sig = 0;
    ctx->msg_set_slot = 0;
    /* ONLY the tile turns ON advance_link (when EOM is received) */
    ctx->advance_link = 1;
  } else {
    ctx->msg_idx++;
    ctx->advance_link = 0;
    /* advance_link stays OFF */
  }

  return 0;
}

static void
privileged_init( fd_topo_t *      topo,
                 fd_topo_tile_t * tile ) {

  void * scratch = fd_topo_obj_laddr( topo, tile->tile_obj_id );
  FD_SCRATCH_ALLOC_INIT( l, scratch );
  fd_capture_tile_ctx_t * ctx = FD_SCRATCH_ALLOC_APPEND( l, alignof(fd_capture_tile_ctx_t), sizeof(fd_capture_tile_ctx_t) );
  void * _capture_ctx         = FD_SCRATCH_ALLOC_APPEND( l, fd_capture_ctx_align(),         fd_capture_ctx_footprint() );

  ctx->tile_idx = tile->kind_id;

  ctx->capture_ctx = fd_capture_ctx_join( fd_capture_ctx_new( _capture_ctx ) );
  FD_TEST( ctx->capture_ctx );

  ctx->file = fopen( tile->capctx.solcap_capture, "w+" );
  FD_TEST( ctx->file );
  FD_TEST( ctx->capture_ctx->capture );

  ctx->capture_ctx->solcap_start_slot = 0UL;
  fd_solcap_writer_init( ctx->capture_ctx->capture, ctx->file );

  ctx->advance_link = 1;  /* Start open will chose to advance or not after processing first EOM */
  ctx->msg_idx = 0UL;
  ctx->msg_set_sig = 0U;
  ctx->msg_set_slot = 0UL;
  ctx->block_len = 0U;

  ctx->in_cnt = 0UL;
  FD_TEST( tile->in_cnt <= 32UL );
  for( ulong i = 0UL; i < tile->in_cnt; i++ ) {
    fd_topo_link_t * link = &topo->links[ tile->in_link_id[ i ] ];
    fd_topo_wksp_t * wksp = &topo->workspaces[ topo->objs[ link->dcache_obj_id ].wksp_id ];

    ctx->in[ctx->in_cnt].mem    = wksp->wksp;
    ctx->in[ctx->in_cnt].chunk0 = fd_dcache_compact_chunk0( wksp->wksp, link->dcache );
    ctx->in[ctx->in_cnt].wmark  = fd_dcache_compact_wmark( wksp->wksp, link->dcache, link->mtu );
    ctx->in[ctx->in_cnt].mtu    = link->mtu;
    ctx->in_cnt++;
  }
  ulong scratch_top = FD_SCRATCH_ALLOC_FINI( l, scratch_align() );

  if( FD_UNLIKELY( scratch_top > (ulong)scratch + scratch_footprint( tile ) ) )
    FD_LOG_ERR(( "scratch overflow %lu %lu %lu", scratch_top - (ulong)scratch - scratch_footprint( tile ), scratch_top, (ulong)scratch + scratch_footprint( tile ) ));

}

#define STEM_BURST (1UL)
#define STEM_LAZY  (50UL)

#define STEM_CUSTOM_INPUT_SELECTION 1
#define STEM_CUSTOM_INPUT_ADVANCE_FLAG(ctx) ((ctx)->advance_link)

#define STEM_CALLBACK_CONTEXT_TYPE  fd_capture_tile_ctx_t
#define STEM_CALLBACK_CONTEXT_ALIGN alignof(fd_capture_tile_ctx_t)

#define STEM_CALLBACK_RETURNABLE_FRAG returnable_frag

#include "../../disco/stem/fd_stem.c"

fd_topo_run_tile_t fd_tile_captur = {
  .name                     = "captur",
  .scratch_align            = scratch_align,
  .scratch_footprint        = scratch_footprint,
  .privileged_init          = privileged_init,
  .run                      = stem_run
};
