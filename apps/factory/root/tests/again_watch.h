#ifndef APPS_FACTORY_ROOT_TESTS_AGAIN_WATCH_H
#define APPS_FACTORY_ROOT_TESTS_AGAIN_WATCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/simproc/simproc.h"

enum { AGAIN_WATCH_STEPS = 256, AGAIN_WATCH_WORDS = 4096, AGAIN_WATCH_LETTERS = 128 };

void again_watch_reset(const char *secret);
__attribute__((warn_unused_result)) const pproc_sys_t *again_watch_table(void);
__attribute__((warn_unused_result)) const char *again_watch_steps(void);
__attribute__((warn_unused_result)) uint32_t again_watch_count(char letter);
__attribute__((warn_unused_result)) const char *again_watch_words(char letter);
__attribute__((warn_unused_result)) uint32_t again_watch_leaks(void);
void again_watch_cut(void);

#endif
