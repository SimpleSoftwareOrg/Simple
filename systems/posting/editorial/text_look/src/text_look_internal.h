#ifndef SYSTEMS_POSTING_EDITORIAL_TEXT_LOOK_SRC_TEXT_LOOK_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_TEXT_LOOK_SRC_TEXT_LOOK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/text_look/text_look.h"

enum { TEXT_LOOK_BLOOM_WORDS = 8, TEXT_LOOK_BLOOM_MASK = 511 };

typedef struct text_look_filter {
    uint64_t bloom[TEXT_LOOK_BLOOM_WORDS];
    uint64_t len_mask;
    size_t word_count;
    uint8_t sigs[TEXT_LOOK_WORDS_MAX];
} text_look_filter;

typedef struct text_look_title_win {
    const uint8_t *bytes;
    size_t length;
    uint64_t target_hash;
    uint64_t high_pow;
    uint64_t win_hash;
    size_t pos;
    size_t covered_end;
    uint8_t active;
    uint8_t primed;
    uint8_t reserved[6];
} text_look_title_win;

typedef struct text_look_ctx {
    const uint8_t *bytes;
    size_t valid_len;
    const text_look_ask *ask;
    text_look_out *out;
    text_look_filter *filter;
    text_look_title_win *title_win;
    size_t mail_no_at_end;
    size_t phone_skip_end;
    size_t handle_skip_end;
    size_t domain_skip_end;
    size_t line_start;
    size_t line_end;
    size_t next_line_start;
    size_t next_line_end;
    uint8_t last_is_word;
    uint8_t last_is_digit;
    uint8_t offer_checked;
    uint8_t line_has_offer;
    uint8_t cached_next_known;
    uint8_t cached_next_lc;
    uint8_t cur_line_lc;
    uint8_t reserved;
} text_look_ctx;

bool text_look_is_ascii_alpha(uint8_t byte);
bool text_look_is_ascii_digit(uint8_t byte);
uint8_t text_look_ascii_lower(uint8_t byte);
bool text_look_is_dom_char(uint8_t byte);
bool text_look_bad_prev(const uint8_t *bytes, size_t pos);
bool text_look_is_horiz_space(const uint8_t *bytes, size_t width, uint32_t point);
bool text_look_is_unseen(const uint8_t *bytes, size_t len, size_t pos, size_t width);
size_t text_look_decode(const uint8_t *bytes, size_t len, size_t pos, uint32_t *point);
size_t text_look_prev_width(const uint8_t *bytes, size_t cur);
bool text_look_word_start(const uint8_t *bytes, size_t pos);
bool text_look_word_end(const uint8_t *bytes, size_t len, size_t end);
size_t text_look_scan_domain(text_look_ctx *ctx, size_t pos, size_t *last_start, uint32_t *dots);
bool text_look_label_ok(const uint8_t *bytes, size_t start, size_t end);
bool text_look_match_scheme(text_look_ctx *ctx, size_t pos, size_t *out_end);
bool text_look_match_www_or_bare(text_look_ctx *ctx, size_t pos, size_t *out_end);
bool text_look_match_mail(text_look_ctx *ctx, size_t pos, size_t *out_end);
bool text_look_match_handle(text_look_ctx *ctx, size_t pos, size_t *out_end);
bool text_look_match_phone(text_look_ctx *ctx, size_t pos, size_t *out_end);
bool text_look_match_dash(text_look_ctx *ctx, size_t pos, size_t *out_end);
void text_look_filter_build(const text_look_ask *ask, text_look_filter *filter, uint64_t *looks);
void text_look_title_init(text_look_title_win *win, core_str_t title, size_t valid_len, uint64_t *looks);
bool text_look_match_word(text_look_ctx *ctx, size_t pos, size_t *out_end);

#endif
