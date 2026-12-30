#ifndef LIB_SIM_SIMFS_TESTS_SIMFS_TAP_H
#define LIB_SIM_SIMFS_TESTS_SIMFS_TAP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"

enum {
    SIMFS_TAP_ANY = 0,
    SIMFS_TAP_READ_ALL = 1,
    SIMFS_TAP_READ_AT = 2,
    SIMFS_TAP_REPLACE = 3,
    SIMFS_TAP_REMOVE = 4,
    SIMFS_TAP_LIST = 5,
    SIMFS_TAP_FREE = 6
};

typedef struct simfs_tap {
    ports_kfs_t base;
    ports_kfs_ops_t ops;
    uint32_t fail_kind;
    uint32_t fail_at;
    uint32_t seen;
    uint32_t name_len;
    uint32_t lists;
    uint32_t removes;
    bool after;
    bool no_space;
    bool probe_only;
    bool fail_lists;
    bool fail_removes;
    bool empty_more;
    bool hit;
} simfs_tap;

__attribute__((warn_unused_result)) ports_kfs_t simfs_tap_port(simfs_tap *tap, ports_kfs_t base);

#endif
