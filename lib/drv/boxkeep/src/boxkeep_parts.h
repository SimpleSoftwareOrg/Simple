#ifndef LIB_DRV_BOXKEEP_SRC_BOXKEEP_PARTS_H
#define LIB_DRV_BOXKEEP_SRC_BOXKEEP_PARTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/boxkeep/boxkeep.h"

enum { BOXKEEP_PIECES = 16, BOXKEEP_FILE_MODE = 384, BOXKEEP_NOT_STARTED_CODE = 127, BOXKEEP_SIGNAL_CODE = 128 };

typedef enum boxkeep_presence { BOXKEEP_ABSENT = 0, BOXKEEP_PRESENT, BOXKEEP_UNKNOWN } boxkeep_presence;

__attribute__((warn_unused_result)) uint64_t boxkeep_now(const boxkeep *keep);
__attribute__((warn_unused_result)) boxkeep_presence boxkeep_look(const boxkeep *keep, const char *name);
__attribute__((warn_unused_result)) ports_kfs_err_t boxkeep_load(boxkeep *keep, const char *name, core_str_t *text);
__attribute__((warn_unused_result)) bool boxkeep_store(const boxkeep *keep, const char *name, const void *bytes, size_t count);
void boxkeep_release(boxkeep *keep);
__attribute__((warn_unused_result)) int64_t boxkeep_folder(const boxkeep *keep);
__attribute__((warn_unused_result)) bool boxkeep_run(boxkeep *keep, pproc_t *process, char *const *words, int64_t folder);
void boxkeep_launch(boxkeep *keep);
__attribute__((warn_unused_result)) boxkeep_rc boxkeep_take(boxkeep *keep, const boxkeep_config *config, const attemptfile_key *key);
__attribute__((warn_unused_result)) boxkeep_rc boxkeep_check_order(boxkeep *keep);
__attribute__((warn_unused_result)) bool boxkeep_open_output(boxkeep *keep);
void boxkeep_clear_begin(boxkeep *keep, uint64_t now_ms, bool by_itself);
void boxkeep_clear_step(boxkeep *keep, uint64_t now_ms);
__attribute__((warn_unused_result)) uint32_t boxkeep_clear_wait(const boxkeep *keep, uint32_t wait_ms, uint64_t now_ms);
void boxkeep_fail(boxkeep *keep, uint64_t now_ms);
void boxkeep_save_step(boxkeep *keep, uint64_t now_ms, bool all);
__attribute__((warn_unused_result)) bool boxkeep_save(boxkeep *keep, uint64_t now_ms, bool all);
__attribute__((warn_unused_result)) bool boxkeep_finish(boxkeep *keep, uint64_t now_ms);
__attribute__((warn_unused_result)) uint32_t boxkeep_until(uint32_t wait_ms, uint64_t due_ms, uint64_t now_ms);
__attribute__((warn_unused_result)) uint64_t boxkeep_after(uint64_t now_ms, uint64_t span_ms);
void boxkeep_limit_begin(boxkeep *keep);
void boxkeep_limit(boxkeep *keep);
__attribute__((warn_unused_result)) uint32_t boxkeep_limit_wait(const boxkeep *keep, uint32_t wait_ms);

#endif
