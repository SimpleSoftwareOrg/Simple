#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/sha256/sha256.h"
#include "tools/lake/tickets/src/laketickets_internal.h"

static uint32_t put_sign(char *target, const unsigned char *bytes, size_t step, uint32_t out) {
    if (step == 1 && (bytes[0] < 32 || bytes[0] == 127)) {
        target[out] = ' ';
        return out + 1;
    }
    for (size_t copy = 0; copy < step; copy++) target[out++] = (char)bytes[copy];
    return out;
}

void laketickets_clean_title(laketickets_row *row, core_str_t title) {
    const unsigned char *bytes = (const unsigned char *)title.ptr;
    size_t pos = 0;
    uint32_t out = 0;
    while (pos < title.len) {
        size_t step = json_utf8_seq_len(bytes + pos, title.len - pos);
        if (step == 0) break;
        if (json_utf8_hidden(bytes + pos, step) && !json_utf8_in_emoji(bytes, title.len, pos)) {
            pos += step;
            continue;
        }
        if (step > LAKETICKETS_TITLE_BYTES - out) break;
        out = put_sign(row->title, bytes + pos, step, out);
        pos += step;
    }
    row->title_length = out;
}

static bool has_tie(const laketickets_book *book, const laketickets_tie *wanted) {
    for (uint32_t index = book->now.first_tie; index < book->tie_count; index++) {
        const laketickets_tie *held = &book->ties[index];
        if (held->project == wanted->project && held->number == wanted->number && held->is_child == wanted->is_child) return true;
    }
    return false;
}

static void keep_number(laketickets_book *book, core_str_t body, const fmtissue_number *item) {
    core_str_t repo = {item->project.length == 0 ? NULL : body.ptr + item->project.start, item->project.length};
    laketickets_tie tie = {0};
    if (item->tie != FMTISSUE_AFTER && item->tie != FMTISSUE_NEEDS && item->tie != FMTISSUE_CHILD) return;
    tie.project = laketickets_project_of(book, book->now.project, repo);
    tie.number = item->number;
    tie.row = UINT32_MAX;
    tie.is_child = item->tie == FMTISSUE_CHILD;
    if (!has_tie(book, &tie)) book->ties[book->tie_count++] = tie;
}

static void take_counts(laketickets_book *book, core_str_t body) {
    const fmtissue *parts = &book->parts;
    if (parts->pieces_cut > 0 || parts->boxes_cut > 0 || parts->numbers_cut > 0) book->now.look |= LAKETICKETS_CUT;
    book->now.has_goal = fmtissue_piece_of(parts, FMTISSUE_GOAL) != NULL;
    book->now.has_done = fmtissue_piece_of(parts, FMTISSUE_DONE_WHEN) != NULL;
    for (uint32_t index = 0; index < parts->box_count; index++) {
        if (parts->boxes[index].ticked) {
            book->now.boxes_ticked++;
        } else {
            book->now.boxes_open++;
        }
    }
    for (uint32_t index = 0; index < parts->number_count; index++) keep_number(book, body, &parts->numbers[index]);
}

static void take_parent(laketickets_book *book, core_str_t slice) {
    const fmtissue *parts = &book->parts;
    core_str_t repo;
    if (parts->parents == 0) return;
    repo = (core_str_t){parts->parent.project.length == 0 ? NULL : slice.ptr + parts->parent.project.start, parts->parent.project.length};
    book->now.has_parent = true;
    if (parts->parents > 1) book->now.look |= LAKETICKETS_TWO_PARENTS;
    book->now.parent = (laketickets_tie){laketickets_project_of(book, book->now.project, repo), parts->parent.number, UINT32_MAX, LAKETICKETS_OPEN, false};
}

void laketickets_take_body(laketickets_book *book, core_str_t body, bool overlong) {
    core_str_t slice = {body.len == 0 ? "" : body.ptr, body.len};
    if (overlong) {
        book->now.look |= LAKETICKETS_TOO_LONG;
        return;
    }
    book->now.has_digest = sha256_of(slice.ptr, slice.len, book->now.digest);
    book->now.length = slice.len;
    if (!fmtissue_read(slice, &book->parts)) {
        book->now.look |= LAKETICKETS_TOO_LONG;
        return;
    }
    take_counts(book, slice);
    take_parent(book, slice);
}
