#ifndef LIB_DRV_BOXRUN_TESTS_RUNKIT_H
#define LIB_DRV_BOXRUN_TESTS_RUNKIT_H

#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

#include "ctest/ctest.h"
#include "lib/fmt/attemptfile/attemptfile.h"

enum { RUNKIT_PATH = 512, RUNKIT_TEXT = 4096, RUNKIT_WALL_MS = 4000, RUNKIT_LONG_MS = 20000 };

typedef struct runkit {
    char folder[RUNKIT_PATH];
    char text[RUNKIT_TEXT];
} runkit;

runkit *runkit_begin(ctest_t *test);
void runkit_finish(ctest_t *test);
void runkit_order(ctest_t *test, const char *word, const char *script);
void runkit_put(ctest_t *test, const char *name, const void *bytes, size_t count);
void runkit_put_number(ctest_t *test, const char *name, uint64_t number);
void runkit_remove(const char *name);
bool runkit_there(const char *name);
const char *runkit_read(const char *name);
bool runkit_wait_for(const char *name);
bool runkit_end(const char *word, attemptfile_end *end);
int32_t runkit_hold(const char *name);
bool runkit_lock_is_free(const char *word);
int32_t runkit_run(const char *call, const char *word);
int32_t runkit_call(const char *call, const char *word);
pid_t runkit_caller(const char *call, const char *word, int32_t *code);
bool runkit_all_gone(void);
pid_t runkit_child_of(pid_t process);
const char *runkit_path(const char *name);
uint64_t runkit_time(void);
int64_t runkit_kill(pid_t process, int32_t signal_number);
void runkit_pause(uint32_t microseconds);

#endif
