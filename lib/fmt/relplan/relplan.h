#ifndef LIB_FMT_RELPLAN_RELPLAN_H
#define LIB_FMT_RELPLAN_RELPLAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    RELPLAN_BYTES = 4096,
    RELPLAN_STEPS = 16,
    RELPLAN_FIGURES = 4,
    RELPLAN_NAME_BYTES = 47,
    RELPLAN_FIGURE_BYTES = 32,
    RELPLAN_PARTS_MOST = 9999,
    RELPLAN_DAY_S = 86400,
    RELPLAN_WAIT_MOST_S = 31536000,
    RELPLAN_MAX_LEAST = 100,
    RELPLAN_MAX_MOST = 1600,
    RELPLAN_MAX_USUAL = 200,
    RELPLAN_CASES_LEAST = 20,
    RELPLAN_CASES_MOST = 1000000,
    RELPLAN_CASES_USUAL = 200,
    RELPLAN_TENTH = 1000
};

typedef enum {
    RELPLAN_NO_KIND = 0,
    RELPLAN_SHADOW,
    RELPLAN_PERSON,
    RELPLAN_COPY,
    RELPLAN_SHARE,
    RELPLAN_ALL,
    RELPLAN_ATTACH,
    RELPLAN_KINDS
} relplan_kind;

typedef enum {
    RELPLAN_FILE = 1,
    RELPLAN_SWITCH = 2
} relplan_way;

typedef enum {
    RELPLAN_WAITS_YES = 0,
    RELPLAN_WAITS_NO,
    RELPLAN_WAITS_UNLESS_GOOD
} relplan_wait;

typedef enum {
    RELPLAN_OK = 0,
    RELPLAN_BAD_ARGUMENT,
    RELPLAN_BAD_SIZE,
    RELPLAN_CUT,
    RELPLAN_BAD_BYTE,
    RELPLAN_BAD_SPACE,
    RELPLAN_BAD_VERSION,
    RELPLAN_AFTER_END,
    RELPLAN_EMPTY,
    RELPLAN_UNKNOWN_WORD,
    RELPLAN_MISSING,
    RELPLAN_BAD_NAME,
    RELPLAN_BAD_NUMBER,
    RELPLAN_TWICE,
    RELPLAN_TOO_MANY,
    RELPLAN_OUT_OF_PLACE,
    RELPLAN_NO_SHARE,
    RELPLAN_SHRINKS,
    RELPLAN_SECOND_PROPERTY,
    RELPLAN_NOT_FOR_A_SWITCH,
    RELPLAN_NOT_IN_A_REQUEST,
    RELPLAN_BAD_BEGINNING,
    RELPLAN_NO_PERSON,
    RELPLAN_NO_COPY,
    RELPLAN_NO_REASON,
    RELPLAN_NOT_FOR_ONE_PERSON,
    RELPLAN_UNKNOWN_FIGURE
} relplan_reason;

typedef struct relplan_figure {
    core_str_t name;
    uint32_t most;
    uint32_t cases;
} relplan_figure;

typedef struct relplan_step {
    relplan_kind kind;
    uint32_t line;
    core_str_t property;
    uint32_t value;
    uint32_t parts;
    uint32_t wait_s;
    uint32_t answers;
    bool good;
    bool yes;
    uint32_t figure_count;
    relplan_figure figures[RELPLAN_FIGURES];
} relplan_step;

typedef struct relplan {
    relplan_way way;
    uint32_t count;
    bool added;
    relplan_step steps[RELPLAN_STEPS];
} relplan;

typedef struct relplan_refusal {
    relplan_reason reason;
    uint32_t line;
    core_str_t word;
} relplan_refusal;

typedef struct relplan_request {
    relplan_way way;
    core_str_t beginning;
    core_str_t lines;
} relplan_request;

typedef struct relplan_names {
    const core_str_t *names;
    uint32_t count;
} relplan_names;

__attribute__((warn_unused_result)) bool relplan_read(core_str_t text, relplan_way way, relplan *plan, relplan_refusal *why);
__attribute__((warn_unused_result)) bool relplan_after(const relplan_request *request, relplan *plan, relplan_refusal *why);
__attribute__((warn_unused_result)) bool relplan_check(const relplan *plan, const relplan_names *names, relplan_refusal *why);
__attribute__((warn_unused_result)) bool relplan_fits(const relplan *plan, core_str_t reason, relplan_refusal *why);
__attribute__((warn_unused_result)) relplan_wait relplan_waits(const relplan *plan, uint32_t place);
__attribute__((warn_unused_result)) bool relplan_write(const relplan *plan, core_buf_t *into);

#endif
