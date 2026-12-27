#include "apps/club/clubd/press_ask/src/press_ask_internal.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"

typedef struct press_ask_label {
    const char *row;
    const char *says;
} press_ask_label;

typedef struct press_ask_left {
    const char *start;
    bool exact;
    uint8_t reserved[7];
} press_ask_left;

static const press_ask_label PRESS_ASK_FIRST[] = {
    {.row = "channel_name: ", .says = "Channel: "},
    {.row = "title: ", .says = "Event: "},
    {.row = "after approve: ", .says = "After your yes: "},
    {.row = "online: ", .says = "Online now: "},
};

static const press_ask_label PRESS_ASK_LABELS[] = {
    {.row = "button: ", .says = "Button: "},     {.row = "starts: ", .says = "Starts: "},     {.row = "ends: ", .says = "Ends: "},
    {.row = "date: ", .says = "Event date: "},   {.row = "lang: ", .says = "Language: "},     {.row = "revision: ", .says = "Version: "},
    {.row = "state: ", .says = "State: "},       {.row = "needs: ", .says = "Needs: "},       {.row = "proposed: ", .says = "Proposed: "},
    {.row = "images: ", .says = "Picture: "},   {.row = "week: ", .says = "In the week: "},
    {.row = "picture: ", .says = "Picture online: "},
};

static const press_ask_left PRESS_ASK_LEFT_OUT[] = {
    {.start = "post: "},
    {.start = "event: "},
    {.start = "channel: "},
    {.start = "text_blob: "},
    {.start = "written: "},
    {.start = "content_hash: "},
    {.start = "do: "},
    {.start = "images: "},
    {.start = "publications:", .exact = true},
    {.start = "publications: "},
    {.start = "pub "},
    {.start = "more_publications="},
    {.start = "cut: none", .exact = true},
};

bool press_ask_starts(core_str_t row, const char *start, core_str_t *value) {
    const size_t len = strlen(start);
    if (row.len < len || memcmp(row.ptr, start, len) != 0) return false;
    *value = (core_str_t){.ptr = row.ptr + len, .len = row.len - len};
    return true;
}

bool press_ask_next_row(core_str_t rows, size_t *place, core_str_t *row) {
    size_t end = *place;
    if (*place >= rows.len) return false;
    while (end < rows.len && rows.ptr[end] != '\n') end++;
    *row = (core_str_t){.ptr = rows.ptr + *place, .len = end - *place};
    *place = end + 1u;
    return !core_str_eq(*row, core_str_from_cstr("text:")) && !core_str_eq(*row, core_str_from_cstr("text: none"));
}

bool press_ask_find_row(core_str_t rows, const char *start, core_str_t *value) {
    size_t place = 0;
    core_str_t row;
    while (press_ask_next_row(rows, &place, &row)) {
        if (press_ask_starts(row, start, value)) return true;
    }
    return false;
}

bool press_ask_is_left_out(core_str_t row) {
    core_str_t value;
    if (core_str_eq(row, core_str_from_cstr("images: none"))) return false;
    for (size_t index = 0; index < sizeof PRESS_ASK_LEFT_OUT / sizeof PRESS_ASK_LEFT_OUT[0]; index++) {
        const press_ask_left *left = &PRESS_ASK_LEFT_OUT[index];
        if (press_ask_starts(row, left->start, &value) && (!left->exact || value.len == 0u)) return true;
    }
    return false;
}

static void press_ask_add_pieces(press_ask_out *out, core_str_t value) {
    core_str_t piece;
    while (press_ask_next_piece(&value, &piece)) press_ask_add(out, piece);
}

static void press_ask_put_labelled(press_ask_out *out, core_str_t row, const press_ask_label *label) {
    core_str_t kept = row;
    core_str_t value = row;
    const char *instead = "";
    if (!press_ask_cut_step(row, &kept, &instead)) kept = row;
    if (!press_ask_starts(kept, label->row, &value)) return;
    press_ask_add_words(out, label->says);
    if (press_ask_is_said(row)) press_ask_add_pieces(out, value);
    else press_ask_add(out, value);
    press_ask_add_words(out, instead);
    press_ask_end_line(out);
}

static void press_ask_rows_of(press_ask_out *out, core_str_t rows, const press_ask_label *label) {
    size_t place = 0;
    core_str_t row;
    core_str_t value;
    while (press_ask_next_row(rows, &place, &row)) {
        if (!press_ask_is_left_out(row) && press_ask_starts(row, label->row, &value)) press_ask_put_labelled(out, row, label);
    }
}

void press_ask_rows_first(press_ask_out *out, core_str_t rows) {
    for (size_t index = 0; index < sizeof PRESS_ASK_FIRST / sizeof PRESS_ASK_FIRST[0]; index++) {
        press_ask_rows_of(out, rows, &PRESS_ASK_FIRST[index]);
    }
}

static bool press_ask_is_first(core_str_t row) {
    core_str_t value;
    for (size_t index = 0; index < sizeof PRESS_ASK_FIRST / sizeof PRESS_ASK_FIRST[0]; index++) {
        if (press_ask_starts(row, PRESS_ASK_FIRST[index].row, &value)) return true;
    }
    return false;
}

static void press_ask_put_picture(press_ask_out *out, core_str_t value) {
    uint8_t digest[SHA256_BYTES];
    size_t space = 0;
    while (space < value.len && value.ptr[space] != ' ') space++;
    press_ask_add_words(out, "Picture: ");
    if (space + 1u >= value.len || value.ptr[space + 1u] == '(') {
        press_ask_add(out, value);
    } else {
        press_ask_add(out, (core_str_t){.ptr = value.ptr, .len = space});
        if (!sha256_of(value.ptr + space + 1u, value.len - space - 1u, digest)) out->lost = true;
        else press_ask_add_mark(out, digest);
    }
    press_ask_end_line(out);
}

static void press_ask_put_row(press_ask_out *out, core_str_t row) {
    core_str_t value;
    if (press_ask_starts(row, "image: ", &value)) {
        press_ask_put_picture(out, value);
        return;
    }
    for (size_t index = 0; index < sizeof PRESS_ASK_LABELS / sizeof PRESS_ASK_LABELS[0]; index++) {
        if (!press_ask_starts(row, PRESS_ASK_LABELS[index].row, &value)) continue;
        press_ask_put_labelled(out, row, &PRESS_ASK_LABELS[index]);
        return;
    }
    press_ask_line(out, "", row);
}

void press_ask_rows(press_ask_out *out, core_str_t rows) {
    size_t place = 0;
    core_str_t row;
    core_str_t value;
    bool is_place_said = false;
    while (press_ask_next_row(rows, &place, &row)) {
        if (row.len == 0u || press_ask_is_left_out(row) || press_ask_is_first(row)) continue;
        if (!is_place_said && press_ask_starts(row, "place: ", &value)) {
            is_place_said = true;
            continue;
        }
        press_ask_put_row(out, row);
    }
}
