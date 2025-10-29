#include "../fd_solfuzz.h"
#include "../fd_solfuzz_private.h"
#define _GNU_SOURCE
#include "fd_sol_compat_flatbuffers.h"
#include "../fd_sol_compat.h"

#include "../../fd_executor_err.h"
#include "../../capture/fd_solcap_writer.h"
#include "../../../ballet/shred/fd_shred.h"

#include "generated/block_reader.h"
#include "generated/elf_reader.h"
#include "generated/invoke_reader.h"
#include "generated/shred_reader.h"
#include "generated/vm_reader.h"
#include "generated/txn_reader.h"
#include "generated/type_reader.h"

#include <assert.h>
#include <errno.h>
#include <stdio.h>

/*
 * execute_v2
 */

// int
// sol_compat_instr_execute_v2( uchar *       out,
//                              ulong *       out_sz,
//                              uchar const * in,
//                              ulong         in_sz ) {
//   SOL_COMPAT_NS(InstrContext) input[1] = {0};
//   void * res = sol_compat_decode_lenient( &input, in, in_sz, &fd_exec_test_instr_context_t_msg );
//   if( FD_UNLIKELY( !res ) ) return 0;

//   int ok = 0;
//   fd_spad_push( runner->spad );
//   void * output = NULL;
//   fd_solfuzz_execute_wrapper( runner, input, &output, fd_solfuzz_instr_run );
//   if( output ) {
//     ok = !!sol_compat_encode( out, out_sz, output, &fd_exec_test_instr_effects_t_msg );
//   }
//   fd_spad_pop( runner->spad );

//   pb_release( &fd_exec_test_instr_context_t_msg, input );
//   return ok;
// }

// int
// sol_compat_txn_execute_v1( uchar *       out,
//                            ulong *       out_sz,
//                            uchar const * in,
//                            ulong         in_sz ) {
//   fd_exec_test_txn_context_t input[1] = {0};
//   void * res = sol_compat_decode_lenient( &input, in, in_sz, &fd_exec_test_txn_context_t_msg );
//   if( FD_UNLIKELY( !res ) ) return 0;

//   int ok = 0;
//   fd_spad_push( runner->spad );
//   void * output = NULL;
//   fd_solfuzz_execute_wrapper( runner, input, &output, fd_solfuzz_txn_run );
//   if( output ) {
//     ok = !!sol_compat_encode( out, out_sz, output, &fd_exec_test_txn_result_t_msg );
//   }
//   fd_spad_pop( runner->spad );

//   pb_release( &fd_exec_test_txn_context_t_msg, input );
//   return ok;
// }

// int
// sol_compat_block_execute_v1( uchar *       out,
//                              ulong *       out_sz,
//                              uchar const * in,
//                              ulong         in_sz ) {
//   fd_exec_test_block_context_t input[1] = {0};
//   void * res = sol_compat_decode_lenient( &input, in, in_sz, &fd_exec_test_block_context_t_msg );
//   if( FD_UNLIKELY( !res ) ) return 0;

//   fd_spad_push( runner->spad );
//   int ok = 0;
//   void * output = NULL;
//   fd_solfuzz_execute_wrapper( runner, input, &output, fd_solfuzz_block_run );
//   if( output ) {
//     ok = !!sol_compat_encode( out, out_sz, output, &fd_exec_test_block_effects_t_msg );
//   }
//   fd_spad_pop( runner->spad );

//   pb_release( &fd_exec_test_block_context_t_msg, input );
//   return ok;
// }

int
sol_compat_elf_loader_v1( uchar *       out,
                          ulong *       out_sz,
                          uchar const * in,
                          ulong         in_sz ) {
  SOLFUZZ_NS(ElfLoaderCtx_ref_t) input[1] = {0};
  void * res = sol_compat_decode( &input, in, in_sz, &fd_exec_test_elf_loader_ctx_t_msg );
  if( FD_UNLIKELY( !res ) ) return 0;

  fd_spad_push( runner->spad );
  int ok = 0;
  void * output = NULL;
  fd_solfuzz_execute_wrapper( runner, input, &output, fd_solfuzz_elf_loader_run );
  if( output ) {
    ok = !!sol_compat_encode( out, out_sz, output, &fd_exec_test_elf_loader_effects_t_msg );
  }
  fd_spad_pop( runner->spad );

  pb_release( &fd_exec_test_elf_loader_ctx_t_msg, input );
  return ok;
}

// int
// sol_compat_vm_syscall_execute_v1( uchar *       out,
//                                   ulong *       out_sz,
//                                   uchar const * in,
//                                   ulong         in_sz ) {
//   fd_exec_test_syscall_context_t input[1] = {0};
//   void * res = sol_compat_decode_lenient( &input, in, in_sz, &fd_exec_test_syscall_context_t_msg );
//   if( FD_UNLIKELY( !res ) ) return 0;

//   fd_spad_push( runner->spad );
//   int ok = 0;
//   void * output = NULL;
//   fd_solfuzz_execute_wrapper( runner, input, &output, fd_solfuzz_syscall_run );
//   if( output ) {
//     ok = !!sol_compat_encode( out, out_sz, output, &fd_exec_test_syscall_effects_t_msg );
//   }
//   fd_spad_pop( runner->spad );

//   pb_release( &fd_exec_test_syscall_context_t_msg, input );
//   return ok;
// }

// int
// sol_compat_vm_interp_v1( uchar *       out,
//                          ulong *       out_sz,
//                          uchar const * in,
//                          ulong         in_sz ) {
//   fd_exec_test_syscall_context_t input[1] = {0};
//   void * res = sol_compat_decode_lenient( &input, in, in_sz, &fd_exec_test_syscall_context_t_msg );
//   if( FD_UNLIKELY( !res ) ) return 0;

//   fd_spad_push( runner->spad );
//   int ok = 0;
//   void * output = NULL;
//   fd_solfuzz_execute_wrapper( runner, input, &output, fd_solfuzz_vm_interp_run );
//   if( output ) {
//     ok = !!sol_compat_encode( out, out_sz, output, &fd_exec_test_syscall_effects_t_msg );
//   }
//   fd_spad_pop( runner->spad );

//   pb_release( &fd_exec_test_syscall_context_t_msg, input );
//   return ok;
// }
