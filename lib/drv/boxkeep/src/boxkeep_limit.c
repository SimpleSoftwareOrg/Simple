#include "lib/drv/boxkeep/src/boxkeep_parts.h"

static uint64_t boxkeep_after(uint64_t now_ms, uint64_t span_ms) {
    return span_ms < UINT64_MAX - now_ms ? now_ms + span_ms : UINT64_MAX;
}

uint32_t boxkeep_until(uint32_t wait_ms, uint64_t due_ms, uint64_t now_ms) {
    uint64_t left = due_ms > now_ms ? due_ms - now_ms : 0u;
    return left < wait_ms ? left & UINT32_MAX : wait_ms;
}

void boxkeep_limit_begin(boxkeep *keep) {
    uint64_t now_ms = boxkeep_now(keep);
    keep->cause = ATTEMPTFILE_CAUSE_EXIT;
    keep->wall_at_ms = boxkeep_after(now_ms, keep->wall_limit_ms);
    keep->look_at_ms = now_ms;
}

static bool boxkeep_stop_is_there(boxkeep *keep, uint64_t now_ms) {
    if (now_ms < keep->look_at_ms) {
        return false;
    }
    keep->look_at_ms = boxkeep_after(now_ms, keep->config.stop_look_ms);
    return boxkeep_look(keep, keep->names[BOXORDER_STOP]) == BOXKEEP_PRESENT;
}

static bool boxkeep_is_too_much(const boxkeep *keep, boxout_stream stream) {
    return boxout_dropped(&keep->out, stream) > 0u || boxout_room(&keep->out, stream) == 0u;
}

static attemptfile_cause boxkeep_find_reason(boxkeep *keep, uint64_t now_ms) {
    if (now_ms >= keep->wall_at_ms) {
        return ATTEMPTFILE_CAUSE_WALL;
    }
    if (boxkeep_stop_is_there(keep, now_ms)) {
        return ATTEMPTFILE_CAUSE_STOPPED;
    }
    return boxkeep_is_too_much(keep, BOXOUT_OUTPUT) || boxkeep_is_too_much(keep, BOXOUT_ERRORS) ? ATTEMPTFILE_CAUSE_DISK
                                                                                               : ATTEMPTFILE_CAUSE_NONE;
}

static bool boxkeep_may_run(const boxkeep *keep) {
    return keep->phase == BOXKEEP_STARTING || keep->phase == BOXKEEP_RUNNING;
}

void boxkeep_limit(boxkeep *keep) {
    uint64_t now_ms = boxkeep_now(keep);
    if (!boxkeep_may_run(keep)) {
        return;
    }
    if (keep->reason == ATTEMPTFILE_CAUSE_NONE) {
        keep->reason = boxkeep_find_reason(keep, now_ms);
    }
    if (keep->reason == ATTEMPTFILE_CAUSE_NONE || pproc_kill_step(&keep->program, now_ms, keep->config.term_wait_ms) != PPROC_OK) {
        return;
    }
    if (keep->cause == ATTEMPTFILE_CAUSE_EXIT && !keep->program.exit_recorded) {
        keep->cause = keep->reason;
        keep->kill_at_ms = boxkeep_after(now_ms, keep->config.term_wait_ms);
    }
}

uint32_t boxkeep_limit_wait(const boxkeep *keep, uint32_t wait_ms) {
    uint64_t now_ms = boxkeep_now(keep);
    if (!boxkeep_may_run(keep)) {
        return wait_ms;
    }
    if (keep->reason == ATTEMPTFILE_CAUSE_NONE) {
        return boxkeep_until(boxkeep_until(wait_ms, keep->wall_at_ms, now_ms), keep->look_at_ms, now_ms);
    }
    return now_ms < keep->kill_at_ms ? boxkeep_until(wait_ms, keep->kill_at_ms, now_ms) : wait_ms;
}
