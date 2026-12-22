#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_publish/src/run_publish_send.h"

typedef struct run_publish_texts {
    uint64_t seq;
    uint64_t starts;
    size_t message;
    size_t request;
} run_publish_texts;

static run_publish_room *room_open(ev_out *out) {
    uint32_t bytes = 0;
    run_publish_room *room = ev_scratch(out, &bytes);
    return room == NULL || bytes < sizeof *room ? NULL : room;
}

_Static_assert(RUN_OUTPUT_HASH_BYTES == RUN_RESULT_HASH_BYTES, "a ledger hash is one sha256");

static bool was_scanned(const run_ledger_book *book, const run_publish_wanted *event) {
    const run_ledger_row *row = run_ledger_find(book, event->run_id);
    if (row == NULL || row->phase != RUN_PHASE_READY || row->verdict != RUN_PATCH_GOOD) return false;
    if (memcmp(row->patch, event->patch, sizeof row->patch) != 0) return false;
    if (event->has_report == 0u) return true;
    return row->has_report != 0u && memcmp(row->report, event->report, sizeof row->report) == 0;
}

static uint8_t read_patch(const ev_view *view, const run_publish_wanted *event, patch_sum *sum) {
    uint32_t bytes = 0;
    const unsigned char *patch = ev_view_blob(view, event->patch, &bytes);
    if (patch == NULL) return RUN_WHY_STORE;
    if (bytes != event->patch_bytes) return RUN_WHY_CONTENT;
    return patch_check(patch, bytes, sum) == PATCH_GOOD ? 0u : RUN_WHY_CONTENT;
}

static uint8_t read_agent(const ev_view *view, const run_publish_wanted *event, run_publish_room *room, publish_card *card) {
    uint32_t bytes = 0;
    const unsigned char *found;
    if (event->has_report == 0u) return 0;
    found = ev_view_blob(view, event->report, &bytes);
    if (found == NULL) return RUN_WHY_STORE;
    if (report_read(&room->reader, found, bytes, &room->agent)) card->agent = &room->agent;
    return 0;
}

static const char *unfinished_of(const run_ledger_book *book, uint64_t run_id) {
    const run_ledger_row *row = run_ledger_find(book, run_id);
    return row == NULL ? NULL : publish_unfinished(row->outcome, row->cause);
}

static uint8_t compose(const ev_view *view, const run_publish_wanted *event, run_publish_room *room, run_publish_texts *texts) {
    publish_card card = {.run_id = event->run_id, .issue = event->issue, .hash = event->patch, .sum = &room->sum};
    uint8_t why = was_scanned(run_publish_read_ledger(view), event) ? 0u : RUN_WHY_CONTENT;
    if (why == 0u) why = read_patch(view, event, &room->sum);
    if (why == 0u) why = read_agent(view, event, room, &card);
    if (why != 0u) return why;
    card.unfinished = unfinished_of(run_publish_read_ledger(view), event->run_id);
    card.title = (const char *)ev_view_tail(view, &card.title_len);
    texts->message = publish_message(&card, room->message, sizeof room->message);
    texts->request = publish_request(&card, &room->texts);
    return texts->message == 0u || texts->request == 0u ? RUN_WHY_CONTENT : 0u;
}

static void send_texts(ev_out *out, const run_publish_room *room, const run_publish_texts *texts) {
    run_publish_store message = {.starts = texts->starts, .text = room->message, .len = texts->message,
                                 .stream = steps_id(texts->seq, STEPS_PUBLISH_FIRST + PUBLISH_STEP_MESSAGE)};
    run_publish_store request = {.starts = texts->starts, .text = room->texts.text, .len = texts->request,
                                 .stream = steps_id(texts->seq, STEPS_PUBLISH_FIRST + PUBLISH_STEP_REQUEST)};
    run_publish_send_store(out, &message);
    run_publish_send_store(out, &request);
}

void run_publish_on_wanted(const ev_view *view, const ev_head *head, const run_publish_wanted *event, ev_out *out) {
    const run_table *runs = run_publish_read_runs(view);
    run_publish_slot fresh = run_publish_fresh(event, head->seq);
    run_publish_room *room = room_open(out);
    run_publish_texts texts = {.seq = head->seq};
    uint8_t why = run_publish_refusal(run_publish_read_table(view), event);
    if (why != 0u) fresh.step = PUBLISH_STEP_REF;
    if (why == 0u) why = room == NULL || runs == NULL ? RUN_WHY_STORE : compose(view, event, room, &texts);
    if (why != 0u) {
        run_publish_send_failed(out, &fresh, why);
        return;
    }
    texts.starts = runs->starts;
    send_texts(out, room, &texts);
}

void run_publish_on_blob(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out) {
    const run_publish_table *table = run_publish_read_table(view);
    uint32_t index = run_publish_store_index(table, event->stream);
    run_publish_slot slot;
    (void)head;
    if (index >= RUN_PUBLISH_SLOTS || event->source != IO_SOURCE_PARTS) return;
    slot = table->slots[index];
    slot.step = (steps_field(event->stream) - STEPS_PUBLISH_FIRST) & UINT8_MAX;
    if (event->outcome != IO_STORED_OK) {
        run_publish_send_failed(out, &slot, RUN_WHY_STORE);
        return;
    }
    if ((slot.has | run_publish_flag(slot.step)) != RUN_PUBLISH_HAS_BOTH) return;
    run_publish_send_step(out, &slot, PUBLISH_STEP_REF);
}
