#ifndef LIB_FMT_DESKPLAN_ADDRESS_DESKADDRESS_H
#define LIB_FMT_DESKPLAN_ADDRESS_DESKADDRESS_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"

enum {
    DESKADDRESS_HOST_MIN = 4,
    DESKADDRESS_HOST_MAX = 128,
    DESKADDRESS_LABEL_MAX = 63
};

typedef enum deskaddress_verdict {
    DESKADDRESS_GOOD = 0,
    DESKADDRESS_BAD_HOST,
    DESKADDRESS_BAD_WILDCARD
} deskaddress_verdict;

__attribute__((warn_unused_result)) deskaddress_verdict deskaddress_host(core_str_t host, size_t *bad_at);
__attribute__((warn_unused_result)) deskaddress_verdict deskaddress_host_pattern(core_str_t pattern, size_t *bad_at);
__attribute__((warn_unused_result)) bool deskaddress_is_wildcard(core_str_t pattern);
__attribute__((warn_unused_result)) bool deskaddress_is_test_host(core_str_t host);
__attribute__((warn_unused_result)) bool deskaddress_path(core_str_t path, size_t *bad_at);
__attribute__((warn_unused_result)) bool deskaddress_path_matches(core_str_t path, core_str_t pattern);

#endif
