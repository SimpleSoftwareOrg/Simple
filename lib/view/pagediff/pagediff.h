#ifndef LIB_VIEW_PAGEDIFF_PAGEDIFF_H
#define LIB_VIEW_PAGEDIFF_PAGEDIFF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/jw/jw.h"

enum {
    PAGEDIFF_PAGE_BYTES = 1048576,
    PAGEDIFF_PARTS_MOST = 512,
    PAGEDIFF_VALUES_MOST = 65536,
    PAGEDIFF_MEMBERS_MOST = 1024,
    PAGEDIFF_DEPTH_MOST = 28,
    PAGEDIFF_STEPS_MOST = 8,
    PAGEDIFF_FRAMES_MOST = 64,
    PAGEDIFF_LISTS_MOST = 4,
    PAGEDIFF_LOOSE_MOST = 32,
    PAGEDIFF_NAMED_MOST = 64,
    PAGEDIFF_FILLED_BYTES = 1048576,
    PAGEDIFF_TEXT_BYTES = 65536,
    PAGEDIFF_WORK_MOST = 16777216
};

typedef enum {
    PAGEDIFF_READ = 0,
    PAGEDIFF_TOO_LONG,
    PAGEDIFF_NOT_JSON,
    PAGEDIFF_NOT_A_PAGE,
    PAGEDIFF_NOT_KNOWN,
    PAGEDIFF_NO_ROOT,
    PAGEDIFF_TWO_PLACES,
    PAGEDIFF_TOO_MANY
} pagediff_state;

typedef enum {
    PAGEDIFF_MISSING = 0,
    PAGEDIFF_NEW,
    PAGEDIFF_KIND,
    PAGEDIFF_PARENT,
    PAGEDIFF_ORDER,
    PAGEDIFF_WORDS,
    PAGEDIFF_ACTION,
    PAGEDIFF_SETTING,
    PAGEDIFF_SORTS
} pagediff_sort;

typedef enum {
    PAGEDIFF_PROMISE = 1,
    PAGEDIFF_DETAIL = 2
} pagediff_weight;

typedef struct pagediff_ask {
    core_str_t agreed;
    core_str_t finished;
    const core_str_t *loose;
    uint32_t loose_count;
    uint32_t weights;
} pagediff_ask;

typedef struct pagediff_finding {
    core_str_t agreed;
    core_str_t finished;
    core_str_t property;
    pagediff_sort sort;
    pagediff_weight weight;
} pagediff_finding;

typedef struct pagediff_loose {
    core_str_t part;
    bool is_there;
    bool differs;
    uint8_t reserved[6];
} pagediff_loose;

typedef struct pagediff_answer {
    pagediff_finding findings[PAGEDIFF_NAMED_MOST];
    pagediff_loose loose[PAGEDIFF_LOOSE_MOST];
    uint32_t counts[PAGEDIFF_SORTS];
    uint32_t named;
    uint32_t counted;
    uint32_t loose_count;
    pagediff_state agreed;
    pagediff_state finished;
    uint32_t agreed_line;
    uint32_t finished_line;
    bool equal;
    uint8_t reserved[3];
} pagediff_answer;

typedef struct pagediff_value {
    core_str_t key;
    core_str_t text;
    jpull_kind_t kind;
    uint32_t first;
    uint32_t next;
    uint32_t count;
} pagediff_value;

typedef struct pagediff_part {
    core_str_t name;
    core_str_t path;
    uint32_t value;
    uint32_t row;
    uint32_t parent;
    uint32_t place;
    uint32_t list;
    uint32_t level;
    uint32_t twin;
    bool is_reached;
    uint8_t reserved[3];
} pagediff_part;

typedef struct pagediff_side {
    pagediff_value values[PAGEDIFF_VALUES_MOST];
    pagediff_part parts[PAGEDIFF_PARTS_MOST + 1];
    uint32_t order[PAGEDIFF_PARTS_MOST];
    char pool[PAGEDIFF_PAGE_BYTES];
    core_str_t surface;
    uint64_t work;
    size_t pool_used;
    uint32_t value_count;
    uint32_t part_count;
    uint32_t order_count;
    uint32_t data;
    uint32_t line;
    pagediff_state state;
    bool begun;
    uint8_t reserved[7];
} pagediff_side;

typedef struct pagediff_frame {
    core_str_t key;
    uint32_t next;
    jpull_kind_t kind;
    bool is_data;
    uint8_t reserved[7];
} pagediff_frame;

typedef struct pagediff_fill {
    pagediff_frame frames[PAGEDIFF_FRAMES_MOST];
    char out_bytes[PAGEDIFF_FILLED_BYTES];
    char text_bytes[PAGEDIFF_TEXT_BYTES];
    json_writer_t writer;
    core_buf_t out;
    core_buf_t text;
    core_str_t key;
    pagediff_side *side;
    uint32_t base;
    uint32_t row;
    uint32_t depth;
    uint8_t reserved[4];
} pagediff_fill;

typedef struct pagediff_room {
    pagediff_side sides[2];
    pagediff_fill fills[2];
    jpull_t pull;
    jpull_tok_t token;
    char scratch[PAGEDIFF_PAGE_BYTES];
} pagediff_room;

__attribute__((warn_unused_result)) bool pagediff_compare(const pagediff_ask *ask, pagediff_room *room, pagediff_answer *answer);

#endif
