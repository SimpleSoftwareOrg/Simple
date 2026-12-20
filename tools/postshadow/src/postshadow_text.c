#include "tools/postshadow/src/postshadow_internal.h"

static bool is_line_space(char byte) {
    return byte == ' ' || byte == '\t';
}

static size_t trim_line_end(core_str_t input, size_t start, size_t end, const postshadow_text_opts *opts) {
    size_t trimmed = end;
    if (!opts->ignore_trailing_space) return trimmed;
    while (trimmed > start && is_line_space(input.ptr[trimmed - 1])) trimmed -= 1;
    return trimmed;
}

static bool copy_norm_span(core_str_t input, size_t start, size_t end, postshadow_norm_buf *out) {
    for (size_t index = start; index < end; index++) {
        if (out->length >= EDITORIAL_TEXT_MAX) return false;
        out->text[out->length] = input.ptr[index];
        out->map[out->length] = (uint16_t)index;
        out->length += 1;
    }
    return true;
}

static bool append_newline(size_t source_offset, postshadow_norm_buf *out) {
    if (out->length >= EDITORIAL_TEXT_MAX) return false;
    out->text[out->length] = '\n';
    out->map[out->length] = (uint16_t)source_offset;
    out->length += 1;
    return true;
}

static size_t find_line_break(core_str_t input, size_t start) {
    size_t pos = start;
    while (pos < input.len && input.ptr[pos] != '\n') pos += 1;
    return pos;
}

static bool process_one_line(core_str_t input, size_t *cursor, const postshadow_text_opts *opts,
                             postshadow_norm_buf *out) {
    size_t start = *cursor;
    size_t newline_pos = find_line_break(input, start);
    bool has_crlf = opts->ignore_crlf && newline_pos > start && input.ptr[newline_pos - 1] == '\r';
    size_t content_end = has_crlf ? newline_pos - 1 : newline_pos;
    size_t trimmed_end = trim_line_end(input, start, content_end, opts);
    if (!copy_norm_span(input, start, trimmed_end, out)) return false;
    if (newline_pos < input.len && !append_newline(has_crlf ? newline_pos - 1 : newline_pos, out)) return false;
    *cursor = newline_pos < input.len ? newline_pos + 1 : input.len;
    return true;
}

static void trim_trailing_empty_lines(postshadow_norm_buf *out) {
    while (out->length > 0 && out->text[out->length - 1] == '\n') out->length -= 1;
}

bool postshadow_normalize_text(core_str_t input, const postshadow_text_opts *opts, postshadow_norm_buf *out) {
    size_t cursor = 0;
    if (opts == NULL || out == NULL || input.len > EDITORIAL_TEXT_MAX) return false;
    if (input.len > 0 && input.ptr == NULL) return false;
    out->length = 0;
    while (cursor < input.len) {
        if (!process_one_line(input, &cursor, opts, out)) return false;
    }
    if (opts->ignore_trailing_empty) trim_trailing_empty_lines(out);
    out->map[out->length] = (uint16_t)input.len;
    return true;
}

static uint32_t first_diff_offset(const postshadow_norm_buf *left, const postshadow_norm_buf *right, bool *equal) {
    uint32_t limit = left->length < right->length ? left->length : right->length;
    for (uint32_t index = 0; index < limit; index++) {
        if (left->text[index] != right->text[index]) {
            *equal = false;
            return index;
        }
    }
    if (left->length != right->length) {
        *equal = false;
        return limit;
    }
    *equal = true;
    return 0;
}

static void extract_line_bounds(core_str_t raw, uint32_t byte_pos, uint32_t *out_start, uint32_t *out_len) {
    uint32_t start = byte_pos;
    uint32_t end = byte_pos;
    uint32_t raw_len = 0;
    (void)postshadow_u32_from_size(raw.len, &raw_len);
    if (start > raw_len) start = raw_len;
    if (end > raw_len) end = raw_len;
    while (start > 0 && raw.ptr[start - 1] != '\n') start -= 1;
    while (end < raw_len && raw.ptr[end] != '\n') end += 1;
    if (end > start && raw.ptr[end - 1] == '\r') end -= 1;
    *out_start = start;
    *out_len = end - start;
}

bool postshadow_compare_texts(postshadow_text_pair pair, const postshadow_text_opts *opts,
                              postshadow_text_scratch *scratch, postshadow_text_diff *out) {
    postshadow_norm_buf left_buf;
    postshadow_norm_buf right_buf;
    bool equal = false;
    uint32_t diff_at;
    if (opts == NULL || scratch == NULL || out == NULL) return false;
    left_buf = (postshadow_norm_buf){scratch->left_norm, scratch->left_map, 0};
    right_buf = (postshadow_norm_buf){scratch->right_norm, scratch->right_map, 0};
    if (!postshadow_normalize_text(pair.left, opts, &left_buf)) return false;
    if (!postshadow_normalize_text(pair.right, opts, &right_buf)) return false;
    diff_at = first_diff_offset(&left_buf, &right_buf, &equal);
    *out = (postshadow_text_diff){.equal = equal, .offset = diff_at};
    if (!equal) {
        extract_line_bounds(pair.left, left_buf.map[diff_at], &out->left_line_start, &out->left_line_len);
        extract_line_bounds(pair.right, right_buf.map[diff_at], &out->right_line_start, &out->right_line_len);
    }
    return true;
}
