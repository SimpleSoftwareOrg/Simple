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

static const run_result_slot *clearing(const ev_view *view, uint64_t step_id) {
    const run_result_table *table = run_result_read_table(view);
    uint32_t index = run_result_index(table, steps_run(step_id));
    if (!steps_is(step_id, STEPS_HARVEST_CLEAR, STEPS_HARVEST_CLEAR) || index >= RUN_RESULT_SLOTS) return NULL;
    return table->slots[index].state == RUN_RESULT_SLOT_WAITING ? &table->slots[index] : NULL;
}

static void fail_step(const ev_view *view, uint64_t step_id, uint8_t why, ev_out *out) {
    const run_result_slot *slot = slot_in(view, step_id, RUN_RESULT_SLOT_WAITING);
    if (slot == NULL) slot = clearing(view, step_id);
    if (slot != NULL) {
        run_result_send_failed(out, slot->run_id, why);
        return;
    }
    slot = slot_in(view, step_id, RUN_RESULT_SLOT_SCANNING);
    if (slot != NULL) run_result_send_failed(out, slot->run_id, RUN_RESULT_WHY_UNCHECKED);
}

static const run_result_slot *removing(const ev_view *view, uint64_t step_id) {
    const run_result_table *table = run_result_read_table(view);
    if (table == NULL) return NULL;
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        const run_result_slot *slot = &table->slots[index];
        if (slot->state == RUN_RESULT_SLOT_REMOVING && slot->clear_id == step_id) return slot;
    }
    return NULL;
}

static uint8_t target_of(const run_result_slot *slot) {
    if (slot->state != RUN_RESULT_SLOT_WAITING && slot->harvest_left == 0u) return RUN_RESULT_TARGET_AGENT;
    return RUN_RESULT_TARGET_HARVEST;
}

static void remove_container(ev_out *out, const run_result_slot *slot, uint64_t seed, uint8_t field) {
    run_result_removal removal = {.run_id = slot->run_id, .task_id = slot->task_id, .seed = seed, .field = field,
                                  .target = target_of(slot)};
    run_result_send_removal(out, &removal);
}

static void ask_retry(const ev_view *view, ev_out *out) {
    const run_result_table *table = run_result_read_table(view);
    clockwake_need need = {.seconds = 1, .data_time = false};
    if (table != NULL) (void)clockwake_after_step(out, RUN_CLOCK_WAKE, need, table->wake_s);
}

static void send_anew(ev_out *out, const run_result_slot *slot) {
    if (slot->redo == STEPS_HARVEST_CLEAR) {
        run_result_send_clear(out, slot->run_id, slot->task_id);
    } else if (slot->redo == STEPS_SCAN || slot->redo == STEPS_SCAN_AGAIN) {
        run_result_send_scan(out, slot, slot->task_id, slot->redo);
    } else {
        run_result_send_harvest(out, slot->run_id, slot->task_id, slot->redo);
    }
}

static void removal_given_up(const ev_view *view, const run_result_slot *slot, ev_out *out) {
    if (slot->harvest_left != 0u) {
        run_result_send_failed(out, slot->run_id, RUN_RESULT_WHY_ENDED);
        return;
    }
    ask_retry(view, out);
    if (slot->reported == 0u) run_result_send_failed(out, slot->run_id, RUN_RESULT_WHY_CONTAINER);
}

static void removal_failed(const ev_view *view, const run_result_slot *slot, ev_out *out) {
    if (steps_is(slot->clear_id, STEPS_AGENT_CLEAR, STEPS_AGENT_CLEAR)) {
        remove_container(out, slot, steps_run(slot->clear_id), STEPS_AGENT_CLEAR_AGAIN);
        return;
    }
    removal_given_up(view, slot, out);
}

static void end_step(const ev_view *view, const ev_head *head, uint64_t step_id, ev_out *out) {
    const run_result_slot *slot = removing(view, step_id);
    if (slot != NULL) {
        removal_failed(view, slot, out);
        return;
    }
    slot = slot_in(view, step_id, RUN_RESULT_SLOT_WAITING);
    if (slot != NULL) remove_container(out, slot, head->seq, STEPS_AGENT_CLEAR);
    else fail_step(view, step_id, RUN_RESULT_WHY_ENDED, out);
}

