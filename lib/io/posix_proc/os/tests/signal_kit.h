#ifndef POSIX_PROC_OS_TESTS_SIGNAL_KIT_H
#define POSIX_PROC_OS_TESTS_SIGNAL_KIT_H

#include <stdint.h>

__attribute__((warn_unused_result)) int32_t pproc_sigkit_install_counter(void);
__attribute__((warn_unused_result)) int32_t pproc_sigkit_set_default(void);
__attribute__((warn_unused_result)) int32_t pproc_sigkit_drain_pending(void);
__attribute__((warn_unused_result)) int32_t pproc_sigkit_restore_action(void);
__attribute__((warn_unused_result)) int32_t pproc_sigkit_count(void);
void pproc_sigkit_reset_count(void);
__attribute__((warn_unused_result)) int32_t pproc_sigkit_unblock_outer(void);
__attribute__((warn_unused_result)) int32_t pproc_sigkit_restore_outer(void);
__attribute__((warn_unused_result)) int32_t pproc_sigkit_block_inner(void);
__attribute__((warn_unused_result)) int32_t pproc_sigkit_restore_inner(void);
__attribute__((warn_unused_result)) int32_t pproc_sigkit_is_pending(void);
__attribute__((warn_unused_result)) int32_t pproc_sigkit_is_blocked(void);

#endif
