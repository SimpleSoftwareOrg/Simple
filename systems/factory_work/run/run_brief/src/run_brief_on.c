#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/clone/clone.h"
#include "systems/factory_work/run/run_brief/src/run_brief_send.h"

static void fail_step(const ev_view *view, uint64_t step_id, uint8_t why, ev_out *out) {
    const run_brief_table *briefs = run_brief_read_briefs(view);
    uint32_t index = run_brief_step_index(briefs, step_id);
    if (index >= RUN_BRIEF_SLOTS) return;
    run_brief_send_failed(out, &briefs->slots[index], briefs->slots[index].step, why);
}

static bool killable(const run_slot *slot) {
    if (slot == NULL || slot->killing != 0u) return false;
    return slot->state == RUN_STATE_REQUESTED || slot->state == RUN_STATE_STARTED;
}

static void send_kill(ev_out *out, const run_table *runs, uint64_t step_id) {
    proc_kill_wanted kill = {.run_id = step_id, .grace_ms = RUN_BRIEF_GRACE_MS, .reason = PROC_KILL_CANCEL};
    if (!killable(run_keep_find(runs, step_id))) return;
    kill.starts = runs->starts;
    (void)run_brief_emit_kill(out, &kill);
}

static void send_compose(ev_out *out, const run_brief_slot *slot) {
    run_brief_compose compose = {.run_id = slot->run_id, .issue = slot->issue};
    memcpy(compose.card, slot->card, RUN_BRIEF_HASH_BYTES);
    memcpy(compose.rules, slot->rules, RUN_BRIEF_HASH_BYTES);
    memcpy(compose.base, slot->base, RUN_BRIEF_HEX);
    (void)run_brief_emit_compose(out, &compose);
}

static void send_next(ev_out *out, const run_brief_slot *slot) {
    uint8_t next = run_brief_next(slot);
    if (next == BRIEF_STEP_RULES && !clone_hex_ok(slot->base, RUN_BRIEF_HEX)) {
        run_brief_send_failed(out, slot, BRIEF_STEP_HEAD, RUN_BRIEF_WHY_OUTPUT);
        return;
    }
    run_brief_send_step(out, slot, next);
}

static void step_done(ev_out *out, const run_brief_slot *slot) {
    if (slot->step == BRIEF_STEP_RULES) {
        send_compose(out, slot);
        return;
    }
    if (slot->step == BRIEF_STEP_PUT) {
        run_brief_send_ready(out, slot);
        return;
    }
    if (slot->step == BRIEF_STEP_SCAN) {
        run_brief_send_blob(out, slot, BRIEF_STEP_PUT, slot->hash);
        return;
    }
    send_next(out, slot);
}

static void send_based(ev_out *out, uint64_t run_id, const unsigned char *bytes, uint32_t len) {
    run_brief_based based = {.run_id = run_id};
    if (len != RUN_BRIEF_HEX + 1u || bytes[RUN_BRIEF_HEX] != '\n') return;
    if (!clone_hex_ok((const char *)bytes, RUN_BRIEF_HEX)) return;
    memcpy(based.base, bytes, RUN_BRIEF_HEX);
    (void)run_brief_emit_based(out, &based);
}

void run_brief_on_wanted(const ev_view *view, const ev_head *head, const run_brief_wanted *event, ev_out *out) {
    run_brief_slot fresh = run_brief_fresh(event, 0u);
    uint8_t why = run_brief_refusal(run_brief_read_briefs(view), event);
    (void)head;
    if (why != 0u) {
        run_brief_send_failed(out, &fresh, BRIEF_STEP_ISSUE, why);
        return;
    }
    run_brief_send_step(out, &fresh, BRIEF_STEP_ISSUE);
}

void run_brief_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    const run_brief_table *briefs = run_brief_read_briefs(view);
    uint32_t index = run_brief_step_index(briefs, event->run_id);
    uint8_t why;
    (void)head;
    if (index >= RUN_BRIEF_SLOTS) return;
    why = run_brief_verdict(&briefs->slots[index], event);
    if (why != 0u) {
        run_brief_send_failed(out, &briefs->slots[index], briefs->slots[index].step, why);
        return;
    }
    step_done(out, &briefs->slots[index]);
}

void run_brief_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    const run_brief_table *briefs = run_brief_read_briefs(view);
    uint32_t index = run_brief_step_index(briefs, event->run_id);
    const unsigned char *bytes;
    uint32_t len = 0;
    (void)head;
    if (index >= RUN_BRIEF_SLOTS || event->stream != PROC_STREAM_STDOUT || event->index != 0u) return;
    if (briefs->slots[index].step != BRIEF_STEP_HEAD) return;
    bytes = ev_view_blob(view, event->hash, &len);
    if (bytes == NULL) return;
    send_based(out, briefs->slots[index].run_id, bytes, len);
}

void run_brief_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_BRIEF_WHY_ENDED, out);
}

void run_brief_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_BRIEF_WHY_ENDED, out);
}

void run_brief_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_BRIEF_WHY_ENDED, out);
}

void run_brief_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_BRIEF_WHY_REFUSED, out);
}

void run_brief_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_BRIEF_WHY_REFUSED, out);
}

void run_brief_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_BRIEF_WHY_ENDED, out);
}

void run_brief_on_stop(const ev_view *view, const ev_head *head, const run_container_stop *event, ev_out *out) {
    const run_brief_table *briefs = run_brief_read_briefs(view);
    uint32_t index = run_brief_index(briefs, event->run_id);
    (void)head;
    if (index >= RUN_BRIEF_SLOTS || briefs->slots[index].state != RUN_BRIEF_SLOT_WORKING) return;
    run_brief_send_failed(out, &briefs->slots[index], briefs->slots[index].step, RUN_BRIEF_WHY_STOPPED);
    send_kill(out, run_brief_read_runs(view), brief_step_id(event->run_id, briefs->slots[index].step));
}
