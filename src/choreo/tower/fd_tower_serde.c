#include "fd_tower_serde.h"
#include "fd_tower.h"

#define SHORTVEC 0

#define SER( T, name ) do {                                                                 \
    if( FD_UNLIKELY( off+sizeof(T)>buf_max ) ) {                                            \
      FD_LOG_WARNING(( "ser %s: overflow (off %lu > buf_max: %lu)", #name, off, buf_max )); \
      return -1;                                                                            \
    }                                                                                       \
    FD_STORE( T, buf+off, serde->name );                                                    \
    off += sizeof(T);                                                                       \
} while(0)

#define DE( T, name ) do {                                                               \
    if( FD_UNLIKELY( off+sizeof(T)>buf_sz ) ) {                                          \
      FD_LOG_WARNING(( "de %s: overflow (off %lu > buf_sz: %lu)", #name, off, buf_sz )); \
      return -1;                                                                         \
    }                                                                                    \
    serde->name = *(T const *)fd_type_pun_const( buf+off );                              \
    off += sizeof(T);                                                                    \
} while(0)

// static ulong
// ser_short_u16( uchar * dst, ushort src ) {
//   if     ( FD_LIKELY( src < 0x80UL   ) ) { *dst   = (uchar)  src;                                                                                          return 1; }
//   else if( FD_LIKELY( src < 0x4000UL ) ) { *dst++ = (uchar)((src&0x7FUL)|0x80UL); *dst++ = (uchar)(  src>>7);                                              return 2; }
//   else                                   { *dst++ = (uchar)((src&0x7FUL)|0x80UL); *dst++ = (uchar)(((src>>7)&0x7FUL)|0x80UL); *dst++ = (uchar)(src>>14UL); return 3; }
// }

// static ulong
// ser_var_int( uchar * dst, ulong src ) {
//   ulong off = 0;
//   while( FD_LIKELY( 1 ) ) {
//     if( FD_LIKELY( src < 0x80UL ) ) {
//       *(dst) = (uchar)src;
//       off   += 1;
//       return off;
//     }
//     *(dst+off) = (uchar)((src&0x7FUL)|0x80UL);
//     off       += 1;
//     src      >>= 7;
//   }
// }

static ulong
de_short_u16( ushort * dst, uchar const * src ) {
  if     ( FD_LIKELY( !(0x80U & src[0]) ) ) { *dst = (ushort)src[0];                                                                           return 1; }
  else if( FD_LIKELY( !(0x80U & src[1]) ) ) { *dst = (ushort)((ulong)(src[0]&0x7FUL) + (((ulong)src[1])<<7));                                  return 2; }
  else                                      { *dst = (ushort)((ulong)(src[0]&0x7FUL) + (((ulong)(src[1]&0x7FUL))<<7) + (((ulong)src[2])<<14)); return 3; }
}

static ulong
de_var_int( ulong * dst, uchar const * src ) {
  *dst = 0;
  ulong off = 0;
  ulong bit = 0;
  while( FD_LIKELY( bit < 64 ) ) {
    uchar byte = *(uchar const *)(src+off);
    off       += 1;
    *dst      |= (byte & 0x7FUL) << bit;
    if( FD_LIKELY( (byte & 0x80U) == 0U ) ) {
      if( FD_UNLIKELY( (*dst>>bit) != byte                ) ) FD_LOG_CRIT(( "de_varint" ));
      if( FD_UNLIKELY( byte==0U && (bit!=0U || *dst!=0UL) ) ) FD_LOG_CRIT(( "de_varint" ));
      return off;
    }
    bit += 7;
  }
  FD_LOG_CRIT(( "de_varint" ));
}

// fd_tower_sync_serde_t *
// fd_tower_sync_to( fd_tower_sync_serde_t * serde, uchar * buf, ulong buf_max, ulong * buf_sz ) {
//   ser->root         = &root;
//   ser->lockouts_cnt = (ushort)fd_tower_votes_cnt( tower );
//   ushort i          = 0;
//   ulong  prev       = root;
//   for( fd_tower_votes_iter_t iter = fd_tower_votes_iter_init( tower );
//                                    !fd_tower_votes_iter_done( tower, iter );
//                              iter = fd_tower_votes_iter_next( tower, iter ) ) {
//     fd_tower_vote_t const * vote        = fd_tower_votes_iter_ele_const( tower, iter );
//     ser->lockouts[i].offset             = vote->slot - prev;
//     ser->lockouts[i].confirmation_count = (uchar const *)fd_type_pun_const( &vote->conf );
//     i++;
//   }
//   ser->hash              = bank_hash;
//   ser->timestamp_option  = &option_some;
//   ser->timestamp         = &ts;
//   ser->block_id          = block_id;
//   return ser;
// }

// int
// fd_tower_sync_serialize( fd_tower_sync_serde_t * serde,
//                          uchar *                 buf,
//                          ulong                   buf_max,
//                          ulong *                 buf_sz ) {
//   ulong off = 0;
//   SER( ulong, root );
//   off += ser_short_u16( buf+off, serde->lockouts_cnt );
//   if( FD_UNLIKELY( serde->lockouts_cnt > FD_TOWER_VOTE_MAX ) ) {
//     FD_LOG_WARNING(( "lockouts_cnt > 31: %u", serde->lockouts_cnt ));
//     return -1;
//   }
//   for( ulong i = 0; i < fd_ulong_min( serde->lockouts_cnt, 31 ); i++ ) {
//     off += ser_var_int( buf+off, serde->lockouts[i].offset );
//     SER( uchar, lockouts[i].confirmation_count );
//   }
//   SER( fd_hash_t, hash             );
//   SER( uchar,     timestamp_option );
//   if( FD_LIKELY( serde->timestamp_option ) ) {
//     SER( long, timestamp );
//   }
//   SER( fd_hash_t, block_id );
//   *buf_sz = off;
//   return 0;
// }

int
fd_compact_tower_sync_deserialize( fd_compact_tower_sync_serde_t * serde,
                                   uchar const *                   buf,
                                   ulong                           buf_sz ) {
  ulong off = 0;
  DE( ulong, root );
  off += de_short_u16( &serde->lockouts_cnt, buf+off );
  if( FD_UNLIKELY( serde->lockouts_cnt > FD_TOWER_VOTE_MAX ) ) {
    FD_LOG_WARNING(( "lockouts_cnt > 31: %u", serde->lockouts_cnt ));
    return -1;
  }
  for( ulong i = 0; i < fd_ulong_min( serde->lockouts_cnt, 31 ); i++ ) {
    off += de_var_int( &serde->lockouts[i].offset, buf+off );
    DE( uchar, lockouts[i].confirmation_count );
  }
  DE( fd_hash_t, hash             );
  DE( uchar,     timestamp_option );
  if( FD_LIKELY( serde->timestamp_option ) ) {
    DE( long, timestamp );
  }
  DE( fd_hash_t, block_id );
  return 0;
}

// int
// fd_tower_checkpt( fd_tower_t const *      tower,
//                   ulong                   root,
//                   fd_tower_sync_serde_t * last_vote,
//                   uchar const             pubkey[static 32],
//                   fd_tower_sign_fn *      sign_fn,
//                   int                     fd,
//                   uchar *                 buf,
//                   ulong                   buf_max ) {

//   /* TODO check no invalid ptrs */

//   fd_tower_file_serde_t ser = { 0 };

//   uint   kind            = SERDE_KIND;
//   ulong  threshold_depth = THRESHOLD_DEPTH;
//   double threshold_size  = THRESHOLD_RATIO;

//   ser.kind            = &kind;
//   ser.threshold_depth = &threshold_depth;
//   ser.threshold_size  = &threshold_size;

//   fd_voter_v2_serde_t * voter_v2_ser = &ser.vote_state;

//   /* Agave defaults all fields except the actual tower votes and root
//      https://github.com/anza-xyz/agave/blob/v2.3.7/core/src/consensus/tower_state.rs#L118-L128 */

//   fd_pubkey_t pubkey_null            = { 0 };
//   voter_v2_ser->node_pubkey           = &pubkey_null;
//   voter_v2_ser->authorized_withdrawer = &pubkey_null;
//   uchar commission                   = 0;
//   voter_v2_ser->commission            = &commission;

//   ulong votes_cnt        = fd_tower_cnt( tower );
//   voter_v2_ser->votes_cnt = &votes_cnt;

//   ulong i = 0;
//   for( fd_tower_iter_t iter = fd_tower_iter_init( tower       );
//                                    !fd_tower_iter_done( tower, iter );
//                              iter = fd_tower_iter_next( tower, iter ) ) {
//     fd_tower_t const * vote              = fd_tower_iter_ele_const( tower, iter );
//     voter_v2_ser->votes[i].slot               = &vote->slot;
//     voter_v2_ser->votes[i].confirmation_count = (uint const *)fd_type_pun_const( &vote->conf );
//     i++;
//   }

//   uchar root_slot_option        = root == ULONG_MAX;
//   voter_v2_ser->root_slot_option = &root_slot_option;
//   voter_v2_ser->root_slot        = root_slot_option ? NULL : &root;

//   ulong authorized_voters_cnt        = 0;
//   voter_v2_ser->authorized_voters_cnt = &authorized_voters_cnt;

//   ulong start_epoch = 0;
//   ulong end_epoch   = 0;
//   for( ulong i = 0; i < 32; i++ ) {
//     voter_v2_ser->prior_voters.buf[i].pubkey      = &pubkey_null;
//     voter_v2_ser->prior_voters.buf[i].start_epoch = &start_epoch;
//     voter_v2_ser->prior_voters.buf[i].end_epoch   = &end_epoch;
//   }
//   ulong idx                           = 31;
//   voter_v2_ser->prior_voters.idx      = &idx;
//   uchar is_empty                      = 0;
//   voter_v2_ser->prior_voters.is_empty = &is_empty;

//   ulong epoch_credits_cnt         = 0;
//   voter_v2_ser->epoch_credits_cnt = &epoch_credits_cnt;

//   ulong slot                             = 0;
//   long  timestamp                        = 0;
//   voter_v2_ser->last_timestamp.slot      = &slot;
//   voter_v2_ser->last_timestamp.timestamp = &timestamp;

//   /* Copy the last vote (reused from the actual ) into the Tower */

//   uint last_vote_kind = SERDE_LAST_VOTE_KIND;
//   ser.last_vote_kind  = &last_vote_kind;
//   ser.last_vote       = *last_vote;

//   ulong last_timestamp_slot      = fd_tower_peek_tail_const( tower )->slot;
//   long  last_timestamp_timestamp = fd_log_wallclock() / (long)1e9;
//   ser.last_timestamp.slot        = &last_timestamp_slot;
//   ser.last_timestamp.timestamp   = &last_timestamp_timestamp;

//   int err;

//   ulong buf_sz; err = fd_tower_serialize( &ser, buf, buf_max, &buf_sz );
//   if( FD_UNLIKELY( err ) ) { FD_LOG_WARNING(( "fd_tower_serialize failed" )); return -1; }

//   ulong   off    = sizeof(uint) /* kind */ + FD_ED25519_SIG_SZ /* signature */ + sizeof(ulong) /* data_sz */;
//   uchar * sig    = buf + sizeof(uint);
//   uchar * msg    = buf + off;
//   ulong   msg_sz = buf_sz - off;

//   sign_fn( pubkey, sig, msg, msg_sz );

//   ser.signature = (fd_ed25519_sig_t const *)fd_type_pun_const( &buf );
//   ser.data_sz   = &msg_sz;

//   ulong wsz; err = fd_io_write( fd, buf, buf_sz, buf_sz, &wsz );
//   if( FD_UNLIKELY( err ) ) { FD_LOG_WARNING(( "fd_io_write failed: %s", strerror( err ) )); return -1; }

//   fsync( fd );

//   return 0;
// }

// int
// fd_tower_restore( fd_tower_t * tower,
//                   ulong *      root,
//                   long *       ts,
//                   uchar const  pubkey[static 32],
//                   int          fd,
//                   uchar *      buf,
//                   ulong        buf_max,
//                   ulong *      buf_sz ) {
//   int err = fd_io_sz( fd, buf_sz );
//   if( FD_UNLIKELY( err             ) ) { FD_LOG_WARNING(( "%s: %s", __func__, fd_io_strerror( err )                  )); return -1; }
//   if( FD_UNLIKELY( buf_max<*buf_sz ) ) { FD_LOG_WARNING(( "%s: buf_max %lu < buf_sz %lu", __func__, buf_max, *buf_sz )); return -1; }

//   ulong rsz; err = fd_io_read( fd, buf, *buf_sz, *buf_sz, &rsz );
//   if( FD_UNLIKELY( err<0        ) ) { FD_LOG_WARNING(( "%s: unexpected EOF", __func__                             )); return -1; }
//   if( FD_UNLIKELY( *buf_sz!=rsz ) ) { FD_LOG_WARNING(( "%s: read %lu bytes, expected %lu", __func__, rsz, *buf_sz )); return -1; }
//   if( FD_UNLIKELY( err>0        ) ) { FD_LOG_WARNING(( "%s: %s", __func__, fd_io_strerror( err )                  )); return -1; }

//   fd_tower_file_serde_t de = { 0 };
//   fd_tower_deserialize( buf, *buf_sz, &de );

//   uchar *       msg    = (uchar *)de.node_pubkey; /* signed data region begins at this field */
//   ulong         msg_sz = *de.data_sz;
//   uchar const * sig    = *de.signature;
//   fd_sha512_t sha[1];
//   err = fd_ed25519_verify( msg, msg_sz, sig, pubkey, sha );
//   if( FD_UNLIKELY( err!=FD_ED25519_SUCCESS                      ) ) { FD_LOG_WARNING(( "serialized tower failed sigverify: %s", fd_ed25519_strerror( err )             )); return -1; }
//   if( FD_UNLIKELY( 0!=memcmp( de.node_pubkey->uc, pubkey, 32 ) ) ) { FD_LOG_WARNING(( "node_pubkey does not match pubkey"                                             )); return -1; }
//   if( FD_UNLIKELY( *de.kind!=SERDE_KIND                        ) ) { FD_LOG_WARNING(( "serialized tower generated by too old agave version (required >= 2.3.7)"       )); return -1; }
//   if( FD_UNLIKELY( *de.threshold_depth!=THRESHOLD_DEPTH        ) ) { FD_LOG_WARNING(( "threshold_depth does not match THRESHOLD_DEPTH"                                )); return -1; }
//   if( FD_UNLIKELY( *de.threshold_size !=THRESHOLD_RATIO        ) ) { FD_LOG_WARNING(( "threshold_size does not match THRESHOLD_RATIO"                                 )); return -1; }
//   if( FD_UNLIKELY( *de.vote_state.votes_cnt > 31               ) ) { FD_LOG_WARNING(( "invalid votes_cnt %lu > 31", *de.vote_state.votes_cnt                         )); return -1; }
//   if( FD_UNLIKELY( *de.vote_state.authorized_voters_cnt > 31   ) ) { FD_LOG_WARNING(( "invalid authorized_voters_cnt %lu > 31", *de.vote_state.authorized_voters_cnt )); return -1; }
//   if( FD_UNLIKELY(  de.last_vote.lockouts_cnt > 31             ) ) { FD_LOG_WARNING(( "invalid lockouts_cnt %u > 31", de.last_vote.lockouts_cnt                      )); return -1; }

//   for( ulong i = 0; i < *de.vote_state.votes_cnt; i++ ) {
//     fd_tower_push_tail( tower, (fd_tower_t){ .slot = *de.vote_state.votes[i].slot, .conf = *de.vote_state.votes[i].confirmation_count } );
//   }
//   *root = *de.vote_state.root_slot_option ? *de.vote_state.root_slot : ULONG_MAX;
//   *ts   = *de.last_timestamp.timestamp;

//   return 0;
// }

// int
// fd_tower_serialize( fd_tower_file_serde_t * ser,
//                     uchar *            buf,
//                     ulong              buf_max,
//                     ulong *            buf_sz ) {

//   if( FD_UNLIKELY( *ser->threshold_depth!=THRESHOLD_DEPTH      ) ) { FD_LOG_WARNING(( "threshold_depth does not match THRESHOLD_DEPTH"                                 )); return -1; }
//   if( FD_UNLIKELY( *ser->threshold_size !=THRESHOLD_RATIO      ) ) { FD_LOG_WARNING(( "threshold_size does not match THRESHOLD_RATIO"                                  )); return -1; }
//   if( FD_UNLIKELY( *ser->vote_state.votes_cnt > 31             ) ) { FD_LOG_WARNING(( "invalid votes_cnt %lu > 31", *ser->vote_state.votes_cnt                         )); return -1; }
//   if( FD_UNLIKELY( *ser->vote_state.authorized_voters_cnt > 31 ) ) { FD_LOG_WARNING(( "invalid authorized_voters_cnt %lu > 31", *ser->vote_state.authorized_voters_cnt )); return -1; }
//   if( FD_UNLIKELY(  ser->last_vote.lockouts_cnt > 31           ) ) { FD_LOG_WARNING(( "invalid lockouts_cnt %u > 31", ser->last_vote.lockouts_cnt                      )); return -1; }


//   ulong off = 0;

//   /* SavedTower::Current */

//   SER( uint,             kind                                       );
//   OFF( fd_ed25519_sig_t, signature                                  );
//   OFF( ulong,            data_sz                                    );
//   SER( fd_pubkey_t,      node_pubkey                                );
//   SER( ulong,            threshold_depth                            );
//   SER( double,           threshold_size                             );

//   /* VoteState1_14_11 */

//   SER( fd_pubkey_t,      vote_state.node_pubkey                     );
//   SER( fd_pubkey_t,      vote_state.authorized_withdrawer           );
//   SER( uchar,            vote_state.commission                      );
//   SER( ulong,            vote_state.votes_cnt                       );
//   for( ulong i=0; i < fd_ulong_min( *ser->vote_state.votes_cnt, 31 ); i++ ) {
//     SER( ulong,          vote_state.votes[i].slot                   );
//     SER( uint,           vote_state.votes[i].confirmation_count     );
//   }
//   SER( uchar,            vote_state.root_slot_option                );
//   if( FD_LIKELY( *ser->vote_state.root_slot_option ) ) {
//     SER( ulong,          vote_state.root_slot                       );
//   }
//   SER( ulong,            vote_state.authorized_voters_cnt           );
//   for( ulong i = 0; i < fd_ulong_min( *ser->vote_state.authorized_voters_cnt, 32 ); i++ ) {
//     SER( ulong,          vote_state.authorized_voters[i].epoch      );
//     SER( fd_pubkey_t,    vote_state.authorized_voters[i].pubkey     );
//   }
//   for( ulong i = 0; i < 32; i++ ) {
//     SER( fd_pubkey_t,    vote_state.prior_voters.buf[i].pubkey      );
//     SER( ulong,          vote_state.prior_voters.buf[i].start_epoch );
//     SER( ulong,          vote_state.prior_voters.buf[i].end_epoch   );
//   }
//   SER( ulong,            vote_state.prior_voters.idx                );
//   SER( uchar,            vote_state.prior_voters.is_empty           );
//   SER( ulong,            vote_state.epoch_credits_cnt               );
//   for( ulong i = 0; i < fd_ulong_min( *ser->vote_state.epoch_credits_cnt, 32 ); i++ ) {
//     SER( ulong,          vote_state.epoch_credits[i].epoch          );
//     SER( ulong,          vote_state.epoch_credits[i].credits        );
//     SER( ulong,          vote_state.epoch_credits[i].prev_credits   );
//   }
//   SER( ulong,            vote_state.last_timestamp.slot             );
//   SER( long,             vote_state.last_timestamp.timestamp        );

//   /* VoteTransaction::TowerSync */

//   SER( uint,             last_vote_kind                             );
//   SER( ulong,            last_vote.root                             );
//   off += ser_short_vec_cnt( buf+off, ser->last_vote.lockouts_cnt );
//   for( ulong i = 0; i < fd_ulong_min( ser->last_vote.lockouts_cnt, 31 ); i++ ) {
//     off += ser_varint( buf+off, ser->last_vote.lockouts[i].offset );
//     SER( uchar,          last_vote.lockouts[i].confirmation_count   );
//   }
//   SER( fd_hash_t,        last_vote.hash                             );
//   SER( uchar,            last_vote.timestamp_option                 );
//   if( FD_LIKELY( *ser->last_vote.timestamp_option ) ) {
//     SER( long,           last_vote.timestamp                        );
//   }
//   SER( fd_hash_t,        last_vote.block_id                         );

//   /* BlockTimestamp */

//   SER( ulong,            last_timestamp.slot                        );
//   SER( long,             last_timestamp.timestamp                   );

//   #undef SER
//   #undef OFF

//   *buf_sz = off;

//   return 0;
// }

// int
// fd_tower_deserialize( uchar *            buf,
//                       ulong              buf_sz,
//                       fd_tower_file_serde_t * de ) {

//   ulong off = 0;

//   /* SavedTower::Current */

//   DE( uint,             kind                                       );
//   DE( fd_ed25519_sig_t, signature                                  );
//   DE( ulong,            data_sz                                    );
//   DE( fd_pubkey_t,      node_pubkey                                );
//   DE( ulong,            threshold_depth                            );
//   DE( double,           threshold_size                             );

//   /* VoteState1_14_11 */

//   DE( fd_pubkey_t,      vote_state.node_pubkey                     );
//   DE( fd_pubkey_t,      vote_state.authorized_withdrawer           );
//   DE( uchar,            vote_state.commission                      );
//   DE( ulong,            vote_state.votes_cnt                       );
//   for( ulong i=0; i < fd_ulong_min( *de->vote_state.votes_cnt, 31 ); i++ ) {
//     DE( ulong,          vote_state.votes[i].slot                   );
//     DE( uint,           vote_state.votes[i].confirmation_count     );
//   }
//   DE( uchar,            vote_state.root_slot_option                );
//   if( FD_LIKELY( *de->vote_state.root_slot_option ) ) {
//     DE( ulong,          vote_state.root_slot                       );
//   }
//   DE( ulong,            vote_state.authorized_voters_cnt           );
//   for( ulong i = 0; i < fd_ulong_min( *de->vote_state.authorized_voters_cnt, 32 ); i++ ) {
//     DE( ulong,          vote_state.authorized_voters[i].epoch      );
//     DE( fd_pubkey_t,    vote_state.authorized_voters[i].pubkey     );
//   }
//   for( ulong i = 0; i < 32; i++ ) {
//     DE( fd_pubkey_t,    vote_state.prior_voters.buf[i].pubkey      );
//     DE( ulong,          vote_state.prior_voters.buf[i].start_epoch );
//     DE( ulong,          vote_state.prior_voters.buf[i].end_epoch   );
//   }
//   DE( ulong,            vote_state.prior_voters.idx                );
//   DE( uchar,            vote_state.prior_voters.is_empty           );
//   DE( ulong,            vote_state.epoch_credits_cnt               );
//   for( ulong i = 0; i < fd_ulong_min( *de->vote_state.epoch_credits_cnt, 32 ); i++ ) {
//     DE( ulong,          vote_state.epoch_credits[i].epoch          );
//     DE( ulong,          vote_state.epoch_credits[i].credits        );
//     DE( ulong,          vote_state.epoch_credits[i].prev_credits   );
//   }
//   DE( ulong,            vote_state.last_timestamp.slot             );
//   DE( long,             vote_state.last_timestamp.timestamp        );

//   /* VoteTransaction::TowerSync */

//   DE( uint,             last_vote_kind                             );
//   DE( ulong,            last_vote.root                             );
//   off += de_short_vec_cnt( &de->last_vote.lockouts_cnt, buf+off );
//   for( ulong i = 0; i < fd_ulong_min( de->last_vote.lockouts_cnt, 31 ); i++ ) {
//     off += de_varint( &de->last_vote.lockouts[i].offset, buf+off );
//     DE( uchar,          last_vote.lockouts[i].confirmation_count   );
//   }
//   DE( fd_hash_t,        last_vote.hash                             );
//   DE( uchar,            last_vote.timestamp_option                 );
//   if( FD_LIKELY( *de->last_vote.timestamp_option ) ) {
//     DE( long,           last_vote.timestamp                        );
//   }
//   DE( fd_hash_t,        last_vote.block_id                         );

//   /* BlockTimestamp */

//   DE( ulong,            last_timestamp.slot                        );
//   DE( long,             last_timestamp.timestamp                   );

//   #undef DE

//   return 0;
// }
