#ifndef LIB_FMT_FINDINGFORM_FINDINGFORM_H
#define LIB_FMT_FINDINGFORM_FINDINGFORM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    FINDINGFORM_BYTES = 65536,
    FINDINGFORM_SHORT_BYTES = 2048,
    FINDINGFORM_BASE_BYTES = 20,
    FINDINGFORM_PATCH_BYTES = 32,
    FINDINGFORM_MAX = 64,
    FINDINGFORM_PATH_MAX = 255,
    FINDINGFORM_WHY_MAX = 1000
};

typedef enum findingform_verdict {
    FINDINGFORM_NOT_SAID = 0,
    FINDINGFORM_APPROVE,
    FINDINGFORM_REPAIR
} findingform_verdict;

typedef enum findingform_weight {
    FINDINGFORM_MUST = 1,
    FINDINGFORM_NOTE
} findingform_weight;

typedef enum findingform_reason {
    FINDINGFORM_FINE = 0,
    FINDINGFORM_NO_TEXT,
    FINDINGFORM_TOO_LONG,
    FINDINGFORM_CUT,
    FINDINGFORM_BAD_VERSION,
    FINDINGFORM_UNKNOWN_WORD,
    FINDINGFORM_BAD_LINE,
    FINDINGFORM_TWICE,
    FINDINGFORM_TOO_MANY,
    FINDINGFORM_BAD_COUNT,
    FINDINGFORM_AFTER_END,
    FINDINGFORM_MISSING,
    FINDINGFORM_CONTRADICTION,
    FINDINGFORM_NO_ROOM
} findingform_reason;

typedef enum findingform_answer {
    FINDINGFORM_DID_NOT_SAY = 0,
    FINDINGFORM_APPROVED,
    FINDINGFORM_MUST_REPAIR,
    FINDINGFORM_OTHER_CHANGE
} findingform_answer;

typedef struct findingform_finding {
    core_str_t path;
    core_str_t why;
    uint32_t place;
    findingform_weight weight;
    uint32_t line;
    uint32_t reserved;
} findingform_finding;

typedef struct findingform {
    findingform_finding finding[FINDINGFORM_MAX];
    uint32_t count;
    findingform_verdict verdict;
    bool whole;
    uint8_t base[FINDINGFORM_BASE_BYTES];
    uint8_t patch[FINDINGFORM_PATCH_BYTES];
} findingform;

typedef struct findingform_refusal {
    findingform_reason reason;
    uint32_t line;
} findingform_refusal;

typedef struct findingform_change {
    uint8_t base[FINDINGFORM_BASE_BYTES];
    uint8_t patch[FINDINGFORM_PATCH_BYTES];
} findingform_change;

__attribute__((warn_unused_result)) findingform_reason findingform_write(const findingform *form, core_buf_t *into);
__attribute__((warn_unused_result)) bool findingform_read(core_str_t text, findingform *form, findingform_refusal *refusal);
__attribute__((warn_unused_result)) findingform_answer findingform_judge(const findingform *form, const findingform_change *change);
__attribute__((warn_unused_result)) bool findingform_short(const findingform *form, core_buf_t *into);

#endif
