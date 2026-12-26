#include "lib/fmt/splice/splice.h"

#include <stdbool.h>

#include "lib/fmt/jutf8/jutf8.h"

enum { FOLLOWING_MASK = 0xC0, FOLLOWING = 0x80 };

static core_str_t part_of(core_str_t text, size_t from, size_t end) {
    return from < end ? (core_str_t){text.ptr + from, end - from} : (core_str_t){NULL, 0};
}

static bool is_readable(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        size_t length = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (length == 0) return false;
        place += length;
    }
    return true;
}

static bool is_inside(core_str_t text, size_t place) {
    return place < text.len && ((unsigned char)text.ptr[place] & FOLLOWING_MASK) == FOLLOWING;
}

static size_t same_front(core_str_t before, core_str_t after, size_t most) {
    size_t length = 0;
    while (length < most && before.ptr[length] == after.ptr[length]) length++;
    return length;
}

static size_t same_back(core_str_t before, core_str_t after, size_t most) {
    size_t length = 0;
    while (length < most && before.ptr[before.len - length - 1] == after.ptr[after.len - length - 1]) length++;
    return length;
}

splice_kind splice_of(core_str_t before, core_str_t after, splice_change *change) {
    size_t most = before.len < after.len ? before.len : after.len;
    bool readable;
    size_t front;
    size_t back;
    *change = (splice_change){0};
    if (core_str_eq(before, after)) return SPLICE_SAME;
    readable = is_readable(before) && is_readable(after);
    front = same_front(before, after, most);
    while (readable && is_inside(before, front)) front--;
    back = same_back(before, after, most - front);
    while (readable && is_inside(before, before.len - back)) back--;
    change->place = front;
    change->removed = before.len - front - back;
    change->bytes = part_of(after, front, after.len - back);
    if (before.len == 0) return SPLICE_FILLED;
    return after.len == 0 ? SPLICE_EMPTIED : SPLICE_CHANGED;
}

splice_answer splice_apply(core_str_t before, const splice_change *change, core_buf_t *into) {
    core_buf_t saved = *into;
    if (change->place > before.len || change->removed > before.len - change->place) return SPLICE_NO_FIT;
    core_buf_put_str(into, part_of(before, 0, change->place));
    core_buf_put_str(into, change->bytes);
    core_buf_put_str(into, part_of(before, change->place + change->removed, before.len));
    if (!core_buf_overflow(into)) return SPLICE_APPLIED;
    core_buf_truncate(into, core_buf_len(&saved));
    *into = saved;
    return SPLICE_NO_ROOM;
}
