#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/screenframe/src/screenframe_internal.h"

enum {
    JUDGE_LEAD = 0x7F,
    JUDGE_DELETE = 0x7F,
    JUDGE_LOOK = 0xFE0F,
    JUDGE_JOINER = 0x200D,
    JUDGE_TAG_FIRST = 0xE0020,
    JUDGE_TAG_LAST = 0xE007F,
    JUDGE_TAG_BYTES = 4,
    JUDGE_FLAG_TAGS = 6
};

typedef struct judge_view {
    core_str_t text;
    const screenframe_signs *signs;
    const screenframe_face *face;
} judge_view;

static const screenframe_range judge_scripts[] = {
    {0x20, 0x7E},     {0xA0, 0x2FF},    {0x370, 0x482},   {0x48A, 0x52F},
    {0x1E00, 0x1FFF}, {0x2000, 0x20CF}, {0x2100, 0x2BFF},
};

static const char *const judge_look_after[] = {"\u00a9", "\u00ae", "\u203c", "\u2049", "\u2122", "\u2139", "\u3030", "\u303d", "\u3297", "\u3299"};

static const char judge_key_signs[] = "0123456789#*";
static const char judge_key_box[] = "\ufe0f\u20e3";

static const char *const judge_flags[] = {
    "\U0001f3f4\U000e0067\U000e0062\U000e0065\U000e006e\U000e0067\U000e007f",
    "\U0001f3f4\U000e0067\U000e0062\U000e0073\U000e0063\U000e0074\U000e007f",
    "\U0001f3f4\U000e0067\U000e0062\U000e0077\U000e006c\U000e0073\U000e007f",
};

static core_str_t judge_from(core_str_t text, size_t place) {
    return (core_str_t){.ptr = text.ptr + place, .len = text.len - place};
}

screenframe_sign screenframe_sign_at(core_str_t text, size_t place) {
    const unsigned char *bytes = (const unsigned char *)text.ptr + place;
    size_t count = json_utf8_seq_len(bytes, text.len - place);
    if (count < UTF8_MULTIBYTE_MIN_LENGTH) return (screenframe_sign){.point = count == 0 ? 0 : bytes[0], .bytes = count};
    uint32_t point = bytes[0] & ((uint32_t)JUDGE_LEAD >> count);
    for (size_t index = 1; index < count; index++) point = (point << UTF8_CONTINUATION_BITS) | (bytes[index] & UTF8_CONTINUATION_MASK);
    return (screenframe_sign){.point = point, .bytes = count};
}

bool screenframe_line_ends(core_str_t text, size_t place) {
    return place < text.len && text.ptr[place] == '\n';
}

bool screenframe_space(uint32_t point) {
    return point == SCREENFRAME_SPACE || point == SCREENFRAME_NO_BREAK_SPACE;
}

static bool judge_ends_with(core_str_t text, core_str_t end) {
    return text.len >= end.len && core_str_eq(judge_from(text, text.len - end.len), end);
}

static bool judge_look(core_str_t text, size_t place) {
    core_str_t before = {.ptr = text.ptr, .len = place};
    for (size_t index = 0; index < sizeof judge_look_after / sizeof *judge_look_after; index++) {
        if (judge_ends_with(before, core_str_from_cstr(judge_look_after[index]))) return true;
    }
    if (place == 0 || memchr(judge_key_signs, text.ptr[place - 1], sizeof judge_key_signs - 1) == NULL) return false;
    return core_str_starts_with(judge_from(text, place), core_str_from_cstr(judge_key_box));
}

static bool judge_flag_from(core_str_t text) {
    for (size_t index = 0; index < sizeof judge_flags / sizeof *judge_flags; index++) {
        if (core_str_starts_with(text, core_str_from_cstr(judge_flags[index]))) return true;
    }
    return false;
}

static bool judge_flag(core_str_t text, size_t place) {
    for (size_t back = JUDGE_TAG_BYTES; back <= place && back <= JUDGE_FLAG_TAGS * JUDGE_TAG_BYTES; back += JUDGE_TAG_BYTES) {
        if (judge_flag_from(judge_from(text, place - back))) return true;
    }
    return false;
}

bool screenframe_of_emoji(core_str_t text, size_t place, uint32_t point) {
    if (point >= JUDGE_TAG_FIRST && point <= JUDGE_TAG_LAST) return judge_flag(text, place);
    if (point != JUDGE_LOOK && point != JUDGE_JOINER) return false;
    if (json_utf8_in_emoji((const unsigned char *)text.ptr, text.len, place)) return true;
    return point == JUDGE_LOOK && judge_look(text, place);
}

static bool judge_script(uint32_t point) {
    for (size_t index = 0; index < sizeof judge_scripts / sizeof *judge_scripts; index++) {
        if (point >= judge_scripts[index].first && point <= judge_scripts[index].last) return true;
    }
    return false;
}

static screenframe_showing judge_listed(const judge_view *view, size_t place, uint32_t point) {
    if (view->face == NULL) return SCREENFRAME_CANNOT;
    if (screenframe_line_ends(view->text, place) || screenframe_space(point)) return SCREENFRAME_SHOWN;
    if (point < SCREENFRAME_SPACE || point == JUDGE_DELETE) return SCREENFRAME_CANNOT;
    if (screenframe_blank(view->signs, point)) return SCREENFRAME_HIDDEN;
    if (screenframe_like_space(view->signs, point)) return SCREENFRAME_SHOWN;
    return judge_script(point) && screenframe_width(view->signs, view->face, point) > 0 ? SCREENFRAME_SHOWN : SCREENFRAME_CANNOT;
}

static screenframe_showing judge_sign(const judge_view *view, size_t place, screenframe_sign sign) {
    if (sign.bytes == 0 || screenframe_of_emoji(view->text, place, sign.point)) return SCREENFRAME_CANNOT;
    if (json_utf8_hidden((const unsigned char *)view->text.ptr + place, sign.bytes)) return SCREENFRAME_HIDDEN;
    return judge_listed(view, place, sign.point);
}

screenframe_showing screenframe_judge(const screenframe_letters *letters, core_str_t text) {
    judge_view view = {.text = text, .signs = letters->signs, .face = screenframe_face_of(letters)};
    screenframe_showing all = view.face == NULL ? SCREENFRAME_CANNOT : SCREENFRAME_SHOWN;
    size_t place = 0;
    while (place < text.len) {
        screenframe_sign sign = screenframe_sign_at(text, place);
        screenframe_showing one = judge_sign(&view, place, sign);
        if (one == SCREENFRAME_HIDDEN) return SCREENFRAME_HIDDEN;
        if (one == SCREENFRAME_CANNOT) all = SCREENFRAME_CANNOT;
        place += sign.bytes == 0 ? 1 : sign.bytes;
    }
    return all;
}

bool screenframe_empty(const screenframe_letters *letters, core_str_t text) {
    for (size_t place = 0; place < text.len;) {
        screenframe_sign sign = screenframe_sign_at(text, place);
        bool space = sign.point <= SCREENFRAME_SPACE || screenframe_space(sign.point);
        if (sign.bytes == 0) return false;
        if (!space && (letters->signs == NULL || !screenframe_like_space(letters->signs, sign.point))) return false;
        place += sign.bytes;
    }
    return true;
}
