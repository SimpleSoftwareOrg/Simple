#ifndef LIB_DRV_BOXKEEP_SRC_BOXKEEP_PARTS_H
#define LIB_DRV_BOXKEEP_SRC_BOXKEEP_PARTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/boxkeep/boxkeep.h"

enum { BOXKEEP_PIECES = 16, BOXKEEP_FILE_MODE = 384, BOXKEEP_NOT_STARTED_CODE = 127, BOXKEEP_SIGNAL_CODE = 128 };

typedef enum boxkeep_presence { BOXKEEP_ABSENT = 0, BOXKEEP_PRESENT, BOXKEEP_UNKNOWN } boxkeep_presence;

uint64_t boxkeep_now(const boxkeep *keep);
boxkeep_presence boxkeep_look(const boxkeep *keep, const char *name);
ports_kfs_err_t boxkeep_load(boxkeep *keep, const char *name, core_str_t *text);
bool boxkeep_store(const boxkeep *keep, const char *name, const void *bytes, size_t count);
void boxkeep_release(boxkeep *keep);
void boxkeep_launch(boxkeep *keep);
void boxkeep_fail(boxkeep *keep, uint64_t now_ms);
bool boxkeep_save(boxkeep *keep, uint64_t now_ms, bool all);
bool boxkeep_finish(boxkeep *keep, uint64_t now_ms);
uint32_t boxkeep_until(uint32_t wait_ms, uint64_t due_ms, uint64_t now_ms);
void boxkeep_limit_begin(boxkeep *keep);
void boxkeep_limit(boxkeep *keep);
uint32_t boxkeep_limit_wait(const boxkeep *keep, uint32_t wait_ms);

#endif
