#include "lib/fmt/landmark/landmark.h"

#include <string.h>

#include "lib/fmt/landmark/src/landmark_check.h"
#include "lib/fmt/landmark/src/landmark_text.h"

static const char key_landing[] = "Landing: ";
static const char key_change[] = "Landing-change: ";
static const char key_question[] = "Landing-question: ";
static const char key_takes_back[] = "Landing-takes-back: ";
static const char sha_prefix[] = "sha256:";

typedef struct landmark_seen {
    bool any;
    bool landing;
    bool question;
    bool takes_back;
} landmark_seen;

static bool add_bounded(size_t *total, size_t piece) {
    if (piece > LANDMARK_MESSAGE_BYTES || *total > LANDMARK_MESSAGE_BYTES - piece) {
        return false;
    }
    *total += piece;
    return true;
}

static bool measure_changes_and_breaks(const landmark_mark *mark, size_t *total) {
    for (uint32_t index = 0u; index < mark->change_count; index++) {
        size_t row_len = (sizeof key_change - 1u) + landmark_u32_digits(mark->changes[index].change) + 1u +
                         landmark_u32_digits(mark->changes[index].version) + 1u;
        if (!add_bounded(total, row_len)) {
            return false;
        }
    }
    for (uint32_t index = 0u; index < mark->break_count; index++) {
        size_t row_len = core_str_from_cstr(landmark_key_breaks).len + mark->breaks[index].len + 1u;
        if (!add_bounded(total, row_len)) {
            return false;
        }
    }
    return true;
}

static bool measure_header(const landmark_mark *mark, size_t *sum) {
    size_t landing_len = (sizeof key_landing - 1u) + landmark_u32_digits(mark->landing) + 1u +
                         landmark_u32_digits(mark->place) + 1u + landmark_u32_digits(mark->total) + 1u;
    size_t question_len = (sizeof key_question - 1u) + (sizeof sha_prefix - 1u) + LANDMARK_QUESTION_HEX + 1u;
    if (!add_bounded(sum, landing_len) || !add_bounded(sum, question_len)) {
        return false;
    }
    if (mark->takes_back != 0u) {
        size_t back_len = (sizeof key_takes_back - 1u) + landmark_u32_digits(mark->takes_back) + 1u;
        return add_bounded(sum, back_len);
    }
    return true;
}

static bool measure_total(landmark_join join, const landmark_mark *mark, size_t *total) {
    size_t sum = 0u;
    if (!add_bounded(&sum, join.kept.len) || !add_bounded(&sum, join.newlines)) {
        return false;
    }
    if (!measure_header(mark, &sum) || !measure_changes_and_breaks(mark, &sum)) {
        return false;
    }
    *total = sum;
    return true;
}

static void emit_landing_and_changes(core_buf_t *into, const landmark_mark *mark) {
    core_buf_put_str(into, core_str_from_cstr(key_landing));
    core_buf_put_u64(into, mark->landing);
    core_buf_put_char(into, ' ');
    core_buf_put_u64(into, mark->place);
    core_buf_put_char(into, '/');
    core_buf_put_u64(into, mark->total);
    core_buf_put_char(into, '\n');
    for (uint32_t index = 0u; index < mark->change_count; index++) {
        core_buf_put_str(into, core_str_from_cstr(key_change));
        core_buf_put_u64(into, mark->changes[index].change);
        core_buf_put_char(into, '.');
        core_buf_put_u64(into, mark->changes[index].version);
        core_buf_put_char(into, '\n');
    }
}

static void emit_question_and_breaks(core_buf_t *into, const landmark_mark *mark) {
    core_buf_put_str(into, core_str_from_cstr(key_question));
    core_buf_put_str(into, core_str_from_cstr(sha_prefix));
    core_buf_put_str(into, mark->question);
    core_buf_put_char(into, '\n');
    if (mark->takes_back != 0u) {
        core_buf_put_str(into, core_str_from_cstr(key_takes_back));
        core_buf_put_u64(into, mark->takes_back);
        core_buf_put_char(into, '\n');
    }
    for (uint32_t index = 0u; index < mark->break_count; index++) {
        core_buf_put_str(into, core_str_from_cstr(landmark_key_breaks));
        core_buf_put_str(into, mark->breaks[index]);
        core_buf_put_char(into, '\n');
    }
}

static void emit_block(core_buf_t *into, const landmark_mark *mark) {
    emit_landing_and_changes(into, mark);
    emit_question_and_breaks(into, mark);
}

static landmark_refusal check_write_inputs(core_str_t message, const landmark_mark *mark, const core_buf_t *into) {
    if (mark == NULL || into == NULL || (message.ptr == NULL && message.len > 0u)) {
        return landmark_refuse(LANDMARK_BAD_ARGUMENT, 0u);
    }
    if (message.len > LANDMARK_MESSAGE_BYTES) {
        return landmark_refuse(LANDMARK_TOO_LONG, 0u);
    }
    landmark_refusal refusal = landmark_check_message_r15(message, 1u);
    if (refusal.fault != LANDMARK_FINE) {
        return refusal;
    }
    return landmark_validate_mark(mark);
}

