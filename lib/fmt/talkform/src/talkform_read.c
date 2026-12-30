#include "lib/fmt/talkform/src/talkform_internal.h"

static const char line_mark[] = ": ";

typedef struct talkform_cursor {
    core_str_t text;
    size_t at;
    talkform_refusal *why;
} talkform_cursor;

typedef struct talkform_line {
    core_str_t name;
    core_str_t value;
    size_t length;
    bool ended;
    bool named;
} talkform_line;

static bool refuse(const talkform_cursor *cursor, talkform_reason reason, talkform_field expected, size_t place) {
    *cursor->why = (talkform_refusal){reason, expected, 1, 1};
    for (size_t before = 0; before < place; before++) {
        bool next = cursor->text.ptr[before] == '\n';
        cursor->why->line += next ? 1u : 0u;
        cursor->why->column = next ? 1u : cursor->why->column + 1u;
    }
    return false;
}

static talkform_line look(const talkform_cursor *cursor) {
    core_str_t rest = {cursor->text.ptr + cursor->at, cursor->text.len - cursor->at};
    core_str_t whole;
    talkform_line line;
    line.ended = core_str_split_once(rest, core_str_from_cstr("\n"), &whole, NULL);
    line.named = core_str_split_once(whole, core_str_from_cstr(line_mark), &line.name, &line.value);
    line.length = whole.len;
    return line;
}

static uint32_t slot_count(talkform_kind kind) {
    uint32_t count = 0;
    while (count < TALKFORM_SLOTS && talkform_slots[kind][count].most > 0) count++;
    return count;
}

static uint32_t slot_of(talkform_kind kind, core_str_t name) {
    for (uint32_t place = 0; place < slot_count(kind); place++) {
        if (talkform_same(name, talkform_words[talkform_slots[kind][place].field])) return place;
    }
    return TALKFORM_SLOTS;
}

static bool unexpected(const talkform_cursor *cursor, talkform_kind kind, uint32_t wanted) {
    talkform_line line = look(cursor);
    uint32_t found = slot_of(kind, line.name);
    talkform_field expected = wanted < TALKFORM_SLOTS ? talkform_slots[kind][wanted].field : TALKFORM_NO_FIELD;
    if (line.length == 0) return refuse(cursor, TALKFORM_MISSING, expected, cursor->at);
    if (!line.ended) return refuse(cursor, TALKFORM_CUT, expected, cursor->text.len);
    if (!line.named) return refuse(cursor, TALKFORM_BAD_LINE, expected, cursor->at);
    if (talkform_is_receiver(line.name)) return refuse(cursor, TALKFORM_RECEIVER, expected, cursor->at);
    if (found == TALKFORM_SLOTS) return refuse(cursor, TALKFORM_UNKNOWN_FIELD, expected, cursor->at);
    return refuse(cursor, found < wanted ? TALKFORM_TOO_MANY : TALKFORM_MISSING, expected, cursor->at);
}

static bool read_slot(talkform_cursor *cursor, talkform *form, talkform_kind kind, uint32_t wanted) {
    const talkform_slot *slot = &talkform_slots[kind][wanted];
    uint32_t count = 0;
    for (; count < slot->most; count++) {
        talkform_line line = look(cursor);
        if (!line.ended || !line.named || !talkform_same(line.name, talkform_words[slot->field])) break;
        talkform_reason reason = talkform_keep(form, slot->field, line.value);
        if (reason != TALKFORM_OK) return refuse(cursor, reason, slot->field, cursor->at + line.name.len + sizeof line_mark - 1u);
        cursor->at += line.length + 1u;
    }
    return count >= slot->least || unexpected(cursor, kind, wanted);
}

static bool read_slots(talkform_cursor *cursor, talkform *form, talkform_kind kind) {
    for (uint32_t place = 0; place < slot_count(kind); place++) {
        if (!read_slot(cursor, form, kind, place)) return false;
    }
    return true;
}

static bool read_text(const talkform_cursor *cursor, talkform *form) {
    size_t left = cursor->text.len - cursor->at;
    if (left > 0) {
        if (cursor->text.ptr[cursor->at] != '\n') return unexpected(cursor, form->kind, slot_count(form->kind));
        if (left == 1) return refuse(cursor, TALKFORM_NO_TEXT, TALKFORM_NO_FIELD, cursor->text.len);
        form->text = (core_str_t){cursor->text.ptr + cursor->at + 1, left - 1u};
    }
    if (form->kind != TALKFORM_ANSWER || form->choice_count > 0 || form->text.len > 0) return true;
    return refuse(cursor, TALKFORM_NO_ANSWER, TALKFORM_CHOICE, cursor->text.len);
}

static bool bytes_valid(const talkform_cursor *cursor) {
    size_t length = cursor->text.len;
    if (length == 0) return refuse(cursor, TALKFORM_BAD_SIZE, TALKFORM_NO_FIELD, 0);
    if (length > TALKFORM_BYTES) return refuse(cursor, TALKFORM_BAD_SIZE, TALKFORM_NO_FIELD, TALKFORM_BYTES);
    size_t place = talkform_bad_byte(cursor->text);
    return place == length || refuse(cursor, TALKFORM_BAD_BYTE, TALKFORM_NO_FIELD, place);
}

bool talkform_read(core_str_t text, talkform *form, talkform_refusal *why) {
    talkform_cursor cursor = {{text.ptr, text.ptr == NULL ? 0 : text.len}, 0, why};
    *form = (talkform){.kind = TALKFORM_NO_KIND};
    *why = (talkform_refusal){.reason = TALKFORM_OK};
    if (bytes_valid(&cursor) && read_slots(&cursor, form, TALKFORM_NO_KIND) && read_slots(&cursor, form, form->kind) &&
        read_text(&cursor, form)) {
        return true;
    }
    *form = (talkform){.kind = TALKFORM_NO_KIND};
    return false;
}
