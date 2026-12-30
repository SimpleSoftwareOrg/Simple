#ifndef LIB_FMT_KERNKEYS_KERNKEYS_H
#define LIB_FMT_KERNKEYS_KERNKEYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { KERNKEYS_CPUS_MAX = 1024, KERNKEYS_CPUS_OF_WORD = 64, KERNKEYS_CPU_WORDS = KERNKEYS_CPUS_MAX / KERNKEYS_CPUS_OF_WORD };

typedef struct kernlimit {
    uint64_t amount;
    uint64_t period_us;
    bool none;
} kernlimit;

typedef struct kerncpus {
    uint64_t word[KERNKEYS_CPU_WORDS];
    uint32_t count;
} kerncpus;

__attribute__((warn_unused_result)) bool kernkeys_find(core_str_t text, core_str_t key, uint64_t *value);
__attribute__((warn_unused_result)) bool kernkeys_pressure(core_str_t text, core_str_t kind, uint64_t *total_us);
__attribute__((warn_unused_result)) bool kernkeys_limit(core_str_t text, kernlimit *limit);
__attribute__((warn_unused_result)) bool kernkeys_cpus(core_str_t text, kerncpus *set);
__attribute__((warn_unused_result)) bool kernkeys_own_group(core_str_t text, core_str_t *path);

#endif
