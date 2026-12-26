#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/issuetext/issuetext.h"

enum { FUZZ_BYTES = 8192, FUZZ_ROOM = 2 * FUZZ_BYTES + 64 };

static char fuzz_room[FUZZ_BYTES + 1];
static char other_room[FUZZ_ROOM];
static fmtissue first;
static fmtissue second;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static core_str_t make_text(const uint8_t *data, size_t size) {
    static const char *const pieces[] = {"## Goal\n", "**What.** ", "## Done when\n", "**Done when**\n", "## Order\n", "**Order.** ", "## Depends on\n",
                                         "**Epic:** ", "### More\n", "**Stage** ", "after ", "#1", "#23", "a/b", ", ", "and ", "`", "```", "~~~",
                                         "\n", "\n", "- [ ] ", "- [x] a", "1. ", "(", ")", "Part of ", "> ", ". ", "**", " ", "x"};
    core_buf_t into;
    (void)core_buf_init(&into, fuzz_room, sizeof fuzz_room);
    if ((data[0] & 1u) != 0u) core_buf_put(&into, data + 1, size - 1u < FUZZ_BYTES ? size - 1u : FUZZ_BYTES);
    for (size_t at = 1; (data[0] & 1u) == 0u && at < size; at++) {
        core_buf_put_str(&into, core_str_from_cstr(pieces[data[at] % (sizeof pieces / sizeof pieces[0])]));
    }
    return core_buf_str(&into);
}

static bool inside(core_str_t text, fmtissue_place place) {
    return place.start <= text.len && place.length <= text.len - place.start;
}

static void check_pieces(core_str_t text) {
    uint32_t past = 0;
    for (uint32_t at = 0; at < first.piece_count; at++) {
        fmtissue_place place = first.pieces[at].place;
        require(inside(text, place) && place.start >= past);
        core_str_t piece = {text.ptr + place.start, place.length};
        require(core_str_trim(piece).len == piece.len);
        past = place.start + place.length;
    }
}

static bool in_done_when(fmtissue_place box) {
    for (uint32_t at = 0; at < first.piece_count; at++) {
        fmtissue_place place = first.pieces[at].place;
        bool holds = box.start >= place.start && box.start + box.length <= place.start + place.length;
        if (holds && first.pieces[at].section == FMTISSUE_DONE_WHEN) return true;
    }
    return false;
}

static bool same_number(const fmtissue_number *left, const fmtissue_number *right) {
    return left->number == right->number && left->tie == right->tie && left->ticked == right->ticked && left->project.length == right->project.length;
}

static void check_number(core_str_t text, const fmtissue_number *number) {
    core_buf_t into;
    require(inside(text, number->place) && inside(text, number->project) && number->number > 0);
    (void)core_buf_init(&into, other_room, sizeof other_room);
    core_buf_put_str(&into, core_str_from_cstr("## Depends on\n"));
    core_buf_put(&into, text.ptr + number->place.start, number->place.length);
    require(fmtissue_read(core_buf_str(&into), &second) && second.number_count == 1);
    require(second.numbers[0].number == number->number && second.numbers[0].project.length == number->project.length);
    require(second.numbers[0].place.length == number->place.length);
}

static void check_places(core_str_t text) {
    check_pieces(text);
    for (uint32_t at = 0; at < first.box_count; at++) {
        require(inside(text, first.boxes[at].place));
        require(first.pieces_cut > 0 || in_done_when(first.boxes[at].place));
    }
    for (uint32_t at = 0; at < first.number_count; at++) check_number(text, &first.numbers[at]);
    if (first.parents > 0) check_number(text, &first.parent);
}

static void same_finds(uint32_t moved, bool places) {
    require(first.box_count == second.box_count && first.boxes_cut == second.boxes_cut);
    require(first.number_count == second.number_count && first.numbers_cut == second.numbers_cut && first.parents == second.parents);
    for (uint32_t at = 0; at < first.box_count; at++) {
        const fmtissue_box *left = &first.boxes[at];
        const fmtissue_box *right = &second.boxes[at];
        require(left->place.length == right->place.length && left->ticked == right->ticked);
        require(!places || left->place.start + moved == right->place.start);
    }
    for (uint32_t at = 0; at < first.number_count; at++) require(same_number(&first.numbers[at], &second.numbers[at]));
    require(same_number(&first.parent, &second.parent));
}

static void check_other_ends(core_str_t text) {
    core_buf_t into;
    (void)core_buf_init(&into, other_room, sizeof other_room);
    for (size_t at = 0; at < text.len; at++) {
        if (text.ptr[at] == '\n') core_buf_put_char(&into, '\r');
        core_buf_put_char(&into, text.ptr[at]);
    }
    require(fmtissue_read(core_buf_str(&into), &second));
    require(first.piece_count == second.piece_count && first.pieces_cut == second.pieces_cut);
    for (uint32_t at = 0; at < first.piece_count; at++) require(first.pieces[at].section == second.pieces[at].section);
    same_finds(0, false);
}

static void check_moved(core_str_t text) {
    static const char front[] = "## Other\n";
    core_buf_t into;
    (void)core_buf_init(&into, other_room, sizeof other_room);
    core_buf_put_str(&into, core_str_from_cstr(front));
    core_buf_put_str(&into, text);
    require(fmtissue_read(core_buf_str(&into), &second));
    same_finds(sizeof front - 1u, true);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) return 0;
    core_str_t text = make_text(data, size);
    require(fmtissue_read(text, &first));
    check_places(text);
    check_other_ends(text);
    check_moved(text);
    return 0;
}
