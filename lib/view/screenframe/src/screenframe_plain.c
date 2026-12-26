#include "lib/fmt/jutf8/jutf8.h"
#include "lib/view/screenframe/src/screenframe_internal.h"

enum { PLAIN_BOX = 0x25A1, PLAIN_DELETE = 0x7F };

typedef enum { PLAIN_KEEP = 0, PLAIN_DROP, PLAIN_UNKNOWN } plain_choice;

typedef struct plain_view {
    core_str_t text;
    const screenframe_signs *signs;
    const screenframe_face *face;
    bool run;
    uint8_t reserved[7];
} plain_view;

static bool plain_control(screenframe_sign sign) {
    return sign.bytes == 0 || sign.point < SCREENFRAME_SPACE || sign.point == PLAIN_DELETE;
}

static plain_choice plain_drawn(const plain_view *view, screenframe_sign sign) {
    if (screenframe_space(sign.point) || screenframe_like_space(view->signs, sign.point)) return PLAIN_KEEP;
    if (screenframe_blank(view->signs, sign.point)) return PLAIN_DROP;
    return screenframe_width(view->signs, view->face, sign.point) > 0 ? PLAIN_KEEP : PLAIN_UNKNOWN;
}

static plain_choice plain_sign(const plain_view *view, size_t place, screenframe_sign sign) {
    if (sign.bytes > 0 && screenframe_line_ends(view->text, place)) return PLAIN_KEEP;
    if (plain_control(sign)) return PLAIN_UNKNOWN;
    if (json_utf8_hidden((const unsigned char *)view->text.ptr + place, sign.bytes)) {
        return !view->run && screenframe_of_emoji(view->text, place, sign.point) ? PLAIN_KEEP : PLAIN_DROP;
    }
    return plain_drawn(view, sign);
}

static const char *plain_box(const plain_view *view) {
    return screenframe_width(view->signs, view->face, PLAIN_BOX) > 0 ? "\u25a1" : "?";
}

bool screenframe_plain(const screenframe_letters *letters, core_str_t text, core_buf_t *out) {
    plain_view view = {.text = text, .signs = letters->signs, .face = screenframe_face_of(letters)};
    bool lost = false;
    size_t place = 0;
    if (view.face == NULL) core_buf_put_str(out, text);
    while (view.face != NULL && place < text.len) {
        screenframe_sign sign = screenframe_sign_at(text, place);
        plain_choice choice = plain_sign(&view, place, sign);
        size_t bytes = sign.bytes == 0 ? 1 : sign.bytes;
        if (choice == PLAIN_KEEP) core_buf_put_str(out, (core_str_t){.ptr = text.ptr + place, .len = bytes});
        if (choice == PLAIN_UNKNOWN && !view.run) core_buf_put_str(out, core_str_from_cstr(plain_box(&view)));
        lost = lost || choice == PLAIN_UNKNOWN;
        if (choice != PLAIN_DROP) view.run = choice == PLAIN_UNKNOWN;
        place += bytes;
    }
    return lost;
}
