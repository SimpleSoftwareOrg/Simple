#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_work/run/run_result/src/run_result_send.h"
#include "systems/factory_work/run/steps/steps.h"

static const run_result_slot *slot_in(const ev_view *view, uint64_t step_id, uint8_t state) {
    const run_result_table *table = run_result_read_table(view);
    uint32_t index = run_result_step_index(table, step_id, state);
    return index < RUN_RESULT_SLOTS ? &table->slots[index] : NULL;
}

static void fail_step(const ev_view *view, uint64_t step_id, uint8_t why, ev_out *out) {
    const run_result_slot *slot = slot_in(view, step_id, RUN_RESULT_SLOT_WAITING);
    if (slot != NULL) {
        run_result_send_failed(out, slot->run_id, why);
        return;
    }
    slot = slot_in(view, step_id, RUN_RESULT_SLOT_SCANNING);
    if (slot != NULL) run_result_send_failed(out, slot->run_id, RUN_RESULT_WHY_UNCHECKED);
}

static run_result_room *room_of(ev_out *out) {
    uint32_t bytes = 0;
    run_result_room *room = ev_scratch(out, &bytes);
    return room == NULL || bytes < sizeof *room ? NULL : room;
}

void run_result_on_ended(const ev_view *view, const ev_head *head, const run_agent_ended *event, ev_out *out) {
    const run_result_table *table = run_result_read_table(view);
    (void)head;
    if (run_result_index(table, event->run_id) < RUN_RESULT_SLOTS) return;
    if (steps_id(event->run_id, STEPS_HARVEST) == 0u) {
        run_result_send_failed(out, event->run_id, RUN_RESULT_WHY_BAD);
        return;
    }
    if (run_result_free_slot(table) >= RUN_RESULT_SLOTS) {
        run_result_send_failed(out, event->run_id, RUN_RESULT_WHY_FULL);
        return;
    }
    run_result_send_harvest(out, event->run_id, event->task_id);
}

static bool too_large(const run_result_slot *slot) {
    return slot->bytes[RUN_RESULT_OUT] > RUN_RESULT_PATCH_MAX;
}

static void take_scanned(const run_result_slot *slot, ev_out *out) {
    if (slot->chunks[RUN_RESULT_OUT] == 0u) {
        run_result_send_unread(out, slot, RUN_PATCH_EMPTY);
    } else if (too_large(slot)) {
        run_result_send_unread(out, slot, RUN_PATCH_TOO_LARGE);
    } else {
        run_result_send_check(out, slot);
    }
}

static void take_harvest(const run_result_slot *slot, const proc_exited *event, uint64_t task_id, ev_out *out) {
    if (event->output_truncated != 0u) {
        run_result_send_unscanned(out, slot, RUN_PATCH_TOO_LARGE);
    } else if (slot->chunks[RUN_RESULT_OUT] > 1u && !too_large(slot)) {
        run_result_send_failed(out, slot->run_id, RUN_RESULT_WHY_OUTPUT);
    } else if (slot->chunks[RUN_RESULT_OUT] == 0u && !run_result_report_kept(slot)) {
        run_result_send_unscanned(out, slot, RUN_PATCH_EMPTY);
    } else {
        run_result_send_scan(out, slot, task_id);
    }
}

static bool ended_well(const proc_exited *event, int32_t code) {
    return event->term_kind == PROC_TERM_EXITED && event->exit_code == code;
}

static void harvest_exited(const run_result_slot *slot, const proc_exited *event, ev_out *out) {
    if (!ended_well(event, 0)) {
        run_result_send_failed(out, slot->run_id, RUN_RESULT_WHY_EXIT);
        return;
    }
    take_harvest(slot, event, slot->task_id, out);
}

static void scan_exited(const run_result_slot *slot, const proc_exited *event, ev_out *out) {
    if (ended_well(event, 0)) {
        take_scanned(slot, out);
        return;
    }
    run_result_send_failed(out, slot->run_id,
                           ended_well(event, RUN_RESULT_SCAN_FOUND) ? RUN_RESULT_WHY_SECRET : RUN_RESULT_WHY_UNCHECKED);
}

void run_result_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    const run_result_slot *slot = slot_in(view, event->run_id, RUN_RESULT_SLOT_WAITING);
    (void)head;
    if (slot != NULL) {
        harvest_exited(slot, event, out);
        return;
    }
    slot = slot_in(view, event->run_id, RUN_RESULT_SLOT_SCANNING);
    if (slot != NULL) scan_exited(slot, event, out);
}

void run_result_on_check(const ev_view *view, const ev_head *head, const run_patch_check *event, ev_out *out) {
    run_result_room *room = room_of(out);
    uint32_t len = 0;
    const unsigned char *bytes = ev_view_blob(view, event->patch, &len);
    (void)head;
    if (room == NULL || bytes == NULL) {
        run_result_send_failed(out, event->run_id, RUN_RESULT_WHY_STORE);
        return;
    }
    run_result_send_read(out, event, &room->sum, patch_check(bytes, len, &room->sum));
}

static uint8_t at_most_a_byte(uint32_t count) {
    uint32_t kept = count > UINT8_MAX ? UINT8_MAX : count;
    return kept & UINT8_MAX;
}

void run_result_on_ready(const ev_view *view, const ev_head *head, const run_patch_ready *event, ev_out *out) {
    run_result_room *room = room_of(out);
    run_report_read told = {.run_id = event->run_id};
    const unsigned char *bytes;
    uint32_t len = 0;
    (void)head;
    if (room == NULL || event->has_report == 0u) return;
    bytes = ev_view_blob(view, event->report, &len);
    if (bytes == NULL || !report_read(&room->reader, bytes, len, &room->agent)) return;
    told.met = at_most_a_byte(room->agent.met);
    told.not_met = at_most_a_byte(room->agent.not_met);
    told.not_checked = at_most_a_byte(room->agent.not_checked);
    if ((told.met | told.not_met | told.not_checked) != 0u) (void)run_result_emit_read(out, &told);
}

void run_result_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_RESULT_WHY_ENDED, out);
}

void run_result_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_RESULT_WHY_ENDED, out);
}

void run_result_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_RESULT_WHY_ENDED, out);
}

void run_result_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_RESULT_WHY_REFUSED, out);
}

void run_result_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_RESULT_WHY_REFUSED, out);
}

void run_result_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_RESULT_WHY_ENDED, out);
}
