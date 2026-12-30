#ifndef LIB_FMT_BRIEFFORM_BRIEFFORM_H
#define LIB_FMT_BRIEFFORM_BRIEFFORM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/ds/crewrole/crewrole.h"

enum {
    BRIEFFORM_BYTES = 65536,
    BRIEFFORM_ROOM = BRIEFFORM_BYTES + 1,
    BRIEFFORM_GOALS = 8,
    BRIEFFORM_FOLDERS = 32,
    BRIEFFORM_RULES = 64,
    BRIEFFORM_RULE_LAST = 999,
    BRIEFFORM_REMARKS = 40
};

typedef struct briefform_text {
    core_str_t words;
    bool outside;
} briefform_text;

typedef struct briefform_rule {
    core_str_t sentence;
    uint32_t number;
} briefform_rule;

typedef struct briefform_remark {
    core_str_t words;
    uint64_t number;
} briefform_remark;

typedef struct briefform_design {
    core_str_t name;
    const briefform_rule *rules;
    uint32_t rule_count;
    bool makes_rows;
    bool seen_by_others;
} briefform_design;

typedef struct briefform_parts {
    core_str_t house;
    const briefform_text *goals;
    const core_str_t *folders;
    const briefform_remark *remarks;
    uint32_t goal_count;
    uint32_t folder_count;
    uint32_t remark_count;
    briefform_text task;
    briefform_text done_when;
    briefform_text map;
    briefform_text decisions;
    briefform_text before;
    briefform_text patch;
    briefform_text failed;
    briefform_design design;
    uint64_t step;
    crewrole_job job;
    crewrole_paper paper;
    crewrole_screen screen;
} briefform_parts;

typedef enum briefform_reason {
    BRIEFFORM_OK = 0,
    BRIEFFORM_NO_JOB,
    BRIEFFORM_NO_GOAL,
    BRIEFFORM_NO_TASK,
    BRIEFFORM_NO_DONE_WHEN,
    BRIEFFORM_NO_STEP,
    BRIEFFORM_NO_PAPER,
    BRIEFFORM_OTHER_PAPER,
    BRIEFFORM_BAD_FOLDERS,
    BRIEFFORM_BAD_RULES,
    BRIEFFORM_BAD_REMARKS,
    BRIEFFORM_TOO_LONG
} briefform_reason;

typedef enum briefform_part { BRIEFFORM_MAP = 1, BRIEFFORM_DECISIONS = 2, BRIEFFORM_PATCH = 4 } briefform_part;

typedef struct briefform_brief {
    core_str_t text;
    size_t same_bytes;
    uint32_t left_out;
    uint32_t remarks_given;
    briefform_reason reason;
} briefform_brief;

__attribute__((warn_unused_result)) briefform_brief briefform_write(const briefform_parts *parts, char room[BRIEFFORM_ROOM]);

#endif