landmark_refusal landmark_write(core_str_t message, const landmark_mark *mark, core_buf_t *into) {
    landmark_refusal refusal = check_write_inputs(message, mark, into);
    if (refusal.fault != LANDMARK_FINE) {
        return refusal;
    }
    landmark_join join = landmark_join_of(message);
    size_t total = 0u;
    if (!measure_total(join, mark, &total)) {
        return landmark_refuse(LANDMARK_TOO_LONG, 0u);
    }
    if (!landmark_has_room(into, total)) {
        return landmark_refuse(LANDMARK_NO_ROOM, 0u);
    }
    core_buf_put_str(into, join.kept);
    for (size_t index = 0u; index < join.newlines; index++) {
        core_buf_put_char(into, '\n');
    }
    emit_block(into, mark);
    return landmark_refuse(LANDMARK_FINE, 0u);
}

static bool parse_u32_before(core_str_t value, size_t *cursor, char stop, uint32_t *out_value) {
    if (!landmark_parse_u32(value, cursor, out_value)) {
        return false;
    }
    if (*cursor >= value.len || value.ptr[*cursor] != stop) {
        return false;
    }
    (*cursor)++;
    return true;
}

static landmark_refusal parse_landing_line(core_str_t value, uint32_t line_number, landmark_mark *mark,
                                           landmark_seen *seen) {
    if (seen->landing) {
        return landmark_refuse(LANDMARK_LANDING_TWICE, line_number);
    }
    size_t cursor = 0u;
    uint32_t landing = 0u;
    uint32_t place = 0u;
    uint32_t total = 0u;
    if (!parse_u32_before(value, &cursor, ' ', &landing) || !parse_u32_before(value, &cursor, '/', &place)) {
        return landmark_refuse(LANDMARK_BAD_LANDING, line_number);
    }
    if (!landmark_parse_u32(value, &cursor, &total) || cursor != value.len || place > total) {
        return landmark_refuse(LANDMARK_BAD_LANDING, line_number);
    }
    seen->landing = true;
    mark->landing = landing;
    mark->place = place;
    mark->total = total;
    return landmark_refuse(LANDMARK_FINE, 0u);
}

static landmark_refusal parse_change_line(core_str_t value, uint32_t line_number, landmark_mark *mark) {
    if (mark->change_count >= LANDMARK_CHANGES_MOST) {
        return landmark_refuse(LANDMARK_TOO_MANY_CHANGES, line_number);
    }
    size_t cursor = 0u;
    landmark_change entry = {0u, 0u};
    if (!landmark_parse_u32(value, &cursor, &entry.change) || cursor >= value.len || value.ptr[cursor] != '.') {
        return landmark_refuse(LANDMARK_BAD_CHANGE, line_number);
    }
    cursor++;
    if (!landmark_parse_u32(value, &cursor, &entry.version) || cursor != value.len) {
        return landmark_refuse(LANDMARK_BAD_CHANGE, line_number);
    }
    if (landmark_change_seen(mark, mark->change_count, entry)) {
        return landmark_refuse(LANDMARK_CHANGE_TWICE, line_number);
    }
    mark->changes[mark->change_count] = entry;
    mark->change_count++;
    return landmark_refuse(LANDMARK_FINE, 0u);
}

static landmark_refusal parse_question_line(core_str_t value, uint32_t line_number, landmark_mark *mark,
                                            landmark_seen *seen) {
    if (seen->question) {
        return landmark_refuse(LANDMARK_QUESTION_TWICE, line_number);
    }
    core_str_t prefix = core_str_from_cstr(sha_prefix);
    if (!core_str_starts_with(value, prefix)) {
        return landmark_refuse(LANDMARK_BAD_QUESTION, line_number);
    }
    core_str_t digest = {value.ptr + prefix.len, value.len - prefix.len};
    if (!landmark_is_hex(digest)) {
        return landmark_refuse(LANDMARK_BAD_QUESTION, line_number);
    }
    seen->question = true;
    mark->question = digest;
    return landmark_refuse(LANDMARK_FINE, 0u);
}

static landmark_refusal parse_takes_back_line(core_str_t value, uint32_t line_number, landmark_mark *mark,
                                              landmark_seen *seen) {
    if (seen->takes_back) {
        return landmark_refuse(LANDMARK_TAKES_BACK_TWICE, line_number);
    }
    size_t cursor = 0u;
    uint32_t takes_back = 0u;
    if (!landmark_parse_u32(value, &cursor, &takes_back) || cursor != value.len) {
        return landmark_refuse(LANDMARK_BAD_TAKES_BACK, line_number);
    }
    seen->takes_back = true;
    mark->takes_back = takes_back;
    return landmark_refuse(LANDMARK_FINE, 0u);
}

