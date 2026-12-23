#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_work/run/run_clone/src/run_clone_glue.h"
#include "systems/factory_work/run/run_names/run_names.h"

typedef struct run_clone_tail {
    size_t used;
    size_t program;
    size_t cwd;
    size_t args;
    unsigned char bytes[RUN_CLONE_TAIL_MAX];
} run_clone_tail;

static const char run_clone_slash[] = "/";
static const char run_clone_end[] = "";
static const char run_clone_hex[] = "0123456789abcdef";

static void tail_put(run_clone_tail *tail, const void *text, size_t len) {
    if (len > RUN_CLONE_TAIL_MAX - tail->used) return;
    memcpy(tail->bytes + tail->used, text, len);
    tail->used += len;
}

static void tail_build(run_clone_tail *tail, uint8_t step, uint64_t run_id) {
    char digits[RUN_NAMES_DIGITS_MAX];
    memset(tail, 0, sizeof *tail);
    tail_put(tail, clone_programs[step], strlen(clone_programs[step]));
    tail->program = tail->used;
    tail_put(tail, run_names_work_dir, strlen(run_names_work_dir));
    tail_put(tail, run_clone_slash, strlen(run_clone_slash));
    tail_put(tail, digits, run_names_decimal(run_id, digits));
    tail->cwd = tail->used - tail->program;
}

static void tail_revision(run_clone_tail *tail, const run_clone_slot *slot) {
    size_t before = tail->used;
    if (run_clone_has_asked(slot)) {
        tail_put(tail, slot->asked, RUN_CLONE_HEX);
    } else {
        tail_put(tail, clone_head, strlen(clone_head));
    }
    tail_put(tail, run_clone_end, sizeof run_clone_end);
    tail->args = tail->used - before;
}

static void tail_hash(run_clone_tail *tail, const uint8_t *hash) {
    char hex[RUN_FOLLOW_HASH_BYTES * 2];
    size_t before = tail->used;
    for (size_t index = 0; index < RUN_FOLLOW_HASH_BYTES; index++) {
        hex[index * 2u] = run_clone_hex[(hash[index] >> 4u) & 0x0fu];
        hex[index * 2u + 1u] = run_clone_hex[hash[index] & 0x0fu];
    }
    tail_put(tail, hex, sizeof hex);
    tail_put(tail, run_clone_end, sizeof run_clone_end);
    tail->args = tail->used - before;
}

static void tail_base(run_clone_tail *tail, const run_clone_slot *slot) {
    size_t before = tail->used;
    tail_put(tail, slot->base, RUN_CLONE_HEX);
    tail_put(tail, run_clone_end, sizeof run_clone_end);
    tail->args = tail->used - before;
}

static run_wanted step_want(const run_clone_slot *slot, uint8_t step, const run_clone_tail *tail) {
    run_wanted want = {.run_id = clone_step_id(slot->run_id, step), .task_id = slot->task_id,
                       .wall_limit_ms = RUN_CLONE_STEP_WALL_MS, .arg_count = tail->args > 0u ? 1u : 0u,
                       .program_bytes = tail->program & UINT16_MAX, .cwd_bytes = tail->cwd & UINT16_MAX,
                       .args_bytes = tail->args & UINT32_MAX, .stream_mask = RUN_CLONE_STREAMS};
    return want;
}

static void send_step(ev_out *out, const run_clone_slot *slot, uint8_t step, const uint8_t *hash) {
    run_clone_tail tail;
    run_wanted want;
    unsigned char *rest;
    tail_build(&tail, step, slot->run_id);
    if (step == CLONE_STEP_SWITCH) tail_revision(&tail, slot);
    if (step == CLONE_STEP_APPLY && hash != NULL) tail_hash(&tail, hash);
    if (step == CLONE_STEP_DIFF) tail_base(&tail, slot);
    want = step_want(slot, step, &tail);
    rest = run_clone_emit_wanted(out, &want, tail.used & UINT32_MAX);
    if (rest == NULL) return;
    memcpy(rest, tail.bytes, tail.used);
    ev_commit(out);
}

static void send_check(ev_out *out, const run_clone_slot *slot, const run_clone_follow *follow) {
    run_clone_check check = {.run_id = slot->run_id, .patch_bytes = follow->patch_bytes};
    memcpy(check.patch, follow->patch, RUN_FOLLOW_HASH_BYTES);
    (void)run_clone_emit_check(out, &check);
}

