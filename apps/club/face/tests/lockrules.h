#ifndef APPS_CLUB_FACE_TESTS_LOCKRULES_H
#define APPS_CLUB_FACE_TESTS_LOCKRULES_H

#include <stdbool.h>

#include "lib/base/core/str.h"

enum { FACELOCK_FAMILIES_MAX = 16, FACELOCK_ENTRIES_MAX = 512, FACELOCK_NAME_MAX = 24 };

typedef enum {
    FACELOCK_OK = 0,
    FACELOCK_E_LINE = 1,
    FACELOCK_E_FULL = 2,
    FACELOCK_E_FAMILY = 3,
    FACELOCK_E_OVERLAP = 4,
    FACELOCK_E_RANGE = 5,
    FACELOCK_E_NUMBER = 6,
    FACELOCK_E_NAME = 7,
    FACELOCK_E_MISSING = 8,
    FACELOCK_E_EXTRA = 9,
    FACELOCK_E_ORDER = 10,
    FACELOCK_E_RESERVED = 11
} facelock_verdict;

__attribute__((warn_unused_result)) facelock_verdict facelock_check(core_str_t text);

__attribute__((warn_unused_result)) facelock_verdict facelock_same(core_str_t lock, core_str_t held);

#endif
