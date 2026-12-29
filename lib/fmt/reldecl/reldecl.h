#ifndef LIB_FMT_RELDECL_RELDECL_H
#define LIB_FMT_RELDECL_RELDECL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    RELDECL_BYTES = 8192,
    RELDECL_ROWS = 64,
    RELDECL_NAME_BYTES = 47,
    RELDECL_FIGURE_BYTES = 32,
    RELDECL_REASON_BYTES = 120,
    RELDECL_SAYS_BYTES = 80,
    RELDECL_WHERES = 3,
    RELDECL_PLACES = 4,
    RELDECL_FIGURES = 8,
    RELDECL_TIMES = 4,
    RELDECL_TIMES_MOST = 16,
    RELDECL_WHOLE = 10000,
    RELDECL_PARTS_MOST = 1000000
};

typedef enum reldecl_word {
    RELDECL_NO_WORD = 0,
    RELDECL_CHANGE,
    RELDECL_NEW,
    RELDECL_UNREAD,
    RELDECL_TIME,
    RELDECL_PERSON,
    RELDECL_PLACE,
    RELDECL_SAYS,
    RELDECL_FIGURE,
    RELDECL_WORDS
} reldecl_word;

typedef enum reldecl_range { RELDECL_RANGE_NONE = 0, RELDECL_RANGE_ANY, RELDECL_RANGE_NUMBER, RELDECL_RANGE_SHARE } reldecl_range;

typedef enum reldecl_unit { RELDECL_UNIT_NONE = 0, RELDECL_UNIT_COUNT, RELDECL_UNIT_SHARE, RELDECL_UNIT_MS, RELDECL_UNITS } reldecl_unit;

typedef enum reldecl_worse { RELDECL_WORSE_NONE = 0, RELDECL_WORSE_UP, RELDECL_WORSE_DOWN, RELDECL_WORSES } reldecl_worse;

typedef enum reldecl_reason {
    RELDECL_OK = 0,
    RELDECL_BAD_ARGUMENT,
    RELDECL_BAD_SIZE,
    RELDECL_CUT,
    RELDECL_BAD_BYTE,
    RELDECL_BAD_SPACE,
    RELDECL_BAD_VERSION,
    RELDECL_AFTER_END,
    RELDECL_UNKNOWN_WORD,
    RELDECL_MISSING,
    RELDECL_EXTRA,
    RELDECL_BAD_NAME,
    RELDECL_BAD_NUMBER,
    RELDECL_BACKWARDS,
    RELDECL_BAD_TEXT,
    RELDECL_TOO_MANY,
    RELDECL_TWICE,
    RELDECL_UNKNOWN_KIND,
    RELDECL_UNKNOWN_FIELD,
    RELDECL_NOT_A_TEXT,
    RELDECL_NOT_A_NUMBER
} reldecl_reason;

typedef struct reldecl_where {
    core_str_t field;
    int64_t value;
} reldecl_where;

typedef struct reldecl_row {
    reldecl_word word;
    uint32_t line;
    core_str_t name;
    core_str_t field;
    core_str_t share_of;
    core_str_t text;
    reldecl_where wheres[RELDECL_WHERES];
    uint32_t where_count;
    reldecl_range range;
    int64_t low;
    int64_t high;
    int64_t alarm;
    uint32_t times;
    reldecl_unit unit;
    reldecl_worse worse;
} reldecl_row;

typedef struct reldecl {
    uint32_t count;
    reldecl_row rows[RELDECL_ROWS];
} reldecl;

typedef struct reldecl_refusal {
    reldecl_reason reason;
    uint32_t line;
    core_str_t word;
} reldecl_refusal;

typedef struct reldecl_name {
    core_str_t kind;
    core_str_t field;
    bool text;
    bool input;
} reldecl_name;

typedef struct reldecl_names {
    const reldecl_name *rows;
    uint32_t count;
} reldecl_names;

__attribute__((warn_unused_result)) bool reldecl_read(core_str_t text, reldecl *decl, reldecl_refusal *why);
__attribute__((warn_unused_result)) bool reldecl_check(const reldecl *decl, const reldecl_names *names, reldecl_refusal *why);
__attribute__((warn_unused_result)) bool reldecl_write(const reldecl *decl, core_buf_t *into);

__attribute__((warn_unused_result)) const reldecl_row *reldecl_next(const reldecl *decl, reldecl_word word, const reldecl_row *after);
__attribute__((warn_unused_result)) uint32_t reldecl_times(const reldecl *decl);
__attribute__((warn_unused_result)) uint32_t reldecl_anys(const reldecl *decl);
__attribute__((warn_unused_result)) core_str_t reldecl_person_no(const reldecl *decl);

#endif
