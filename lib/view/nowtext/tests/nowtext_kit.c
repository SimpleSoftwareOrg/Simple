#include "lib/view/nowtext/tests/nowtext_kit.h"

#include "lib/fmt/jutf8/jutf8.h"

static const uint64_t kit_now_ms = 1798139645000u;

static const char kit_first[] = "True at 2026-12-24 19:14 UTC, after event 4711.\n";

static char kit_room[KIT_ROOM];

nowtext_question nowtext_kit_question(void) {
    return (nowtext_question){.now_ms = kit_now_ms, .last_event = 4711};
}

nowtext_row nowtext_kit_row(uint64_t number, const char *title, const char *project, uint64_t minutes) {
    uint64_t since = kit_now_ms - minutes * 60000u;
    return (nowtext_row){
        .title = core_str_from_cstr(title), .project = core_str_from_cstr(project), .number = number, .since_ms = since, .sign_ms = kit_now_ms};
}

void nowtext_kit_fill(nowtext_row *rows, uint32_t count, const nowtext_row *like) {
    for (uint32_t index = 0; index < count; index++) {
        rows[index] = *like;
        rows[index].number = index + 1u;
        rows[index].since_ms = kit_now_ms - index * 60000u;
    }
}

core_str_t nowtext_kit_text(const nowtext_question *question, nowtext_answer *answer) {
    core_buf_t into;
    (void)core_buf_init(&into, kit_room, sizeof kit_room);
    return nowtext_write(question, &into, answer) ? core_buf_str(&into) : (core_str_t){NULL, 0};
}

const char *nowtext_kit_behind(const nowtext_question *question, nowtext_answer *answer) {
    core_str_t text = nowtext_kit_text(question, answer);
    if (text.len == 0) return "no text";
    if (!core_str_starts_with(text, core_str_from_cstr(kit_first))) return "another first line";
    return text.ptr + sizeof kit_first - 1u;
}

bool nowtext_kit_is_clean(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        unsigned char sign = (unsigned char)text.ptr[place];
        size_t size = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (size == 0 || sign == 0x7F) return false;
        if (size == 1 && sign < ' ' && sign != '\n') return false;
        place += size;
    }
    return true;
}