static void retry_queued(const ev_view *view, const ev_head *head, uint64_t ended_id, ev_out *out) {
    const run_result_table *table = run_result_read_table(view);
    if (run_result_index(table, steps_run(ended_id)) < RUN_RESULT_SLOTS) return;
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        const run_result_slot *slot = &table->slots[index];
        if (slot->state != RUN_RESULT_SLOT_QUEUED && slot->redo == 0u) continue;
        if (slot->redo != 0u) send_anew(out, slot);
        else remove_container(out, slot, head->seq, STEPS_AGENT_CLEAR);
        return;
    }
}

static bool first_try(const run_result_slot *slot, uint8_t stage) {
    return slot != NULL && (slot->again & stage) == 0u;
}

static void try_again(const run_result_slot *slot, ev_out *out) {
    if (slot->state == RUN_RESULT_SLOT_WAITING && first_try(slot, RUN_RESULT_AGAIN_HARVEST)) {
        run_result_send_clear(out, slot->run_id, slot->task_id);
    } else if (slot->state == RUN_RESULT_SLOT_SCANNING && first_try(slot, RUN_RESULT_AGAIN_SCAN)) {
        run_result_send_scan(out, slot, slot->task_id, STEPS_SCAN_AGAIN);
    }
}

static bool harvest_given_up(const run_result_slot *slot) {
    return slot->state == RUN_RESULT_SLOT_WAITING && !first_try(slot, RUN_RESULT_AGAIN_HARVEST);
}

static uint32_t resume(const run_result_slot *slot, uint64_t seed, ev_out *out) {
    if (slot->redo != 0u) {
        send_anew(out, slot);
        return 0u;
    }
    if (slot->state >= RUN_RESULT_SLOT_REMOVING || harvest_given_up(slot)) {
        remove_container(out, slot, seed, STEPS_AGENT_CLEAR);
        return 1u;
    }
    try_again(slot, out);
    return 0u;
}

static const run_result_slot *untried(const ev_view *view, uint64_t step_id) {
    const run_result_slot *slot = slot_in(view, step_id, RUN_RESULT_SLOT_WAITING);
    if (first_try(slot, RUN_RESULT_AGAIN_HARVEST)) return slot;
    slot = slot_in(view, step_id, RUN_RESULT_SLOT_SCANNING);
    return first_try(slot, RUN_RESULT_AGAIN_SCAN) ? slot : NULL;
}

void run_result_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const run_result_table *table = run_result_read_table(view);
    uint64_t seed = head->seq;
    (void)event;
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) seed += resume(&table->slots[index], seed, out);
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
    if (steps_id(event->run_id, STEPS_HARVEST) == 0u || run_result_task_held(table, event->task_id)) {
        run_result_send_failed(out, event->run_id, RUN_RESULT_WHY_BAD);
        return;
    }
    if (run_result_free_slot(table) >= RUN_RESULT_SLOTS) {
        run_result_send_failed(out, event->run_id, RUN_RESULT_WHY_FULL);
        return;
    }
    run_result_removal removal = {.run_id = event->run_id, .task_id = event->task_id, .seed = event->run_id,
                                  .field = STEPS_AGENT_CLEAR};
    run_result_send_removal(out, &removal);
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
        run_result_send_scan(out, slot, task_id, STEPS_SCAN);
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

static void clear_exited(const run_result_slot *slot, const proc_exited *event, ev_out *out) {
    if (ended_well(event, 0)) run_result_send_harvest(out, slot->run_id, slot->task_id, STEPS_HARVEST_AGAIN);
    else run_result_send_failed(out, slot->run_id, RUN_RESULT_WHY_ENDED);
}

static void removal_exited(const ev_view *view, const run_result_slot *slot, const proc_exited *event, ev_out *out) {
    if (!ended_well(event, 0)) removal_failed(view, slot, out);
    else if (slot->harvest_left != 0u) run_result_send_failed(out, slot->run_id, RUN_RESULT_WHY_ENDED);
    else run_result_send_harvest(out, slot->run_id, slot->task_id, STEPS_HARVEST);
}

