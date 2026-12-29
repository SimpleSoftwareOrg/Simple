#ifndef LIB_VIEW_SPANROWS_SPANROWS_H
#define LIB_VIEW_SPANROWS_SPANROWS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum { SPANROWS_SPANS_MAX = 8192, SPANROWS_ROWS_MAX = 200, SPANROWS_SLOTS = 2 * SPANROWS_SPANS_MAX };

typedef enum { SPANROWS_RUNNING = 0, SPANROWS_GOOD, SPANROWS_FAULT } spanrows_result;

typedef enum {
    SPANROWS_CAUSE_NOT_KNOWN = 1,
    SPANROWS_RING = 2,
    SPANROWS_MOVED = 4,
    SPANROWS_SLOWEST = 8,
    SPANROWS_JOINED = 16,
    SPANROWS_LONG_TOO = 32
} spanrows_mark;

typedef enum { SPANROWS_MICROSECONDS = 0, SPANROWS_SECONDS } spanrows_unit;

typedef enum {
    SPANROWS_READY = 0,
    SPANROWS_TOO_MANY,
    SPANROWS_NO_KEY,
    SPANROWS_KEY_TWICE,
    SPANROWS_BACKWARDS,
    SPANROWS_BAD_TIME,
    SPANROWS_BAD_RESULT
} spanrows_rc;

typedef struct spanrows_span {
    uint64_t key;
    uint64_t cause;
    uint64_t start_us;
    uint64_t end_us;
    core_str_t name;
    spanrows_result result;
    uint8_t reserved[4];
} spanrows_span;

typedef struct spanrows_spans {
    const spanrows_span *spans;
    uint64_t now_us;
    uint32_t count;
    uint8_t reserved[4];
} spanrows_spans;

typedef struct spanrows_row {
    uint64_t key;
    uint64_t start;
    uint64_t end;
    uint64_t sum_us;
    core_str_t name;
    uint32_t level;
    uint32_t spans;
    uint32_t marks;
    spanrows_result result;
} spanrows_row;

typedef struct spanrows {
    spanrows_row rows[SPANROWS_ROWS_MAX];
    uint64_t from;
    uint64_t until;
    uint32_t count;
    uint32_t left_out;
    uint32_t faults_left_out;
    uint32_t rings;
    spanrows_unit unit;
    uint8_t reserved[4];
} spanrows;

typedef struct spanrows_node {
    uint64_t start;
    uint64_t length;
    uint64_t last;
    uint32_t cause;
    uint32_t first;
    uint32_t next;
    uint32_t slowest;
    uint32_t row;
    uint32_t group;
    uint32_t marks;
    uint32_t level;
    uint32_t walked;
    uint32_t joined;
} spanrows_node;

typedef struct spanrows_room {
    spanrows_node nodes[SPANROWS_SPANS_MAX + 1];
    uint32_t slots[SPANROWS_SLOTS];
    uint32_t order[SPANROWS_SPANS_MAX];
    uint32_t spare[SPANROWS_SPANS_MAX];
} spanrows_room;

typedef struct spanrows_answer {
    spanrows_rc status;
    uint32_t span;
} spanrows_answer;

_Static_assert(sizeof(spanrows_node) == 64, "a node is 64 bytes");

__attribute__((warn_unused_result)) spanrows_answer spanrows_look(const spanrows_spans *spans, spanrows_room *room, spanrows *rows);
__attribute__((warn_unused_result)) bool spanrows_time(uint64_t time_us, core_buf_t *text);
__attribute__((warn_unused_result)) bool spanrows_words(const spanrows_row *row, core_buf_t *text);

#endif
