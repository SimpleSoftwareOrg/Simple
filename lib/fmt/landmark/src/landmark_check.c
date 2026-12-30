#include "lib/fmt/landmark/src/landmark_check.h"

#include "lib/fmt/landmark/src/landmark_text.h"

enum {
    LANDING_PREFIX_LEN = 7,
    DECIMAL_BASE = 10,
    ASCII_CONTROL_END = 0x1f,
    ASCII_DELETE = 0x7f
};

landmark_refusal landmark_refuse(landmark_fault fault, uint32_t line) {
    landmark_refusal refusal = {fault, line};
    return refusal;
}

static bool same_letter(char byte_value, char lower, char upper) {
    return byte_value == lower || byte_value == upper;
}

bool landmark_starts_landing(core_str_t line) {
    static const char lower[] = "landing";
    static const char upper[] = "LANDING";
    if (line.len < LANDING_PREFIX_LEN) {
        return false;
    }
    for (size_t index = 0u; index < LANDING_PREFIX_LEN; index++) {
        if (!same_letter(line.ptr[index], lower[index], upper[index])) {
            return false;
        }
    }
    return true;
}

static bool is_lower_hex_byte(unsigned char byte_value) {
    bool is_digit = byte_value >= (unsigned char)'0' && byte_value <= (unsigned char)'9';
    bool is_alpha = byte_value >= (unsigned char)'a' && byte_value <= (unsigned char)'f';
    return is_digit || is_alpha;
}

bool landmark_is_hex(core_str_t text) {
    if (text.ptr == NULL || text.len != LANDMARK_QUESTION_HEX) {
        return false;
    }
    for (size_t index = 0u; index < LANDMARK_QUESTION_HEX; index++) {
        if (!is_lower_hex_byte((unsigned char)text.ptr[index])) {
            return false;
        }
    }
    return true;
}

static bool is_bad_path_byte(unsigned char byte_value) {
    return byte_value <= ASCII_CONTROL_END || byte_value == ASCII_DELETE || byte_value == '\\';
}

static bool is_dot_segment(core_str_t path, size_t start, size_t length) {
    if (length == 0u) {
        return true;
    }
    if (length == 1u && path.ptr[start] == '.') {
        return true;
    }
    if (length == sizeof ".." - 1u && path.ptr[start] == '.' && path.ptr[start + 1u] == '.') {
        return true;
    }
    return false;
}

static bool has_valid_path_bounds(core_str_t path) {
    return path.ptr != NULL && path.len > 0u && path.len <= LANDMARK_PATH_BYTES;
}

bool landmark_is_valid_path(core_str_t path) {
    if (!has_valid_path_bounds(path)) {
        return false;
    }
    size_t segment_start = 0u;
    for (size_t index = 0u; index < path.len; index++) {
        unsigned char byte_value = (unsigned char)path.ptr[index];
        if (is_bad_path_byte(byte_value)) {
            return false;
        }
        if (byte_value == '/') {
            if (is_dot_segment(path, segment_start, index - segment_start)) {
                return false;
            }
            segment_start = index + 1u;
        }
    }
    return !is_dot_segment(path, segment_start, path.len - segment_start);
}

static bool read_digit(unsigned char byte_value, uint32_t *digit) {
    if (byte_value < (unsigned char)'0' || byte_value > (unsigned char)'9') {
        return false;
    }
    *digit = (uint32_t)(byte_value - (unsigned char)'0');
    return true;
}

bool landmark_parse_u32(core_str_t text, size_t *cursor, uint32_t *value) {
    size_t index = *cursor;
    uint32_t result = 0u;
    uint32_t digit = 0u;
    if (index >= text.len || !read_digit((unsigned char)text.ptr[index], &digit) || digit == 0u) {
        return false;
    }
    while (index < text.len && read_digit((unsigned char)text.ptr[index], &digit)) {
        if (result > (UINT32_MAX - digit) / DECIMAL_BASE) {
            return false;
        }
        result = result * DECIMAL_BASE + digit;
        index++;
    }
    *cursor = index;
    *value = result;
    return true;
}

size_t landmark_u32_digits(uint32_t value) {
    size_t digits = 1u;
    uint32_t current = value;
    while (current >= DECIMAL_BASE) {
        current /= DECIMAL_BASE;
        digits++;
    }
    return digits;
}

bool landmark_change_seen(const landmark_mark *mark, uint32_t count, landmark_change entry) {
    for (uint32_t index = 0u; index < count; index++) {
        if (mark->changes[index].change == entry.change && mark->changes[index].version == entry.version) {
            return true;
        }
    }
    return false;
}