static void send_failed(ev_out *out, const run_clone_slot *slot, uint8_t step, uint8_t why) {
    run_clone_failed failed = {.run_id = slot->run_id, .task_id = slot->task_id, .step = step, .reason = why};
    (void)run_clone_emit_failed(out, &failed);
}

static uint8_t container_refusal(const run_clone_table *clones, const run_clone_slot *slot) {
    uint32_t follow_index;
    if (slot->followed == 0u) return 0;
    if (slot->step != CLONE_STEP_DIFF) return RUN_CLONE_WHY_DIFFERENT;
    follow_index = run_clone_follow_index(clones, slot->run_id);
    if (follow_index >= RUN_CLONE_SLOTS) return RUN_CLONE_WHY_DIFFERENT;
    return run_clone_diff_verdict(&clones->follows[follow_index]);
}

static void send_container(ev_out *out, const run_clone_table *clones, const run_clone_slot *slot) {
    run_container_wanted want = {.run_id = slot->run_id, .task_id = slot->task_id, .wall_limit_ms = slot->wall_limit_ms};
    uint8_t why = container_refusal(clones, slot);
    if (why != 0u) {
        send_failed(out, slot, slot->step, why);
        return;
    }
    (void)run_clone_emit_container(out, &want);
}

static bool killable(const run_slot *slot) {
    if (slot == NULL || slot->killing != 0u) return false;
    return slot->state == RUN_STATE_REQUESTED || slot->state == RUN_STATE_STARTED;
}

static void send_kill(ev_out *out, const run_table *runs, uint64_t step_id) {
    proc_kill_wanted kill = {.run_id = step_id, .grace_ms = RUN_CLONE_GRACE_MS, .reason = PROC_KILL_CANCEL};
    if (!killable(run_keep_find(runs, step_id))) return;
    kill.starts = runs->starts;
    (void)run_clone_emit_kill(out, &kill);
}

static void send_based(ev_out *out, uint64_t run_id, const unsigned char *bytes, uint32_t len) {
    run_clone_based based = {.run_id = run_id};
    if (len != RUN_CLONE_HEX + 1u || bytes[RUN_CLONE_HEX] != '\n') return;
    if (!clone_hex_ok((const char *)bytes, RUN_CLONE_HEX)) return;
    memcpy(based.base, bytes, RUN_CLONE_HEX);
    (void)run_clone_emit_based(out, &based);
}

static void send_sized(ev_out *out, uint64_t run_id, const unsigned char *bytes, uint32_t len) {
    run_clone_sized sized = {.run_id = run_id};
    if (!clone_size_of(bytes, len, &sized.bytes)) return;
    (void)run_clone_emit_sized(out, &sized);
}

static void fail_step(const ev_view *view, uint64_t step_id, uint8_t why, ev_out *out) {
    const run_clone_table *clones = run_clone_read_clones(view);
    uint32_t index = run_clone_step_index(clones, step_id);
    if (index >= RUN_CLONE_SLOTS) return;
    send_failed(out, &clones->slots[index], clones->slots[index].step, why);
}

void run_clone_on_wanted(const ev_view *view, const ev_head *head, const run_clone_wanted *event, ev_out *out) {
    run_clone_slot fresh = run_clone_fresh(event, 0u);
    uint8_t why = run_clone_refusal(run_clone_read_clones(view), event);
    (void)head;
    if (why != 0u) {
        send_failed(out, &fresh, CLONE_STEP_COPY, why);
        return;
    }
    send_step(out, &fresh, CLONE_STEP_COPY, NULL);
}

static void next_after_gate(ev_out *out, const run_clone_table *clones, const run_clone_slot *slot) {
    uint32_t follow_index = run_clone_follow_index(clones, slot->run_id);
    const run_clone_follow *follow = follow_index < RUN_CLONE_SLOTS ? &clones->follows[follow_index] : NULL;
    if (slot->step == CLONE_STEP_GATE) {
        if (slot->followed == 0u || follow == NULL) send_container(out, clones, slot);
        else if (follow->patch_bytes == 0u) send_failed(out, slot, CLONE_STEP_APPLY, RUN_CLONE_WHY_STORE);
        else send_check(out, slot, follow);
        return;
    }
    if (slot->step == CLONE_STEP_APPLY) {
        send_step(out, slot, CLONE_STEP_DIFF, NULL);
        return;
    }
    send_container(out, clones, slot);
}