static void step_exited(const ev_view *view, const proc_exited *event, ev_out *out) {
    const run_result_slot *slot = removing(view, event->run_id);
    if (slot != NULL) {
        removal_exited(view, slot, event, out);
        return;
    }
    slot = slot_in(view, event->run_id, RUN_RESULT_SLOT_WAITING);
    if (slot != NULL) {
        harvest_exited(slot, event, out);
        return;
    }
    slot = slot_in(view, event->run_id, RUN_RESULT_SLOT_SCANNING);
    if (slot != NULL) scan_exited(slot, event, out);
    slot = clearing(view, event->run_id);
    if (slot != NULL) clear_exited(slot, event, out);
}

void run_result_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    step_exited(view, event, out);
    retry_queued(view, head, event->run_id, out);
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
    end_step(view, head, event->run_id, out);
    retry_queued(view, head, event->run_id, out);
}

void run_result_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out) {
    end_step(view, head, event->run_id, out);
    retry_queued(view, head, event->run_id, out);
}

void run_result_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out) {
    const run_result_slot *slot = untried(view, event->run_id);
    if (slot != NULL) try_again(slot, out);
    else end_step(view, head, event->run_id, out);
    retry_queued(view, head, event->run_id, out);
}

void run_result_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out) {
    const run_result_slot *slot = removing(view, event->run_id);
    if (slot != NULL) removal_failed(view, slot, out);
    else fail_step(view, event->run_id, RUN_RESULT_WHY_REFUSED, out);
    retry_queued(view, head, event->run_id, out);
}

static void refused_step(const ev_view *view, const run_refused *event, ev_out *out) {
    const run_result_table *table = run_result_read_table(view);
    if (event->reason == RUN_REFUSED_AT_CAPACITY && run_result_unplaced_index(table, event->run_id) < RUN_RESULT_SLOTS) ask_retry(view, out);
    else fail_step(view, event->run_id, RUN_RESULT_WHY_REFUSED, out);
}

void run_result_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out) {
    const run_result_slot *slot = removing(view, event->run_id);
    (void)head;
    if (slot == NULL) refused_step(view, event, out);
    else if (event->reason != RUN_REFUSED_AT_CAPACITY || slot->reported != 0u) removal_given_up(view, slot, out);
    else ask_retry(view, out);
}

void run_result_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out) {
    const run_result_slot *slot = removing(view, event->run_id);
    (void)head;
    if (event->reason == RUN_LOST_RESTARTED && (slot != NULL || untried(view, event->run_id) != NULL)) return;
    if (event->reason == RUN_LOST_RESTARTED && slot_in(view, event->run_id, RUN_RESULT_SLOT_WAITING) != NULL) return;
    if (slot != NULL) removal_given_up(view, slot, out);
    else fail_step(view, event->run_id, RUN_RESULT_WHY_ENDED, out);
}

static uint8_t clock_field(const run_result_slot *slot) {
    return slot->state == RUN_RESULT_SLOT_QUEUED ? STEPS_AGENT_CLEAR : STEPS_AGENT_CLEAR_AGAIN;
}

static clockwake_need retry_due(const run_result_table *table, const ev_head *head, const clock_tick *tick,
                                ev_out *out) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    uint32_t sent = 0;
    for (uint32_t index = 0; index < RUN_RESULT_SLOTS; index++) {
        const run_result_slot *slot = &table->slots[index];
        clockwake_need left = {.seconds = run_result_left_after(slot, tick), .data_time = false};
        if (!run_result_waits(slot)) continue;
        if (left.seconds == 0u) {
            if (slot->redo != 0u) send_anew(out, slot);
            else remove_container(out, slot, head->seq + sent, clock_field(slot));
            sent++;
        }
        need = clockwake_least(need, left);
    }
    return need;
}

void run_result_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    const run_result_table *table = run_result_read_table(view);
    if (table == NULL) return;
    (void)clockwake_after_tick(out, RUN_CLOCK_WAKE, retry_due(table, head, event, out), event);
}

clockwake_need run_result_need_view(const ev_view *view, int64_t time_us) {
    (void)time_us;
    return run_result_need(run_result_read_table(view));
}

const clockwake_probe run_result_clock_probe = {
    .selector = "run.result", .wake_offset = offsetof(run_result_table, wake_s), .need = run_result_need_view};
