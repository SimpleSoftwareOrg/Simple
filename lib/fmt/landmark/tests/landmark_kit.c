#include "lib/fmt/landmark/tests/landmark_kit.h"

#include <string.h>

const char landmark_kit_question_hex[LANDMARK_QUESTION_HEX + 1] =
    "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

void landmark_kit_fill_mark(landmark_mark *mark) {
    memset(mark, 0, sizeof *mark);
    mark->landing = 412u;
    mark->place = 2u;
    mark->total = 3u;
    mark->change_count = 1u;
    mark->changes[0].change = 57u;
    mark->changes[0].version = 2u;
    mark->question = (core_str_t){landmark_kit_question_hex, LANDMARK_QUESTION_HEX};
    mark->takes_back = 0u;
    mark->break_count = 0u;
}

bool landmark_kit_changes_equal(const landmark_mark *left, const landmark_mark *right) {
    if (left->change_count != right->change_count) {
        return false;
    }
    for (uint32_t index = 0u; index < left->change_count; index++) {
        if (left->changes[index].change != right->changes[index].change ||
            left->changes[index].version != right->changes[index].version) {
            return false;
        }
    }
    return true;
}

bool landmark_kit_breaks_equal(const landmark_mark *left, const landmark_mark *right) {
    if (left->break_count != right->break_count) {
        return false;
    }
    for (uint32_t index = 0u; index < left->break_count; index++) {
        if (!core_str_eq(left->breaks[index], right->breaks[index])) {
            return false;
        }
    }
    return true;
}

bool landmark_kit_marks_equal(const landmark_mark *left, const landmark_mark *right) {
    if (left->landing != right->landing || left->place != right->place || left->total != right->total) {
        return false;
    }
    if (left->takes_back != right->takes_back || !core_str_eq(left->question, right->question)) {
        return false;
    }
    return landmark_kit_changes_equal(left, right) && landmark_kit_breaks_equal(left, right);
}

core_str_t landmark_kit_write(landmark_kit_output *output, core_str_t message, const landmark_mark *mark) {
    (void)core_buf_init(&output->buf, output->room, sizeof output->room);
    output->refusal = landmark_write(message, mark, &output->buf);
    return core_buf_str(&output->buf);
}
