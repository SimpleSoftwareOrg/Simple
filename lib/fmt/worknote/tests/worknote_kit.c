#include "lib/fmt/worknote/tests/worknote_kit.h"

#include <string.h>

#include "lib/base/core/parse.h"

typedef struct kit_slot {
    char *bytes;
    uint32_t *length;
    uint32_t most;
} kit_slot;

static const char full_note[] =
    "{\"what\": \"The queue keeps its order after a restart.\", "
    "\"why\": \"Two workers took the same item.\\nThe last number was kept in memory only.\", "
    "\"rejected\": [\"A lock file: it stays behind after a crash.\", \"Sorting by time: two items can have the same time.\"], "
    "\"claims\": [{\"says\": \"An item can be taken twice.\", \"quote\": \"the last number is read once at the start\", "
    "\"source\": \"lib/queue/README.md@0123456789abcdef\", \"place\": 120}]}";

typedef struct kit_heading {
    const char *text;
    worknote_field field;
} kit_heading;

static const kit_heading headings[] = {{"What", WORKNOTE_WHAT},   {"Why", WORKNOTE_WHY},       {"Rejected", WORKNOTE_REJECTED}, {"Claim", WORKNOTE_SAYS},
                                       {"Quote", WORKNOTE_QUOTE}, {"Source", WORKNOTE_SOURCE}, {"Place", WORKNOTE_PLACE}};

core_str_t worknote_kit_note(void) {
    return core_str_from_cstr(full_note);
}

core_str_t worknote_kit_changed(kit_text *into, const char *old, const char *put) {
    core_str_t head;
    core_str_t tail;
    (void)core_buf_init(&into->buf, into->room, sizeof into->room);
    if (core_str_split_once(worknote_kit_note(), core_str_from_cstr(old), &head, &tail)) {
        core_buf_put_str(&into->buf, head);
        core_buf_put_str(&into->buf, core_str_from_cstr(put));
        core_buf_put_str(&into->buf, tail);
    }
    return core_buf_str(&into->buf);
}

core_str_t worknote_kit_framed(kit_text *into, const kit_frame *frame, uint32_t times) {
    (void)core_buf_init(&into->buf, into->room, sizeof into->room);
    core_buf_put_str(&into->buf, core_str_from_cstr(frame->head));
    for (uint32_t count = 0; count < times; count++) core_buf_put_str(&into->buf, core_str_from_cstr(frame->piece));
    core_buf_put_str(&into->buf, core_str_from_cstr(frame->tail));
    return core_buf_str(&into->buf);
}

static worknote_field open_heading(core_str_t line, worknote *note) {
    for (size_t index = 0; index < sizeof headings / sizeof headings[0]; index++) {
        worknote_field field = headings[index].field;
        if (!core_str_eq(line, core_str_from_cstr(headings[index].text))) continue;
        if (field == WORKNOTE_REJECTED) note->rejected_count++;
        if (field == WORKNOTE_SAYS) note->claim_count++;
        return field;
    }
    return WORKNOTE_WHOLE;
}

static kit_slot short_slot(worknote_short *text) {
    return (kit_slot){text->bytes, &text->length, sizeof text->bytes};
}

static kit_slot slot_of(worknote *note, worknote_field field) {
    worknote_claim *claim = &note->claims[note->claim_count == 0 ? 0 : note->claim_count - 1u];
    if (field == WORKNOTE_WHAT) return (kit_slot){note->what.bytes, &note->what.length, sizeof note->what.bytes};
    if (field == WORKNOTE_WHY) return (kit_slot){note->why.bytes, &note->why.length, sizeof note->why.bytes};
    if (field == WORKNOTE_REJECTED) return short_slot(&note->rejected[note->rejected_count - 1u]);
    if (field == WORKNOTE_SAYS) return short_slot(&claim->says);
    return short_slot(field == WORKNOTE_QUOTE ? &claim->quote : &claim->source);
}

static bool append(kit_slot into, core_str_t piece) {
    if (piece.len > into.most - *into.length) return false;
    memcpy(into.bytes + *into.length, piece.ptr, piece.len);
    *into.length += piece.len & UINT32_MAX;
    return true;
}

static bool take_line(worknote *note, worknote_field field, bool first, core_str_t line) {
    uint64_t place = 0;
    if (field == WORKNOTE_PLACE) {
        if (note->claim_count == 0 || !core_parse_u64(line, &place)) return false;
        note->claims[note->claim_count - 1u].place = place & UINT32_MAX;
        return true;
    }
    if (field == WORKNOTE_WHOLE) return false;
    return (first || append(slot_of(note, field), core_str_from_cstr("\n"))) && append(slot_of(note, field), line);
}

bool worknote_kit_parse(core_str_t written, worknote *note) {
    core_str_t rest = written;
    core_str_t line;
    worknote_field field = WORKNOTE_WHOLE;
    bool first = true;
    memset(note, 0, sizeof *note);
    while (rest.len > 0) {
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest) || line.len == 0) return false;
        if (line.ptr[0] != ' ') {
            field = open_heading(line, note);
            first = true;
            if (note->rejected_count > WORKNOTE_REJECTED_MOST || note->claim_count > WORKNOTE_CLAIMS_MOST) return false;
            continue;
        }
        if (!take_line(note, field, first, (core_str_t){line.ptr + 1, line.len - 1u})) return false;
        first = false;
    }
    return true;
}
