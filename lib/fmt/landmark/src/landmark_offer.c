#include <string.h>

#include "lib/fmt/landmark/landmark.h"
#include "lib/fmt/landmark/src/landmark_check.h"
#include "lib/fmt/landmark/src/landmark_text.h"

static landmark_refusal take_offer_line(core_str_t line, uint32_t line_number, landmark_mark *mark, bool *after_break) {
    if (*after_break && landmark_is_folded(line)) {
        return landmark_refuse(LANDMARK_BAD_BREAK, line_number);
    }
    core_str_t path = {NULL, 0u};
    *after_break = landmark_take_prefix(line, landmark_key_breaks, &path);
    if (*after_break) {
        return landmark_add_break(path, line_number, mark);
    }
    if (landmark_starts_landing(line)) {
        return landmark_refuse(LANDMARK_MESSAGE_HAS_LANDING, line_number);
    }
    return landmark_refuse(LANDMARK_FINE, 0u);
}

static landmark_refusal collect_breaks(core_str_t paragraph, uint32_t first_line, landmark_mark *mark) {
    uint32_t line_number = first_line;
    size_t index = 0u;
    core_str_t line = {NULL, 0u};
    bool after_break = false;
    while (landmark_next_line(paragraph, &index, &line)) {
        landmark_refusal refusal = take_offer_line(line, line_number, mark, &after_break);
        if (refusal.fault != LANDMARK_FINE) {
            return refusal;
        }
        line_number++;
    }
    return landmark_refuse(LANDMARK_FINE, 0u);
}

static void put_author(core_str_t message, size_t para_start, core_buf_t *author) {
    size_t before = core_buf_len(author);
    core_buf_put_str(author, (core_str_t){message.ptr, para_start});
    size_t index = para_start;
    size_t start = index;
    core_str_t line = {NULL, 0u};
    core_str_t path = {NULL, 0u};
    while (landmark_next_line(message, &index, &line)) {
        if (!landmark_take_prefix(line, landmark_key_breaks, &path)) {
            core_buf_put_str(author, (core_str_t){message.ptr + start, index - start});
        }
        start = index;
    }
    core_str_t whole = core_buf_str(author);
    core_str_t added = {whole.ptr + before, whole.len - before};
    core_buf_truncate(author, before + landmark_text_end(added));
}

static landmark_refusal parse_offer(core_str_t message, landmark_mark *mark, size_t *para_start) {
    size_t start = 0u;
    size_t end = 0u;
    if (!landmark_last_paragraph(message, &start, &end)) {
        return landmark_refuse(LANDMARK_FINE, 0u);
    }
    if (start == 0u) {
        start = end;
    }
    *para_start = start;
    landmark_refusal refusal = landmark_check_message_r15((core_str_t){message.ptr, start}, 1u);
    if (refusal.fault != LANDMARK_FINE) {
        return refusal;
    }
    core_str_t paragraph = {message.ptr + start, end - start};
    return collect_breaks(paragraph, landmark_line_number(message, start), mark);
}

static landmark_refusal read_offer(core_str_t message, landmark_mark *mark, core_buf_t *author) {
    size_t para_start = 0u;
    landmark_refusal refusal = parse_offer(message, mark, &para_start);
    if (refusal.fault != LANDMARK_FINE) {
        return refusal;
    }
    if (!landmark_has_room(author, message.len)) {
        return landmark_refuse(LANDMARK_NO_ROOM, 0u);
    }
    put_author(message, para_start, author);
    return refusal;
}

landmark_refusal landmark_read_offer(core_str_t message, landmark_mark *mark, core_buf_t *author) {
    if (mark == NULL) {
        return landmark_refuse(LANDMARK_BAD_ARGUMENT, 0u);
    }
    memset(mark, 0, sizeof *mark);
    if (author == NULL || (message.ptr == NULL && message.len > 0u)) {
        return landmark_refuse(LANDMARK_BAD_ARGUMENT, 0u);
    }
    if (message.len > LANDMARK_MESSAGE_BYTES) {
        return landmark_refuse(LANDMARK_TOO_LONG, 0u);
    }
    landmark_refusal refusal = read_offer(message, mark, author);
    if (refusal.fault != LANDMARK_FINE) {
        memset(mark, 0, sizeof *mark);
    }
    return refusal;
}
