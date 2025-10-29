#ifndef HEADER_fd_src_flamenco_runtime_tests_flatbuffers_fd_sol_compat_flatbuffers_h
#define HEADER_fd_src_flamenco_runtime_tests_flatbuffers_fd_sol_compat_flatbuffers_h

/* fd_sol_compat_abi.h provides a public stable ABI exposed in a shared
   library.  Fuzzing / testing engines (such as solfuzz) can use these
   to invoke Firedancer SVM components.

   General usage is like this:

     sol_compat_init()  -- Allocates an anonymous shared memory workspace
     for each input {
       sol_compat_instr_execute_v2() -- Run a test vector
     }
     sol_compat_fini()  -- Releases all resources back to the kernel

   Note that sol_compat usage relies on global variables, thus does not
   support multiple sessions or multi-threading. */

#include "../../../fd_flamenco_base.h"
#include "flatcc/flatcc_flatbuffers.h"

#define SOL_COMPAT_NS(x) FLATBUFFERS_WRAP_NAMESPACE(fd_org_solana_sealevel_v2, x)

/* Execution API */

FD_PROTOTYPES_BEGIN

/* The 'execute_v2' methods execute a single input against an Firedancer
   SVM component.  in points to a byte array of in_sz bytes containing a
   FlatBuffers-encoded input message.  out points to a byte array that
   the method will write the FlatBuffers-encoded output message to.  The
   caller sets *out_sz to the capacity of the out buffer.  On return,
   *out_sz contains the serialized size of the output message
   (guaranteed to be <= capacity). */

// int
// sol_compat_instr_execute_v2( uchar *       out,
//                              ulong *       out_sz,
//                              uchar const * in,
//                              ulong         in_sz );

// int
// sol_compat_txn_execute_v2( uchar *       out,
//                            ulong *       out_sz,
//                            uchar const * in,
//                            ulong         in_sz );

// int
// sol_compat_block_execute_v2( uchar *       out,
//                              ulong *       out_sz,
//                              uchar const * in,
//                              ulong         in_sz );

// int
// sol_compat_elf_loader_v2( uchar *       out,
//                           ulong *       out_sz,
//                           uchar const * in,
//                           ulong         in_sz );

// int
// sol_compat_vm_syscall_execute_v2( uchar *       out,
//                                   ulong *       out_sz,
//                                   uchar const * in,
//                                   ulong         in_sz );

// int
// sol_compat_vm_interp_v2( uchar *       out,
//                          ulong *       out_sz,
//                          uchar const * in,
//                          ulong         in_sz );

FD_PROTOTYPES_END

#undef SOL_COMPAT_NS
#endif /* HEADER_fd_src_flamenco_runtime_tests_flatbuffers_fd_sol_compat_flatbuffers_h */
