#include "lib/fmt/landmark/src/landmark_text.h"

const char landmark_key_breaks[] = "Landing-breaks: ";

static bool is_blank_byte(char byte_value) {
    return byte_value == ' ' || byte_value == '\t' || byte_value == '\r';
}

static size_t separator_newlines(core_str_t message) {
    if (message.len == 0u) {
        return 1u;
    }
    if (message.ptr[message.len - 1u] != '\n') {
        return sizeof "\n\n" - 1u;
    }
    size_t index = message.len - 1u;
    while (index > 0u && message.ptr[index - 1u] != '\n') {
        index--;
        if (!is_blank_byte(message.ptr[index])) {
            return 1u;
        }
    }
    return 0u;
}

static size_t prev_line_start(core_str_t text, size_t end, size_t *content_end) {
    size_t stop = end;
    if (stop > 0u && text.ptr[stop - 1u] == '\n') {
        stop--;
    }
    *content_end = stop;
    size_t start = stop;
    while (start > 0u && text.ptr[start - 1u] != '\n') {
        start--;
    }
    return start;
}

static bool range_is_blank(core_str_t text, size_t start, size_t stop) {
    for (size_t index = start; index < stop; index++) {
        if (!is_blank_byte(text.ptr[index])) {
            return false;
        }
    }
    return true;
}

uint32_t landmark_line_number(core_str_t text, size_t limit) {
    uint32_t number = 1u;
    for (size_t index = 0u; index < limit; index++) {
        if (text.ptr[index] == '\n') {
            number++;
        }
    }
    return number;
}

size_t landmark_text_end(core_str_t message) {
    size_t end = message.len;
    size_t content_end = 0u;
    while (end > 0u) {
        size_t start = prev_line_start(message, end, &content_end);
        if (!range_is_blank(message, start, content_end)) {
            break;
        }
        end = start;
    }
    return end;
}

bool landmark_last_paragraph(core_str_t message, size_t *para_start, size_t *para_end) {
    size_t end = landmark_text_end(message);
    if (end == 0u) {
        return false;
    }
    *para_end = end;
    size_t content_end = 0u;
    size_t cursor = end;
    while (cursor > 0u) {
        size_t start = prev_line_start(message, cursor, &content_end);
        if (range_is_blank(message, start, content_end)) {
            break;
        }
        cursor = start;
    }
    *para_start = cursor;
    return true;
}

static core_str_t strip_cr(core_str_t line) {
    if (line.len > 0u && line.ptr[line.len - 1u] == '\r') {
        line.len--;
    }
    return line;
}

bool landmark_next_line(core_str_t text, size_t *index, core_str_t *line) {
    if (*index >= text.len) {
        return false;
    }
    size_t start = *index;
    size_t stop = start;
    while (stop < text.len && text.ptr[stop] != '\n') {
        stop++;
    }
    *index = stop < text.len ? stop + 1u : stop;
    *line = strip_cr((core_str_t){text.ptr + start, stop - start});
    return true;
}

bool landmark_is_folded(core_str_t line) {
    return line.len > 0u && is_blank_byte(line.ptr[0]);
}

bool landmark_take_prefix(core_str_t line, const char *key, core_str_t *value) {
    core_str_t prefix = core_str_from_cstr(key);
    if (!core_str_starts_with(line, prefix)) {
        return false;
    }
    value->ptr = line.ptr + prefix.len;
    value->len = line.len - prefix.len;
    return true;
}

static bool is_word_byte(unsigned char byte_value) {
    bool is_digit = byte_value >= (unsigned char)'0' && byte_value <= (unsigned char)'9';
    bool is_lower = byte_value >= (unsigned char)'a' && byte_value <= (unsigned char)'z';
    bool is_upper = byte_value >= (unsigned char)'A' && byte_value <= (unsigned char)'Z';
    return is_digit || is_lower || is_upper || byte_value == '-';
}

static bool is_trailer(core_str_t line) {
    size_t length = 0u;
    while (length < line.len && is_word_byte((unsigned char)line.ptr[length])) {
        length++;
    }
    core_str_t rest = {line.ptr + length, line.len - length};
    return length > 0u && core_str_starts_with(rest, core_str_from_cstr(": "));
}

static bool all_trailers(core_str_t paragraph) {
    size_t index = 0u;
    core_str_t line = {NULL, 0u};
    bool after_trailer = false;
    while (landmark_next_line(paragraph, &index, &line)) {
        if (!is_trailer(line) && !(after_trailer && landmark_is_folded(line))) {
            return false;
        }
        after_trailer = true;
    }
    return after_trailer;
}

landmark_join landmark_join_of(core_str_t message) {
    landmark_join join = {message, separator_newlines(message)};
    size_t start = 0u;
    size_t end = 0u;
    if (!landmark_last_paragraph(message, &start, &end) || start == 0u) {
        return join;
    }
    if (all_trailers((core_str_t){message.ptr + start, end - start})) {
        join.kept.len = end;
        join.newlines = message.ptr[end - 1u] == '\n' ? 0u : 1u;
    }
    return join;
}

bool landmark_has_room(const core_buf_t *into, size_t needed) {
    return !core_buf_overflow(into) && into->cap > 0u && into->cap - 1u - into->len >= needed;
}
