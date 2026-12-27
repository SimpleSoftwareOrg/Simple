#ifndef SYSTEMS_POSTING_EDITORIAL_TEXT_LOOK_TEXT_LOOK_H
#define SYSTEMS_POSTING_EDITORIAL_TEXT_LOOK_TEXT_LOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

enum {
    TEXT_LOOK_NONE = 0,
    TEXT_LOOK_LINK = 1,
    TEXT_LOOK_CONTACT = 2,
    TEXT_LOOK_DASH = 3,
    TEXT_LOOK_WORD = 4,
    TEXT_LOOK_WORD_OFFER = 5,
    TEXT_LOOK_KINDS = 6
};

enum {
    TEXT_LOOK_FINDS_MAX = 16,
    TEXT_LOOK_WORDS_MAX = 64,
    TEXT_LOOK_WORD_BYTES_MAX = 64,
    TEXT_LOOK_QUOTED_MAX = 40
};

typedef struct text_look_word_entry {
    uint8_t bytes[TEXT_LOOK_WORD_BYTES_MAX];
    uint8_t length;
    uint8_t used;
    uint8_t reserved[2];
} text_look_word_entry;

typedef struct text_look_ask {
    core_str_t text;
    core_str_t title;
    const text_look_word_entry *words;
    size_t word_count;
} text_look_ask;

typedef struct text_look_hit {
    size_t offset;
    size_t length;
    uint8_t kind;
    uint8_t reserved[7];
} text_look_hit;

typedef struct text_look_out {
    text_look_hit finds[TEXT_LOOK_FINDS_MAX];
    uint64_t looks;
    uint32_t counts[TEXT_LOOK_KINDS];
    uint32_t find_count;
    uint8_t is_broken;
    uint8_t reserved[3];
} text_look_out;

void text_look_find(const text_look_ask *ask, text_look_out *out);
void text_look_say(const text_look_hit *find, core_str_t text, posting_view_buf *buf);
void text_look_say_sum(const text_look_out *out, posting_view_buf *buf);

#endif