void run_clone_on_exited(const ev_view *view, const ev_head *head, const proc_exited *event, ev_out *out) {
    const run_clone_table *clones = run_clone_read_clones(view);
    uint32_t index = run_clone_step_index(clones, event->run_id);
    const run_clone_slot *slot;
    uint8_t why;
    (void)head;
    if (index >= RUN_CLONE_SLOTS) return;
    slot = &clones->slots[index];
    why = run_clone_verdict(slot, event);
    if (why != 0u) send_failed(out, slot, slot->step, why);
    else if (slot->step < CLONE_STEP_GATE) send_step(out, slot, (slot->step + 1u) & UINT8_MAX, NULL);
    else next_after_gate(out, clones, slot);
}

static void check_patch(const ev_view *view, const run_clone_slot *slot, const run_clone_check *event, ev_out *out) {
    const unsigned char *bytes;
    patch_sum *sum;
    uint32_t len = 0;
    uint32_t room = 0;
    if (event->patch_bytes == 0u) {
        send_failed(out, slot, CLONE_STEP_APPLY, RUN_CLONE_WHY_STORE);
        return;
    }
    bytes = ev_view_blob(view, event->patch, &len);
    if (bytes == NULL || len != event->patch_bytes) {
        send_failed(out, slot, CLONE_STEP_APPLY, RUN_CLONE_WHY_STORE);
        return;
    }
    sum = ev_scratch(out, &room);
    if (sum == NULL || room < sizeof *sum) return;
    if (patch_check(bytes, len, sum) != PATCH_GOOD) send_failed(out, slot, CLONE_STEP_APPLY, RUN_CLONE_WHY_CONTENT);
    else send_step(out, slot, CLONE_STEP_APPLY, event->patch);
}

void run_clone_on_check(const ev_view *view, const ev_head *head, const run_clone_check *event, ev_out *out) {
    const run_clone_table *clones = run_clone_read_clones(view);
    uint32_t index = run_clone_index(clones, event->run_id);
    const run_clone_slot *slot;
    (void)head;
    if (index >= RUN_CLONE_SLOTS || clones->slots[index].state != RUN_CLONE_SLOT_WORKING) return;
    slot = &clones->slots[index];
    if (slot->step != CLONE_STEP_APPLY) return;
    check_patch(view, slot, event, out);
}

void run_clone_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    const run_clone_table *clones = run_clone_read_clones(view);
    uint32_t index = run_clone_step_index(clones, event->run_id);
    const unsigned char *bytes;
    uint32_t len = 0;
    (void)head;
    if (index >= RUN_CLONE_SLOTS || event->stream != PROC_STREAM_STDOUT || event->index != 0u) return;
    if (clones->slots[index].step != CLONE_STEP_BASE && clones->slots[index].step != CLONE_STEP_SIZE) return;
    bytes = ev_view_blob(view, event->hash, &len);
    if (bytes == NULL) return;
    if (clones->slots[index].step == CLONE_STEP_BASE) send_based(out, clones->slots[index].run_id, bytes, len);
    if (clones->slots[index].step == CLONE_STEP_SIZE) send_sized(out, clones->slots[index].run_id, bytes, len);
}

void run_clone_on_killed(const ev_view *view, const ev_head *head, const proc_killed *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_CLONE_WHY_ENDED, out);
}

void run_clone_on_timed_out(const ev_view *view, const ev_head *head, const proc_timed_out *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_CLONE_WHY_ENDED, out);
}

void run_clone_on_unknown(const ev_view *view, const ev_head *head, const proc_unknown *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_CLONE_WHY_ENDED, out);
}

void run_clone_on_start_refused(const ev_view *view, const ev_head *head, const proc_start_refused *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_CLONE_WHY_REFUSED, out);
}

void run_clone_on_refused(const ev_view *view, const ev_head *head, const run_refused *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_CLONE_WHY_REFUSED, out);
}

void run_clone_on_lost(const ev_view *view, const ev_head *head, const run_lost *event, ev_out *out) {
    (void)head;
    fail_step(view, event->run_id, RUN_CLONE_WHY_ENDED, out);
}

void run_clone_on_stop(const ev_view *view, const ev_head *head, const run_container_stop *event, ev_out *out) {
    const run_clone_table *clones = run_clone_read_clones(view);
    uint32_t index = run_clone_index(clones, event->run_id);
    (void)head;
    if (index >= RUN_CLONE_SLOTS || clones->slots[index].state != RUN_CLONE_SLOT_WORKING) return;
    send_failed(out, &clones->slots[index], clones->slots[index].step, RUN_CLONE_WHY_STOPPED);
    send_kill(out, run_clone_read_runs(view), clone_step_id(event->run_id, clones->slots[index].step));
}
