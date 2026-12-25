#include "lib/fmt/splice/tests/splice_kit.h"

#include "lib/fmt/jutf8/jutf8.h"

static char g_room[SPLICE_KIT_ROOM];

core_str_t splice_kit_text(const char *text) {
    return core_str_from_cstr(text);
}

core_str_t splice_kit_part(core_str_t text, size_t from, size_t end) {
    return from < end ? (core_str_t){text.ptr + from, end - from} : (core_str_t){NULL, 0};
}

bool splice_kit_readable(core_str_t text) {
    size_t length;
    for (size_t place = 0; place < text.len; place += length) {
        length = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (length == 0) return false;
    }
    return true;
}

bool splice_kit_inside(core_str_t text, size_t place) {
    unsigned char byte = place < text.len ? (unsigned char)text.ptr[place] : 0;
    return byte >= UTF8_CONTINUATION && byte <= UTF8_CONTINUATION_LAST;
}

splice_kind splice_kit_kind(core_str_t before, core_str_t after) {
    if (core_str_eq(before, after)) return SPLICE_SAME;
    if (before.len == 0) return SPLICE_FILLED;
    return after.len == 0 ? SPLICE_EMPTIED : SPLICE_CHANGED;
}

splice_answer splice_kit_apply(core_str_t before, const splice_change *change, core_str_t *after) {
    core_buf_t into;
    splice_answer answer;
    (void)core_buf_init(&into, g_room, sizeof g_room);
    answer = splice_apply(before, change, &into);
    *after = core_buf_str(&into);
    return answer;
}

static bool ends_agree(core_str_t before, core_str_t after, size_t front, size_t back) {
    core_str_t old_front = splice_kit_part(before, 0, front);
    core_str_t old_back = splice_kit_part(before, before.len - back, before.len);
    return core_str_eq(old_front, splice_kit_part(after, 0, front)) &&
           core_str_eq(old_back, splice_kit_part(after, after.len - back, after.len));
}

static bool cuts_a_letter(core_str_t text, size_t front, size_t back) {
    return splice_kit_inside(text, front) || splice_kit_inside(text, text.len - back);
}

static size_t smallest_behind(core_str_t before, core_str_t after, size_t front, bool readable) {
    size_t shorter = before.len < after.len ? before.len : after.len;
    size_t smallest = before.len + after.len;
    for (size_t back = 0; back <= shorter - front; back++) {
        size_t size = before.len + after.len - 2 * (front + back);
        if (!ends_agree(before, after, front, back)) continue;
        if (readable && (cuts_a_letter(before, front, back) || cuts_a_letter(after, front, back))) continue;
        if (size < smallest) smallest = size;
    }
    return smallest;
}

bool splice_kit_is_smallest(core_str_t before, core_str_t after, const splice_change *change) {
    bool readable = splice_kit_readable(before) && splice_kit_readable(after);
    size_t shorter = before.len < after.len ? before.len : after.len;
    size_t smallest = before.len + after.len;
    for (size_t front = 0; front <= shorter; front++) {
        size_t size = smallest_behind(before, after, front, readable);
        if (size < smallest) smallest = size;
    }
    return change->removed + change->bytes.len == smallest;
}
