#ifndef LIB_FMT_KERNKEYS_KERNKEYS_H
#define LIB_FMT_KERNKEYS_KERNKEYS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { KERNKEYS_CPUS_MAX = 1024, KERNKEYS_CPU_WORDS = KERNKEYS_CPUS_MAX / 64 };

typedef struct kernlimit {
    uint64_t amount;
    uint64_t period_us;
    bool none;
} kernlimit;

typedef struct kerncpus {
    uint64_t word[KERNKEYS_CPU_WORDS];
    uint32_t count;
} kerncpus;

bool kernkeys_find(core_str_t text, core_str_t key, uint64_t *value);
bool kernkeys_pressure(core_str_t text, core_str_t kind, uint64_t *total_us);
bool kernkeys_limit(core_str_t text, kernlimit *limit);
bool kernkeys_cpus(core_str_t text, kerncpus *set);
bool kernkeys_own_group(core_str_t text, core_str_t *path);

#endif
