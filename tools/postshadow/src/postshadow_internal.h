#ifndef TOOLS_POSTSHADOW_SRC_POSTSHADOW_INTERNAL_H
#define TOOLS_POSTSHADOW_SRC_POSTSHADOW_INTERNAL_H

#include "tools/postshadow/postshadow.h"

typedef struct postshadow_norm_buf {
    char *text;
    uint16_t *map;
    uint32_t length;
} postshadow_norm_buf;

bool postshadow_emit_cstr(postshadow_sink sink, const char *text);
bool postshadow_emit_err_line(postshadow_sink sink, uint64_t line_number, const char *message);
bool postshadow_normalize_text(core_str_t input, const postshadow_text_opts *opts, postshadow_norm_buf *out);
void postshadow_hex_lower(const uint8_t bytes[EDITORIAL_ID_BYTES], char out[EDITORIAL_ID_BYTES * 2]);
bool postshadow_u16_from_size(size_t value, uint16_t *out);
bool postshadow_u32_from_size(size_t value, uint32_t *out);
uint8_t postshadow_digit_value(unsigned char byte);
bool postshadow_is_zero_bytes(const uint8_t *bytes, size_t count);
bool postshadow_valid_utf8(const unsigned char *bytes, size_t length);
void postshadow_format_escaped_line(core_str_t source, char *out, size_t cap, size_t *out_len);
void postshadow_collect_drafts(const posts_state *posts, const schedule_state *sched, postshadow_work *work);
bool postshadow_images_equal(const char left[EDITORIAL_IMAGES_BYTES], uint8_t left_count,
                             const char right[EDITORIAL_IMAGES_BYTES], uint8_t right_count);
bool postshadow_print_pair_detail(const postshadow_print_ctx *ctx, const postshadow_pair *pair);

#endif
