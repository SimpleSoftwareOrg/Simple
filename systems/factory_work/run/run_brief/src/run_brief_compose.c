#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_brief/src/run_brief_send.h"

enum { UTF8_LEAD_BITS = 0xC0, UTF8_FOLLOWING = 0x80 };

typedef struct run_brief_store {
    uint64_t stream;
    const char *text;
    const run_brief_note *note;
    size_t len;
    uint32_t wall_limit_ms;
    uint32_t lost;
} run_brief_store;

static run_brief_room *room_open(ev_out *out) {
    uint32_t bytes = 0;
    run_brief_room *room = ev_scratch(out, &bytes);
    if (room == NULL || bytes < sizeof *room) return NULL;
    return room;
}

static uint8_t why_of(uint8_t result) {
    if (result == BRIEF_OUTSIDER) return RUN_BRIEF_WHY_OUTSIDER;
    if (result == BRIEF_PULL) return RUN_BRIEF_WHY_PULL;
    if (result == BRIEF_NO_DONE) return RUN_BRIEF_WHY_NO_DONE;
    return result == BRIEF_BAD_RULES ? RUN_BRIEF_WHY_RULES : RUN_BRIEF_WHY_ISSUE;
}

static uint32_t steps_of(const ev_view *view, uint64_t run_id) {
    const run_ledger_row *row = run_ledger_find(run_brief_read_ledger(view), run_id);
    return row == NULL ? 0u : row->step_limit;
}

static bool take_rules(const ev_view *view, const run_brief_compose *event, brief_input *input) {
    uint32_t bytes = 0;
    const unsigned char *found = ev_view_blob(view, event->rules, &bytes);
    brief_rules rules;
    if (found == NULL || !brief_rules_read((const char *)found, bytes, &rules)) return false;
    input->rules = rules.agents;
    input->rules_len = rules.agents_len;
    input->checks = rules.checks;
    input->checks_len = rules.checks_len;
    return true;
}

static uint8_t compose_text(const ev_view *view, const run_brief_compose *event, run_brief_room *room, run_brief_store *store) {
    brief_input input = {.card = &room->card, .base = event->base, .issue = event->issue,
                         .wall_limit_ms = store->wall_limit_ms, .step_limit = steps_of(view, event->run_id)};
    uint32_t bytes = 0;
    const unsigned char *found = ev_view_blob(view, event->card, &bytes);
    if (found == NULL || !brief_card_read(&room->reader, found, bytes, &room->card)) return BRIEF_BAD_ISSUE;
    if (!take_rules(view, event, &input)) return BRIEF_BAD_RULES;
    if (store->note != NULL) {
        input.note = store->note->text;
        input.note_len = store->note->bytes;
    }
    store->text = room->text;
    return brief_render(&input, room->text, sizeof room->text, &store->len);
}

static void send_title(ev_out *out, uint64_t run_id, const brief_card *card) {
    run_brief_titled titled = {.run_id = run_id};
    uint32_t kept = card->title_len > RUN_BRIEF_TITLE_KEPT ? RUN_BRIEF_TITLE_KEPT : card->title_len;
    unsigned char *rest;
    while (kept > 0u && kept < card->title_len && ((unsigned char)card->title[kept] & UTF8_LEAD_BITS) == UTF8_FOLLOWING) kept--;
    if (kept == 0u) return;
    titled.title_bytes = core_at_most_u16(kept, RUN_BRIEF_TITLE_KEPT);
    rest = run_brief_emit_titled(out, &titled, kept);
    if (rest == NULL) return;
    memcpy(rest, card->title, kept);
    ev_commit(out);
}

static void send_store(ev_out *out, const run_brief_store *store, uint64_t starts) {
    io_blob_part part = {.starts = starts, .stream = store->stream, .index = 0,
                         .bytes = core_at_most_u32(store->len, BRIEF_TEXT_MAX)};
    io_blob_close ending = {.starts = starts, .stream = store->stream, .parts = 1, .bytes = store->len};
    unsigned char *rest = run_brief_emit_part(out, &part, part.bytes);
    if (rest == NULL) return;
    memcpy(rest, store->text, store->len);
    ev_commit(out);
    run_brief_emit_close(out, &ending);
}

static bool note_lost(const run_brief_slot *slot, const run_brief_note *note) {
    return (slot->has & RUN_BRIEF_HAS_NOTE) != 0u && note == NULL;
}

static uint8_t why_not_composed(const ev_view *view, const run_brief_compose *event, run_brief_room *room, run_brief_store *store) {
    uint8_t result;
    if (room == NULL || store->lost != 0u) return RUN_BRIEF_WHY_STORE;
    result = compose_text(view, event, room, store);
    return result == BRIEF_OK ? 0u : why_of(result);
}

static const run_brief_slot *slot_at_work(const run_brief_table *briefs, uint64_t run_id) {
    uint32_t index = run_brief_index(briefs, run_id);
    if (index >= RUN_BRIEF_SLOTS || briefs->slots[index].state != RUN_BRIEF_SLOT_WORKING) return NULL;
    return &briefs->slots[index];
}

void run_brief_on_compose(const ev_view *view, const ev_head *head, const run_brief_compose *event, ev_out *out) {
    const run_brief_table *briefs = run_brief_read_briefs(view);
    const run_table *runs = run_brief_read_runs(view);
    const run_brief_slot *slot = slot_at_work(briefs, event->run_id);
    run_brief_room *room = room_open(out);
    run_brief_store store = {.stream = brief_step_id(event->run_id, BRIEF_STEP_STORE), .note = run_brief_note_of(briefs, event->run_id)};
    uint8_t why;
    (void)head;
    if (slot == NULL) return;
    store.wall_limit_ms = slot->wall_limit_ms;
    store.lost = runs == NULL || note_lost(slot, store.note) ? 1u : 0u;
    why = why_not_composed(view, event, room, &store);
    if (why != 0u) {
        run_brief_send_failed(out, slot, BRIEF_STEP_STORE, why);
        return;
    }
    send_title(out, event->run_id, &room->card);
    send_store(out, &store, runs->starts);
}

void run_brief_on_blob(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out) {
    const run_brief_table *briefs = run_brief_read_briefs(view);
    uint32_t index = run_brief_step_index(briefs, event->stream);
    (void)head;
    if (index >= RUN_BRIEF_SLOTS || event->source != IO_SOURCE_PARTS) return;
    if (event->outcome != IO_STORED_OK) {
        run_brief_send_failed(out, &briefs->slots[index], BRIEF_STEP_STORE, RUN_BRIEF_WHY_STORE);
        return;
    }
    run_brief_send_blob(out, &briefs->slots[index], run_brief_next(&briefs->slots[index]), event->hash);
}
