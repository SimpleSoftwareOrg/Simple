#include "lib/fmt/appwire/src/appwire_internal.h"

static uint64_t number_in(appwire_slot slot, const appwire_line *line) {
    if (slot == SLOT_USER) return line->user;
    return slot == SLOT_COUNT ? line->count : line->number;
}

static core_str_t text_in(appwire_slot slot, const appwire_line *line) {
    if (slot == SLOT_WORD) return line->word;
    return slot == SLOT_PLACE ? line->place : line->text;
}

static void put_slot(core_buf_t *into, appwire_slot slot, const appwire_line *line) {
    if (slot == SLOT_STEP && line->number == 0) return;
    core_buf_put_char(into, ' ');
    if (slot >= SLOT_WORD) core_buf_put_str(into, text_in(slot, line));
    else if (slot == SLOT_LOOKS && line->unchecked) core_buf_put_str(into, core_str_from_cstr("unchecked"));
    else core_buf_put_u64(into, number_in(slot, line));
}

static bool same_line(const appwire_line *left, const appwire_line *right) {
    return left->kind == right->kind && left->unchecked == right->unchecked && left->number == right->number &&
           left->user == right->user && left->count == right->count && core_str_eq(left->word, right->word) &&
           core_str_eq(left->place, right->place) && core_str_eq(left->text, right->text);
}

static bool reads_back(const core_buf_t *into, size_t before, const appwire_line *line) {
    appwire_side side = line->kind < APPWIRE_OUT ? APPWIRE_TO_APP : APPWIRE_FROM_APP;
    core_str_t written = core_buf_str(into);
    appwire_line back;
    written.ptr += before;
    written.len -= before;
    return appwire_read(written, side, &back) == APPWIRE_FINE && same_line(line, &back);
}

bool appwire_write(core_buf_t *into, const appwire_line *line) {
    core_buf_t kept = *into;
    size_t before = core_buf_len(into);
    uint32_t kind = line->kind;
    if (kind == APPWIRE_NO_KIND || kind >= APPWIRE_KINDS) return false;
    core_buf_put_str(into, core_str_from_cstr(appwire_rows[kind].word));
    for (const appwire_slot *slot = appwire_rows[kind].slots; *slot != SLOT_NONE; slot++) put_slot(into, *slot, line);
    core_buf_put_char(into, '\n');
    if (!core_buf_overflow(into) && reads_back(into, before, line)) return true;
    core_buf_truncate(into, before);
    *into = kept;
    return false;
}
