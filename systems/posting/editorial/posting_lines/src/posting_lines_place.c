#include <string.h>

#include "systems/posting/editorial/posting_lines/posting_lines.h"

enum { PLACE_SHOWN_FROM = 8, PLACE_HEAD = 2 };

_Static_assert(PLACE_SHOWN_FROM >= 2 * POSTING_LINES_ENDING, "at least half of a number stays hidden");

static const char PLACE_DIGITS[] = "01234567";

_Static_assert(sizeof PLACE_DIGITS == POSTING_ROUTE_PLACE_KINDS + 2, "every kind of place has its digit");

static const char *const PLACE_NAMES[POSTING_ROUTE_PLACE_KINDS + 1] = {"place", "chat", "page", "account", "location", "member", "channel", "user"};

posting_lines_place posting_lines_place_of(const posting_route_ids *ids, uint8_t kind, uint8_t is_test) {
    const core_str_t number = posting_route_id_of(ids, kind);
    posting_lines_place place = {.is_test = is_test};
    if (kind > POSTING_ROUTE_PLACE_KINDS || number.len == 0) return place;
    place.kind = kind;
    if (number.len < PLACE_SHOWN_FROM) return place;
    place.ending_bytes = POSTING_LINES_ENDING;
    memcpy(place.ending, number.ptr + number.len - POSTING_LINES_ENDING, POSTING_LINES_ENDING);
    return place;
}

void posting_lines_put_place(posting_view_buf *buf, const posting_lines_place *place) {
    posting_view_buf_cstr(buf, PLACE_NAMES[place->kind <= POSTING_ROUTE_PLACE_KINDS ? place->kind : 0]);
    if (place->ending_bytes == 0) {
        posting_view_buf_cstr(buf, " with a short number");
        return;
    }
    posting_view_buf_cstr(buf, " ending in ");
    posting_view_buf_plain(buf, place->ending, POSTING_LINES_ENDING);
}

static void put_with_bot(posting_view_buf *buf, const posting_lines_place *place) {
    posting_lines_put_place(buf, place);
    if (place->is_test != 0) posting_view_buf_cstr(buf, " with the TEST bot");
}

void posting_lines_put_moved(posting_view_buf *buf, const posting_lines_moved *moved, core_str_t channel_name) {
    if (moved->now.kind == 0) return;
    if (moved->shown.kind != 0) {
        posting_view_buf_cstr(buf, " It was shown for ");
        put_with_bot(buf, &moved->shown);
        posting_view_buf_cstr(buf, ".");
    }
    posting_view_buf_cstr(buf, memcmp(&moved->shown, &moved->now, sizeof moved->now) == 0 ? " Now it goes to another " : " Now it goes to ");
    put_with_bot(buf, &moved->now);
    if (channel_name.len > 0) {
        posting_view_buf_cstr(buf, ", channel \"");
        posting_view_buf_plain(buf, channel_name.ptr, channel_name.len);
        posting_view_buf_cstr(buf, "\"");
    }
    posting_view_buf_cstr(buf, moved->has_new_words ? ". Something else on the sheet changed too." : ".");
}

static size_t pack_place(const posting_lines_place *place, char *dst) {
    if (place->kind == 0 || place->kind > POSTING_ROUTE_PLACE_KINDS) return 0;
    dst[0] = PLACE_DIGITS[place->kind];
    dst[1] = place->is_test != 0 ? 'T' : 'L';
    if (place->ending_bytes == 0) return PLACE_HEAD;
    memcpy(dst + PLACE_HEAD, place->ending, POSTING_LINES_ENDING);
    return PLACE_HEAD + POSTING_LINES_ENDING;
}

size_t posting_lines_pack_moved(const posting_lines_moved *moved, char dst[POSTING_LINES_MOVED_BYTES]) {
    size_t used = pack_place(&moved->now, dst);
    size_t shown;
    if (used == 0) return 0;
    dst[used] = ' ';
    shown = pack_place(&moved->shown, dst + used + 1u);
    if (shown != 0) used += 1u + shown;
    if (!moved->has_new_words) return used;
    dst[used] = '+';
    return used + 1u;
}

static uint8_t kind_of_head(const char *text) {
    if (text[1] != 'T' && text[1] != 'L') return 0;
    for (uint8_t kind = 1; kind <= POSTING_ROUTE_PLACE_KINDS; kind++) {
        if (memcmp(&PLACE_DIGITS[kind], text, 1u) == 0) return kind;
    }
    return 0;
}

static size_t read_place(const char *text, size_t len, posting_lines_place *place) {
    size_t end = 0;
    while (end < len && text[end] != ' ') end++;
    if (end != PLACE_HEAD && end != PLACE_HEAD + POSTING_LINES_ENDING) return 0;
    place->kind = kind_of_head(text);
    if (place->kind == 0) return 0;
    place->is_test = text[1] == 'T' ? 1u : 0u;
    if (end == PLACE_HEAD) return end;
    place->ending_bytes = POSTING_LINES_ENDING;
    memcpy(place->ending, text + PLACE_HEAD, POSTING_LINES_ENDING);
    return end;
}

bool posting_lines_read_moved(core_str_t text, posting_lines_moved *moved) {
    size_t used;
    memset(moved, 0, sizeof *moved);
    if (text.ptr == NULL) return false;
    if (text.len > 0 && text.ptr[text.len - 1u] == '+') {
        moved->has_new_words = true;
        text.len -= 1u;
    }
    used = read_place(text.ptr, text.len, &moved->now);
    if (used == 0) return false;
    if (used == text.len) return true;
    return used + 1u + read_place(text.ptr + used + 1u, text.len - used - 1u, &moved->shown) == text.len && moved->shown.kind != 0;
}
