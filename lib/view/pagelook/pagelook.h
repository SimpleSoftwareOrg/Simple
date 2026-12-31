#ifndef LIB_VIEW_PAGELOOK_PAGELOOK_H
#define LIB_VIEW_PAGELOOK_PAGELOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/face/face_words.h"
#include "lib/view/rows/rows.h"
#include "lib/view/screendoc/screendoc.h"
#include "lib/view/screenframe/screenframe.h"

enum {
    PAGELOOK_ARENA_BYTES = 1048576,
    PAGELOOK_ANSWER_BYTES = 65536,
    PAGELOOK_LINES_BYTES = 65536,
    PAGELOOK_WORDS_BYTES = 1024,
    PAGELOOK_MASKED_BYTES = 4096,
    PAGELOOK_VALUES_MAX = 1000
};

typedef struct pagelook_ask {
    core_str_t route;
    core_str_t title;
    core_str_t read_at;
    core_str_t person;
    core_str_t after_source;
    core_str_t after;
    int64_t now_utc;
    uint32_t number;
    int32_t base_offset_s;
    bool held;
    uint8_t reserved[7];
} pagelook_ask;

typedef struct pagelook_source {
    const screendoc_read *read;
    const json_value_t *arguments;
    core_str_t name;
    core_str_t after;
    uint32_t rows;
    uint8_t reserved[4];
} pagelook_source;

typedef struct pagelook_answer {
    unsigned char *place;
    uint32_t capacity;
    uint32_t bytes;
    uint32_t before;
    bool gone;
    uint8_t reserved[3];
} pagelook_answer;

typedef enum { PAGELOOK_FAILED = 0, PAGELOOK_DENIED, PAGELOOK_READ } pagelook_state;

typedef enum { PAGELOOK_MORE = 0, PAGELOOK_DONE, PAGELOOK_BROKEN } pagelook_turn;

typedef struct pagelook_asks_ops {
    pagelook_state (*read)(void *context, const pagelook_ask *ask, const pagelook_source *source, pagelook_answer *answer);
} pagelook_asks_ops;

typedef struct pagelook_asks {
    void *context;
    const pagelook_asks_ops *ops;
} pagelook_asks;

typedef struct pagelook_words {
    const char *source;
    const char *name;
    const char *area;
    const char *calm;
    const char *one;
    const char *many;
    const char *const *also;
    const char *const *only;
    uint32_t also_count;
    uint32_t only_count;
} pagelook_words;

typedef struct pagelook_page {
    core_str_t document;
    core_str_t screen;
    core_str_t owners;
    core_str_t advice;
    core_str_t closed;
    const screendoc_rules *rules;
    const pagelook_words *words;
    const screenframe_link *links;
    const screenframe_note *notes;
    uint32_t word_count;
    uint32_t link_count;
    uint32_t note_count;
    bool next_answered;
    uint8_t reserved[3];
} pagelook_page;

typedef struct pagelook {
    pagelook_page page;
    pagelook_ask ask;
    pagelook_asks asks;
    core_arena_t arena;
    unsigned char *bytes;
    size_t capacity;
    screendoc *doc;
    screenframe_source sources[SCREENDOC_SOURCES_MAX];
    rows_table tables[SCREENDOC_SOURCES_MAX];
    uint32_t ends[SCREENDOC_ROWS_MAX];
    uint32_t next;
    uint8_t phase;
    uint8_t reserved[3];
    _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char answer[PAGELOOK_ANSWER_BYTES];
    char lines[PAGELOOK_LINES_BYTES];
    char masked[PAGELOOK_MASKED_BYTES];
    face_words told;
    char words[PAGELOOK_WORDS_BYTES];
} pagelook;

void pagelook_start(pagelook *look, void *bytes, size_t capacity);
__attribute__((warn_unused_result)) bool pagelook_open(pagelook *look, void *bytes, size_t capacity);
__attribute__((warn_unused_result)) bool pagelook_begin(pagelook *look, const pagelook_page *page, const pagelook_ask *ask, const pagelook_asks *asks);
__attribute__((warn_unused_result)) pagelook_turn pagelook_step(pagelook *look, core_buf_t *lines);
void pagelook_drop(pagelook *look);

#endif
