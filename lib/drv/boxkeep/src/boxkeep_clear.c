#include "lib/drv/boxkeep/src/boxkeep_parts.h"

enum { BOXKEEP_CLEARS_AFTER_EXIT = 1, BOXKEEP_CLEARS_AFTER_KILL = 2 };

void boxkeep_clear_begin(boxkeep *keep, uint64_t now_ms, bool by_itself) {
    bool none = keep->order.clear[0] == NULL;
    keep->phase = none ? BOXKEEP_ENDING : BOXKEEP_CLEARING;
    keep->clear.wanted = by_itself ? BOXKEEP_CLEARS_AFTER_EXIT : BOXKEEP_CLEARS_AFTER_KILL;
    keep->clear.next_ms = now_ms;
}

static void boxkeep_clear_failed(boxkeep *keep, uint64_t now_ms) {
    uint32_t pause_ms = keep->clear.failed == 0u ? keep->config.clear_again_ms : keep->config.clear_retry_ms;
    keep->clear.failed++;
    keep->clear.next_ms = boxkeep_after(now_ms, pause_ms);
}

static void boxkeep_clear_worked(boxkeep *keep, uint64_t now_ms) {
    keep->clear.failed = 0;
    keep->clear.wanted--;
    keep->clear.next_ms = boxkeep_after(now_ms, keep->config.clear_gap_ms);
    if (keep->clear.wanted == 0u) {
        keep->phase = BOXKEEP_ENDING;
    }
}

static void boxkeep_clear_start(boxkeep *keep, uint64_t now_ms) {
    keep->clear.runs = boxkeep_run(keep, &keep->clear.command, keep->order.clear, boxkeep_folder(keep));
    keep->clear.limit_at_ms = boxkeep_after(now_ms, keep->config.clear_limit_ms);
    if (!keep->clear.runs) {
        boxkeep_clear_failed(keep, now_ms);
    }
}

static void boxkeep_clear_drop(boxkeep *keep, pproc_stream_t stream) {
    pproc_buffer_t buffer = {keep->scratch, sizeof keep->scratch};
    for (uint32_t piece = 0; piece < BOXKEEP_PIECES; piece++) {
        size_t count = 0;
        if (pproc_read(&keep->clear.command, stream, buffer, &count) != PPROC_OK || count == 0u) {
            return;
        }
    }
}

static void boxkeep_clear_ended(boxkeep *keep, const pproc_exit_t *exit, uint64_t now_ms) {
    bool in_time = keep->clear.command.kill_phase == 0;
    (void)pproc_close(&keep->clear.command);
    keep->clear.runs = false;
    if (in_time && exit->status == 0 && exit->signal_number == 0) {
        boxkeep_clear_worked(keep, now_ms);
    } else {
        boxkeep_clear_failed(keep, now_ms);
    }
}

static void boxkeep_clear_look(boxkeep *keep, uint64_t now_ms) {
    pproc_t *command = &keep->clear.command;
    pproc_exit_t exit = {0};
    boxkeep_clear_drop(keep, PPROC_STDOUT);
    boxkeep_clear_drop(keep, PPROC_STDERR);
    if (now_ms >= keep->clear.limit_at_ms) {
        (void)pproc_kill_step(command, now_ms, keep->config.term_wait_ms);
    }
    if (pproc_poll_exit(command, &exit) == PPROC_OK) {
        boxkeep_clear_ended(keep, &exit, now_ms);
    }
}

void boxkeep_clear_step(boxkeep *keep, uint64_t now_ms) {
    if (!keep->gone) {
        (void)boxkeep_save(keep, now_ms, true);
    }
    if (keep->clear.runs) {
        boxkeep_clear_look(keep, now_ms);
    } else if (now_ms >= keep->clear.next_ms) {
        boxkeep_clear_start(keep, now_ms);
    }
}

uint32_t boxkeep_clear_wait(const boxkeep *keep, uint32_t wait_ms, uint64_t now_ms) {
    uint64_t due_ms = keep->clear.runs ? keep->clear.limit_at_ms : keep->clear.next_ms;
    if (keep->phase != BOXKEEP_CLEARING) {
        return wait_ms;
    }
    return due_ms > now_ms ? boxkeep_until(wait_ms, due_ms, now_ms) : wait_ms;
}
