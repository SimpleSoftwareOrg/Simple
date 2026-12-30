#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_publish/src/run_publish_send.h"

static void fail_step(const ev_view *view, uint64_t step_id, uint8_t why, ev_out *out) {
    const run_publish_table *table = run_publish_read_table(view);
    uint32_t index = run_publish_step_index(table, step_id);
    if (index < RUN_PUBLISH_SLOTS) run_publish_send_failed(out, &table->slots[index], why);
}

void run_publish_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    const run_publish_table *table = run_publish_read_table(view);
    uint32_t index = run_publish_step_index(table, event->run_id);
    uint8_t why;
    uint8_t next;
    (void)head;
    if (index >= RUN_PUBLISH_SLOTS) return;
    why = run_publish_verdict(&table->slots[index], event);
    if (why != 0u) {
        run_publish_send_failed(out, &table->slots[index], why);
        return;
    }
    next = run_publish_next(&table->slots[index]);
    if (next == RUN_PUBLISH_ENDED) run_publish_send_done(out, &table->slots[index]);
    else run_publish_send_step(out, &table->slots[index], next);
}

static bool read_ref(const run_publish_slot *slot, const unsigned char *bytes, uint32_t len, char *head) {
    publish_card card = {.run_id = slot->run_id, .issue = slot->issue, .hash = slot->patch};
    char name[PUBLISH_NAME_MAX];
    if (publish_name(&card, name, sizeof name) == 0u) return false;
    return publish_read_ref(bytes, len, name, head);
}

enum { FETCHED_LINES = 2 };

static bool on_the_base(const run_publish_slot *slot, const unsigned char *bytes, uint32_t len) {
    char tip[RUN_RESULT_HEX];
    char parent[RUN_RESULT_HEX];
    uint32_t line = RUN_RESULT_HEX + 1u;
    if (len != FETCHED_LINES * line || !publish_read_head(bytes, line, tip) || !publish_read_head(bytes + line, line, parent)) return false;
    return memcmp(tip, slot->head, sizeof tip) == 0 && memcmp(parent, slot->base, sizeof parent) == 0;
}

static bool read_step(const run_publish_slot *slot, const unsigned char *bytes, uint32_t len, run_publish_found *found) {
    if (slot->step == PUBLISH_STEP_REF) return read_ref(slot, bytes, len, found->head);
    if (slot->step == PUBLISH_STEP_HEAD) return publish_read_head(bytes, len, found->head);
    if (slot->step == PUBLISH_STEP_FETCHED) return on_the_base(slot, bytes, len);
    if (slot->step != PUBLISH_STEP_FIND && slot->step != PUBLISH_STEP_MAKE) return false;
    return publish_read_number(bytes, len, &found->pull);
}

void run_publish_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    const run_publish_table *table = run_publish_read_table(view);
    uint32_t index = run_publish_step_index(table, event->run_id);
    run_publish_found found = {0};
    const unsigned char *bytes;
    uint32_t len = 0;
    (void)head;
    if (index >= RUN_PUBLISH_SLOTS || event->stream != PROC_STREAM_STDOUT || event->index != 0u) return;
    found.run_id = table->slots[index].run_id;
    found.step = table->slots[index].step;
    if (run_publish_compares(found.step)) {
        if (memcmp(event->hash, table->slots[index].patch, sizeof event->hash) == 0) run_publish_emit_found(out, &found);
        return;
    }
    bytes = ev_view_blob(view, event->hash, &len);
    if (bytes == NULL || !read_step(&table->slots[index], bytes, len, &found)) return;
    run_publish_emit_found(out, &found);
}

void run_publish_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_WHY_ENDED, out);
}

void run_publish_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_WHY_ENDED, out);
}

void run_publish_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_WHY_ENDED, out);
}

void run_publish_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_WHY_REFUSED, out);
}

void run_publish_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_WHY_REFUSED, out);
}

void run_publish_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_WHY_ENDED, out);
}

void run_publish_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const run_publish_table *table = run_publish_read_table(view);
    (void)head;
    (void)event;
    if (table == NULL) return;
    for (uint32_t index = 0; index < RUN_PUBLISH_SLOTS; index++) {
        const run_publish_slot *slot = &table->slots[index];
        if (slot->state != RUN_PUBLISH_SLOT_WORKING || !run_publish_stores(slot->step)) continue;
        run_publish_send_failed(out, slot, RUN_WHY_ENDED);
    }
}