typedef struct landmark_reader {
    landmark_mark *mark;
    landmark_seen *seen;
    uint32_t line_number;
} landmark_reader;

static bool parse_required_line(core_str_t line, landmark_reader *reader, landmark_refusal *out_refusal) {
    core_str_t value = {NULL, 0u};
    if (landmark_take_prefix(line, key_landing, &value)) {
        *out_refusal = parse_landing_line(value, reader->line_number, reader->mark, reader->seen);
        return true;
    }
    if (landmark_take_prefix(line, key_change, &value)) {
        *out_refusal = parse_change_line(value, reader->line_number, reader->mark);
        return true;
    }
    if (landmark_take_prefix(line, key_question, &value)) {
        *out_refusal = parse_question_line(value, reader->line_number, reader->mark, reader->seen);
        return true;
    }
    return false;
}

static bool parse_optional_line(core_str_t line, landmark_reader *reader, landmark_refusal *out_refusal) {
    core_str_t value = {NULL, 0u};
    if (landmark_take_prefix(line, key_takes_back, &value)) {
        *out_refusal = parse_takes_back_line(value, reader->line_number, reader->mark, reader->seen);
        return true;
    }
    if (landmark_take_prefix(line, landmark_key_breaks, &value)) {
        *out_refusal = landmark_add_break(value, reader->line_number, reader->mark);
        return true;
    }
    return false;
}

static landmark_refusal parse_line(core_str_t line, uint32_t line_number, landmark_mark *mark, landmark_seen *seen) {
    if (!landmark_starts_landing(line)) {
        return landmark_refuse(LANDMARK_FINE, 0u);
    }
    seen->any = true;
    landmark_reader reader = {mark, seen, line_number};
    landmark_refusal refusal = {LANDMARK_FINE, 0u};
    if (parse_required_line(line, &reader, &refusal)) {
        return refusal;
    }
    if (parse_optional_line(line, &reader, &refusal)) {
        return refusal;
    }
    return landmark_refuse(LANDMARK_UNKNOWN_LINE, line_number);
}

static landmark_refusal check_complete(const landmark_mark *mark, const landmark_seen *seen) {
    if (!seen->any) {
        return landmark_refuse(LANDMARK_NO_BLOCK, 0u);
    }
    if (!seen->landing) {
        return landmark_refuse(LANDMARK_MISSING_LANDING, 0u);
    }
    if (mark->change_count == 0u) {
        return landmark_refuse(LANDMARK_MISSING_CHANGE, 0u);
    }
    if (!seen->question) {
        return landmark_refuse(LANDMARK_MISSING_QUESTION, 0u);
    }
    return landmark_refuse(LANDMARK_FINE, 0u);
}

static landmark_refusal parse_paragraph(core_str_t paragraph, uint32_t first_line, landmark_mark *mark,
                                        landmark_seen *seen) {
    uint32_t line_number = first_line;
    size_t index = 0u;
    core_str_t line = {NULL, 0u};
    while (landmark_next_line(paragraph, &index, &line)) {
        landmark_refusal refusal = parse_line(line, line_number, mark, seen);
        if (refusal.fault != LANDMARK_FINE) {
            return refusal;
        }
        line_number++;
    }
    return landmark_refuse(LANDMARK_FINE, 0u);
}

static landmark_refusal read_inner(core_str_t message, landmark_mark *mark) {
    size_t para_start = 0u;
    size_t para_end = 0u;
    if (!landmark_last_paragraph(message, &para_start, &para_end)) {
        return landmark_refuse(LANDMARK_NO_BLOCK, 0u);
    }
    core_str_t before = {message.ptr, para_start};
    landmark_refusal refusal = landmark_check_message_r15(before, 1u);
    if (refusal.fault != LANDMARK_FINE) {
        return refusal;
    }
    landmark_seen seen = {false, false, false, false};
    core_str_t paragraph = {message.ptr + para_start, para_end - para_start};
    refusal = parse_paragraph(paragraph, landmark_line_number(message, para_start), mark, &seen);
    if (refusal.fault != LANDMARK_FINE) {
        return refusal;
    }
    return check_complete(mark, &seen);
}

landmark_refusal landmark_read(core_str_t message, landmark_mark *mark) {
    if (mark == NULL) {
        return landmark_refuse(LANDMARK_BAD_ARGUMENT, 0u);
    }
    memset(mark, 0, sizeof *mark);
    if (message.ptr == NULL && message.len > 0u) {
        return landmark_refuse(LANDMARK_BAD_ARGUMENT, 0u);
    }
    if (message.len > LANDMARK_MESSAGE_BYTES) {
        return landmark_refuse(LANDMARK_TOO_LONG, 0u);
    }
    landmark_refusal refusal = read_inner(message, mark);
    if (refusal.fault != LANDMARK_FINE) {
        memset(mark, 0, sizeof *mark);
    }
    return refusal;
}
