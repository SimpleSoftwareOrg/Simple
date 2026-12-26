#include "lib/fmt/issuetext/tests/issuetext_kit.h"

#include <string.h>

#include "lib/base/core/buf.h"

enum { KIT_TEXT = 40000, KIT_TOLD = 4096 };

static const char *const sections[] = {"other", "goal", "what", "not_in_it", "done_when", "order", "depends_on", "epic"};
static const char *const ties[] = {"", "after", "needs", "child", "parent"};

static char text_room[KIT_TEXT];
static char told_room[KIT_TOLD];
static core_str_t kit_text;
static core_buf_t told;
static fmtissue kit_parts;

static void put(const char *text) {
    core_buf_put_str(&told, core_str_from_cstr(text));
}

static void put_place(fmtissue_place place) {
    for (uint32_t at = place.start; at < place.start + place.length; at++) {
        char sign = kit_text.ptr[at];
        if (sign == '\n') sign = '/';
        core_buf_put_char(&told, sign);
    }
}

static void put_part(const char *name, fmtissue_place place) {
    if (core_buf_len(&told) > 0) put(" ");
    put(name);
    put("[");
    put_place(place);
    put("]");
}

static void put_number(const fmtissue_number *number) {
    if (core_buf_len(&told) > 0) put(" ");
    put(ties[number->tie]);
    put(":");
    put_place(number->project);
    put("#");
    core_buf_put_u64(&told, number->number);
    if (number->ticked) put("+");
}

static const char *tell(bool pieces) {
    (void)core_buf_init(&told, told_room, sizeof told_room);
    for (uint32_t at = 0; pieces && at < kit_parts.piece_count; at++) put_part(sections[kit_parts.pieces[at].section], kit_parts.pieces[at].place);
    for (uint32_t at = 0; at < kit_parts.box_count; at++) put_part(kit_parts.boxes[at].ticked ? "+" : "-", kit_parts.boxes[at].place);
    for (uint32_t at = 0; at < kit_parts.number_count; at++) put_number(&kit_parts.numbers[at]);
    if (kit_parts.parents > 0) put_number(&kit_parts.parent);
    return core_buf_overflow(&told) ? "too long to tell" : core_buf_cstr(&told);
}

const char *fmtissue_kit_told(const char *text) {
    return fmtissue_kit_many(text, "", 0, "") ? tell(true) : "refused";
}

const char *fmtissue_kit_found(const char *text) {
    return fmtissue_kit_many(text, "", 0, "") ? tell(false) : "refused";
}

const char *fmtissue_kit_at(fmtissue_place place) {
    (void)core_buf_init(&told, told_room, sizeof told_room);
    put_place(place);
    return core_buf_cstr(&told);
}

bool fmtissue_kit_many(const char *front, const char *line, uint32_t count, const char *back) {
    size_t length = strlen(front) + strlen(line) * count + strlen(back);
    if (length > sizeof text_room) return false;
    char *next = text_room + sizeof text_room - length;
    kit_text = (core_str_t){next, length};
    memcpy(next, front, strlen(front));
    next += strlen(front);
    for (uint32_t number = 0; number < count; number++) {
        memcpy(next, line, strlen(line));
        next += strlen(line);
    }
    memcpy(next, back, strlen(back));
    return fmtissue_read(kit_text, &kit_parts);
}

const fmtissue *fmtissue_kit_parts(void) {
    return &kit_parts;
}
