#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_work/run/run_keep/src/run_keep_internal.h"

static int64_t deadline_of(const ev_head *head, uint32_t wall_limit_ms) {
    int64_t span = (int64_t)wall_limit_ms * RUN_KEEP_US_PER_MS;
    if (!ev_time_known(head)) return INT64_MIN;
    if (head->time_us > INT64_MAX - span) return INT64_MAX;
    return head->time_us + span;
}

static proc_start_wanted start_of(const run_table *table, const ev_head *head, const run_wanted *event) {
    proc_start_wanted start = {
        .starts = table->starts, .run_id = event->run_id, .corr_id = event->task_id,
        .deadline_us = deadline_of(head, event->wall_limit_ms), .wall_limit_ms = event->wall_limit_ms,
        .cpu_limit_ms = event->cpu_limit_ms, .mem_limit_bytes = event->mem_limit_bytes,
        .output_limit_bytes = event->output_limit_bytes, .output_limit_chunks = event->output_limit_chunks,
        .arg_count = event->arg_count, .program_bytes = event->program_bytes, .cwd_bytes = event->cwd_bytes,
        .cred_ref_bytes = event->cred_ref_bytes, .args_bytes = event->args_bytes, .stream_mask = event->stream_mask};
    return start;
}

static bool helper_target_ok(const run_table *table, const run_slot *target) {
    bool live = target != NULL && run_keep_live(target->state);
    if (live && target->killing != 0u) return true;
    if (target == NULL || target->starts >= table->starts) return false;
    return live || target->state == RUN_STATE_UNKNOWN;
}

static uint8_t helper_refusal(const run_table *table, uint64_t run_id) {
    const run_slot *target = run_keep_find(table, run_keep_target_of(run_id));
    if (!helper_target_ok(table, target)) return RUN_REFUSED_AT_CAPACITY;
    if (run_keep_helpers(table) >= RUN_KEEP_HELPERS_MAX) return RUN_REFUSED_AT_CAPACITY;
    return 0;
}

static uint8_t refusal_of(const run_table *table, uint64_t run_id) {
    if (run_keep_find(table, run_id) != NULL) return RUN_REFUSED_DUPLICATE;
    if (!run_keep_has_room(table)) return RUN_REFUSED_AT_CAPACITY;
    if (run_keep_is_helper(run_id)) return helper_refusal(table, run_id);
    if (run_keep_active(table) - run_keep_helpers(table) >= RUN_KEEP_ACTIVE_MAX) return RUN_REFUSED_AT_CAPACITY;
    return 0;
}

static void post_step(const ev_view *view, ev_out *out) {
    const run_table *before = run_keep_read_table(view);
    const run_after *after = run_keep_after_of(out);
    if (before == NULL || after == NULL) return;
    clockwake_after_step(out, RUN_CLOCK_WAKE, run_keep_need(&after->table), before->wake_s);
}

void run_keep_on_wanted(const ev_view *view, const ev_head *head, const run_wanted *event, ev_out *out) {
    run_after *after = run_keep_begin(view, head, out);
    ev_bytes bytes = {.bytes = NULL, .len = 0};
    run_keep_tail tail;
    uint8_t reason;
    bytes.bytes = ev_view_tail(view, &bytes.len);
    if (after == NULL) return;
    reason = refusal_of(&after->table, event->run_id);
    if (reason == 0u && !run_keep_tail_of(&after->table, event, bytes, &tail)) reason = RUN_REFUSED_AT_CAPACITY;
    if (reason == 0u) {
        proc_start_wanted start = start_of(&after->table, head, event);
        start.program_bytes = core_at_most_u16(tail.name_bytes, UINT16_MAX);
        start.cwd_bytes = core_at_most_u16(tail.folder_bytes, UINT16_MAX);
        run_keep_send_start(out, &start, &tail);
    } else {
        run_refused refused = {.run_id = event->run_id, .task_id = event->task_id, .reason = reason};
        run_keep_send_refused(out, &refused);
    }
    post_step(view, out);
}

typedef struct tick_sent {
    uint32_t kills;
    uint32_t losses;
} tick_sent;

static void expire(ev_out *out, const run_slot *slot, uint64_t starts, tick_sent *sent) {
    proc_kill_wanted kill = {.starts = starts, .run_id = slot->run_id, .grace_ms = RUN_KEEP_GRACE_MS,
                             .reason = PROC_KILL_TIMEOUT_POLICY};
    run_lost lost = {.task_id = slot->task_id, .run_id = slot->run_id, .request_seq = slot->kill_seq,
                     .starts = slot->starts, .request_kind = RUN_PROC_KILL_WANTED, .reason = RUN_LOST_DEADLINE};
    if (slot->killing == 0u) {
        if (sent->kills < RUN_KEEP_TICK_MAX && run_keep_send_kill(out, &kill)) sent->kills++;
        return;
    }
    if (sent->losses >= RUN_KEEP_TICK_MAX) return;
    run_keep_send_lost(out, &lost);
    sent->losses++;
}

static void lose_open(ev_out *out, const run_slot *slot) {
    run_lost lost = {.task_id = slot->task_id, .run_id = slot->run_id, .request_seq = slot->request_seq,
                     .starts = slot->starts, .request_kind = RUN_PROC_START_WANTED, .reason = RUN_LOST_RESTARTED};
    if (slot->killing != 0u) {
        lost.request_seq = slot->kill_seq;
        lost.request_kind = RUN_PROC_KILL_WANTED;
    }
    run_keep_send_lost(out, &lost);
}

static void lose_unreported(ev_out *out, const run_table *table, uint32_t most) {
    for (uint32_t sent = 0; sent < most; sent++) {
        const run_slot *slot = run_keep_next_unreported(table);
        if (slot == NULL) return;
        lose_open(out, slot);
    }
}

static uint32_t loss_room(uint32_t losses) {
    uint32_t room = RUN_KEEP_TICK_MAX - (losses < RUN_KEEP_TICK_MAX ? losses : RUN_KEEP_TICK_MAX);
    return room < RUN_KEEP_LOSS_MAX ? room : RUN_KEEP_LOSS_MAX;
}

void run_keep_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    run_after *after = run_keep_begin(view, head, out);
    tick_sent sent = {0};
    if (after == NULL) return;
    run_keep_table_on_tick(&after->table, head, event);
    for (uint32_t index = 0; index < RUN_KEEP_SLOTS; index++) {
        const run_slot *slot = &after->table.slots[index];
        if (run_keep_live(slot->state) && slot->left_s == 0u) expire(out, slot, after->table.starts, &sent);
    }
    lose_unreported(out, &after->table, loss_room(sent.losses));
    clockwake_after_tick(out, RUN_CLOCK_WAKE, run_keep_need(&after->table), event);
}

void run_keep_on_boot(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    run_after *after = run_keep_begin(view, head, out);
    if (after == NULL) return;
    run_keep_table_on_boot(&after->table, head, event);
    lose_unreported(out, &after->table, RUN_KEEP_LOSS_MAX);
    clockwake_after_start(out, RUN_CLOCK_WAKE, run_keep_need(&after->table));
}