bool landmark_break_seen(const landmark_mark *mark, uint32_t count, core_str_t path) {
    for (uint32_t index = 0u; index < count; index++) {
        if (core_str_eq(mark->breaks[index], path)) {
            return true;
        }
    }
    return false;
}

landmark_refusal landmark_check_message_r15(core_str_t text, uint32_t first_line) {
    size_t index = 0u;
    uint32_t line_number = first_line;
    core_str_t line = {NULL, 0u};
    while (landmark_next_line(text, &index, &line)) {
        if (landmark_starts_landing(line)) {
            return landmark_refuse(LANDMARK_MESSAGE_HAS_LANDING, line_number);
        }
        line_number++;
    }
    return landmark_refuse(LANDMARK_FINE, 0u);
}

landmark_refusal landmark_add_break(core_str_t value, uint32_t line_number, landmark_mark *mark) {
    if (mark->break_count >= LANDMARK_BREAKS_MOST) {
        return landmark_refuse(LANDMARK_TOO_MANY_BREAKS, line_number);
    }
    if (!landmark_is_valid_path(value)) {
        return landmark_refuse(LANDMARK_BAD_BREAK, line_number);
    }
    if (landmark_break_seen(mark, mark->break_count, value)) {
        return landmark_refuse(LANDMARK_BREAK_TWICE, line_number);
    }
    mark->breaks[mark->break_count] = value;
    mark->break_count++;
    return landmark_refuse(LANDMARK_FINE, 0u);
}

static landmark_refusal validate_changes(const landmark_mark *mark) {
    if (mark->change_count == 0u) {
        return landmark_refuse(LANDMARK_MISSING_CHANGE, 0u);
    }
    if (mark->change_count > LANDMARK_CHANGES_MOST) {
        return landmark_refuse(LANDMARK_TOO_MANY_CHANGES, LANDMARK_CHANGES_MOST + 1u);
    }
    for (uint32_t index = 0u; index < mark->change_count; index++) {
        landmark_change entry = mark->changes[index];
        if (entry.change == 0u || entry.version == 0u) {
            return landmark_refuse(LANDMARK_BAD_CHANGE, index + 1u);
        }
        if (landmark_change_seen(mark, index, entry)) {
            return landmark_refuse(LANDMARK_CHANGE_TWICE, index + 1u);
        }
    }
    return landmark_refuse(LANDMARK_FINE, 0u);
}

static landmark_refusal validate_breaks(const landmark_mark *mark) {
    if (mark->break_count > LANDMARK_BREAKS_MOST) {
        return landmark_refuse(LANDMARK_TOO_MANY_BREAKS, LANDMARK_BREAKS_MOST + 1u);
    }
    for (uint32_t index = 0u; index < mark->break_count; index++) {
        core_str_t path = mark->breaks[index];
        if (!landmark_is_valid_path(path)) {
            return landmark_refuse(LANDMARK_BAD_BREAK, index + 1u);
        }
        if (landmark_break_seen(mark, index, path)) {
            return landmark_refuse(LANDMARK_BREAK_TWICE, index + 1u);
        }
    }
    return landmark_refuse(LANDMARK_FINE, 0u);
}

landmark_refusal landmark_validate_mark(const landmark_mark *mark) {
    if (mark->landing == 0u || mark->place == 0u || mark->total == 0u || mark->place > mark->total) {
        return landmark_refuse(LANDMARK_BAD_LANDING, 0u);
    }
    landmark_refusal refusal = validate_changes(mark);
    if (refusal.fault != LANDMARK_FINE) {
        return refusal;
    }
    if (!landmark_is_hex(mark->question)) {
        return landmark_refuse(LANDMARK_BAD_QUESTION, 0u);
    }
    return validate_breaks(mark);
}

static const char *const landmark_fault_names[] = {
    "fine",
    "bad argument",
    "too long",
    "no room",
    "message has landing line",
    "no landing block",
    "unknown landing line",
    "missing landing line",
    "missing landing change",
    "missing landing question",
    "landing line twice",
    "landing question twice",
    "landing takes back twice",
    "landing change twice",
    "landing breaks twice",
    "too many landing changes",
    "too many landing breaks",
    "bad landing line",
    "bad landing change",
    "bad landing question",
    "bad landing takes back",
    "bad landing breaks",
};

const char *landmark_fault_text(landmark_fault fault) {
    if ((size_t)fault >= sizeof landmark_fault_names / sizeof landmark_fault_names[0]) {
        return "unknown fault";
    }
    return landmark_fault_names[fault];
}
