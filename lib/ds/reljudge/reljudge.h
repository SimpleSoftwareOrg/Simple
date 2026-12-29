#ifndef LIB_DS_RELJUDGE_RELJUDGE_H
#define LIB_DS_RELJUDGE_RELJUDGE_H

#include <stdbool.h>
#include <stdint.h>

enum { RELJUDGE_ROWS = 64, RELJUDGE_CONDITIONS = 3, RELJUDGE_WHOLE = 10000 };

typedef enum { RELJUDGE_UNSIGNED = 0, RELJUDGE_SIGNED, RELJUDGE_TEXT, RELJUDGE_BYTES, RELJUDGE_PART } reljudge_sort;

typedef enum { RELJUDGE_NO_TAIL = 0, RELJUDGE_TEXT_TAIL, RELJUDGE_LIST_TAIL } reljudge_tail;

typedef struct reljudge_field {
    uint32_t offset;
    uint32_t width;
    reljudge_sort sort;
} reljudge_field;

typedef struct reljudge_kind {
    const reljudge_field *fields;
    uint32_t fixed_fields;
    uint32_t fixed_bytes;
    uint32_t item_fields;
    uint32_t item_bytes;
    reljudge_tail tail;
    uint16_t kind;
    bool old_reads;
} reljudge_kind;

typedef enum { RELJUDGE_CHANGE = 0, RELJUDGE_NEW, RELJUDGE_OLD_CANNOT_READ } reljudge_rule;

typedef enum { RELJUDGE_UNITS = 0, RELJUDGE_SHARE, RELJUDGE_ANY } reljudge_range;

typedef struct reljudge_place {
    uint32_t field;
    uint16_t question;
    bool in_question;
} reljudge_place;

typedef struct reljudge_condition {
    reljudge_place place;
    int64_t equals;
} reljudge_condition;

typedef struct reljudge_row {
    reljudge_rule rule;
    reljudge_range range;
    int64_t low;
    int64_t high;
    reljudge_place base;
    reljudge_condition where[RELJUDGE_CONDITIONS];
    uint32_t conditions;
    uint32_t field;
    uint16_t kind;
} reljudge_row;

typedef struct reljudge_book {
    const reljudge_kind *kinds;
    const reljudge_row *rows;
    uint32_t kind_count;
    uint32_t row_count;
} reljudge_book;

typedef struct reljudge_record {
    const unsigned char *bytes;
    uint32_t length;
    uint16_t kind;
} reljudge_record;

typedef struct reljudge_side {
    const reljudge_record *records;
    uint32_t count;
} reljudge_side;

typedef struct reljudge_step {
    reljudge_record question;
    reljudge_side before;
    reljudge_side after;
} reljudge_step;

typedef enum { RELJUDGE_SAME = 0, RELJUDGE_WANTED, RELJUDGE_WRONG } reljudge_verdict;

typedef enum {
    RELJUDGE_NO_REASON = 0,
    RELJUDGE_VALUE,
    RELJUDGE_LENGTH,
    RELJUDGE_ADDED,
    RELJUDGE_UNREAD,
    RELJUDGE_MISSING,
    RELJUDGE_ORDER,
    RELJUDGE_MISFIT
} reljudge_reason;

typedef struct reljudge_difference {
    uint64_t before;
    uint64_t after;
    reljudge_reason reason;
    uint32_t field;
    uint32_t offset;
    uint16_t kind;
} reljudge_difference;

typedef struct reljudge_answer {
    reljudge_verdict verdict;
    reljudge_difference first;
    uint64_t due;
    uint64_t shown;
} reljudge_answer;

__attribute__((warn_unused_result)) reljudge_answer reljudge_judge(const reljudge_book *book, const reljudge_step *step);

#endif
