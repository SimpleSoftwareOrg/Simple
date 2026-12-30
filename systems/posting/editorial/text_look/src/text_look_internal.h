#ifndef SYSTEMS_POSTING_EDITORIAL_TEXT_LOOK_SRC_TEXT_LOOK_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_TEXT_LOOK_SRC_TEXT_LOOK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/text_look/text_look.h"

enum { TEXT_LOOK_EN_DASH = 0x2013, TEXT_LOOK_HORIZONTAL_BAR = 0x2015, TEXT_LOOK_LAST_LABEL_LETTERS_MIN = 2 };

typedef struct text_look_ctx {
    const uint8_t *bytes;
    size_t valid_len;
    text_look_out *out;
    size_t mail_no_at_end;
    size_t phone_skip_end;
    size_t phone_end;
    size_t handle_skip_end;
    size_t domain_skip_end;
    size_t dash_at[TEXT_LOOK_FINDS_MAX];
    uint32_t dash_count;
    uint8_t has_left;
    uint8_t last_is_digit;
    uint8_t reserved[2];
} text_look_ctx;

__attribute__((warn_unused_result)) bool text_look_is_ascii_alpha(uint8_t byte);
__attribute__((warn_unused_result)) bool text_look_is_ascii_digit(uint8_t byte);
__attribute__((warn_unused_result)) uint8_t text_look_ascii_lower(uint8_t byte);
__attribute__((warn_unused_result)) bool text_look_is_dom_char(uint8_t byte);
__attribute__((warn_unused_result)) bool text_look_bad_prev(const uint8_t *bytes, size_t pos);
__attribute__((warn_unused_result)) bool text_look_latin_before(const uint8_t *bytes, size_t pos);
__attribute__((warn_unused_result)) bool text_look_is_horiz_space(const uint8_t *bytes, size_t width, uint32_t point);
__attribute__((warn_unused_result)) bool text_look_is_unseen(const uint8_t *bytes, size_t len, size_t pos, size_t width);
__attribute__((warn_unused_result)) size_t text_look_decode(const uint8_t *bytes, size_t len, size_t pos, uint32_t *point);
__attribute__((warn_unused_result)) size_t text_look_prev_width(const uint8_t *bytes, size_t cur);
__attribute__((warn_unused_result)) bool text_look_word_start(const uint8_t *bytes, size_t pos);
__attribute__((warn_unused_result)) size_t text_look_scan_domain(text_look_ctx *ctx, size_t pos, size_t *last_start, uint32_t *dots);
__attribute__((warn_unused_result)) size_t text_look_letters(const uint8_t *bytes, size_t start, size_t end);
__attribute__((warn_unused_result)) bool text_look_label_ok(const uint8_t *bytes, size_t start, size_t end);
__attribute__((warn_unused_result)) bool text_look_match_scheme(text_look_ctx *ctx, size_t pos, size_t *out_end);
__attribute__((warn_unused_result)) bool text_look_match_www_or_bare(text_look_ctx *ctx, size_t pos, size_t *out_end);
__attribute__((warn_unused_result)) bool text_look_match_mail(text_look_ctx *ctx, size_t pos, size_t *out_end);
__attribute__((warn_unused_result)) bool text_look_match_handle(text_look_ctx *ctx, size_t pos, size_t *out_end);
__attribute__((warn_unused_result)) bool text_look_match_phone(text_look_ctx *ctx, size_t pos, size_t *out_end);
__attribute__((warn_unused_result)) bool text_look_match_dash(text_look_ctx *ctx, size_t pos, size_t *out_end);

#endif
