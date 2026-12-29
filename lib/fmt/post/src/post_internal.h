#ifndef LIB_FMT_POST_SRC_POST_INTERNAL_H
#define LIB_FMT_POST_SRC_POST_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/post/post.h"

typedef struct post_writer {
    char *data;
    size_t limit;
    size_t len;
    uint8_t overflow;
    uint8_t language;
} post_writer;

__attribute__((warn_unused_result)) post_status post_validate_event(const post_event *event);

__attribute__((warn_unused_result)) post_status post_validate_text_limits(const post_limits *limits, size_t cap, size_t *effective_limit);

__attribute__((warn_unused_result)) post_status post_validate_title_limits(const post_limits *limits, size_t cap, size_t *effective_limit);

__attribute__((warn_unused_result)) post_status post_validate_image_limits(const post_limits *limits, size_t cap);

__attribute__((warn_unused_result)) post_status post_validate_variant_slice(core_str_t slice);

__attribute__((warn_unused_result)) bool post_valid_utf8(const char *bytes, size_t len);

__attribute__((warn_unused_result)) size_t post_utf8_prefix(const char *bytes, size_t len, size_t max_bytes);

void post_writer_init(post_writer *writer, char *data, size_t limit);

void post_writer_bytes(post_writer *writer, const char *bytes, size_t len);

void post_writer_cstr(post_writer *writer, const char *text);

void post_writer_char(post_writer *writer, char value);

void post_writer_u64(post_writer *writer, uint64_t value);

void post_writer_two_digits(post_writer *writer, uint64_t value);

void post_writer_prefix_utf8(post_writer *writer, const char *bytes, size_t len);

#endif
