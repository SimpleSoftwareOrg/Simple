#include <asm/fcntl.h>

#include "lib/drv/boxkeep/src/boxkeep_parts.h"

int64_t boxkeep_folder(const boxkeep *keep) {
    return keep->config.sys->open(keep->config.sys_ctx, keep->order.cwd, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
}

bool boxkeep_run(boxkeep *keep, pproc_t *process, char *const *words, int64_t folder) {
    pproc_start_t start = {.program = words[0], .argv = words, .environment = keep->order.environment};
    bool started = folder >= 0 && pproc_int32_of(folder, &start.cwd_fd) && pproc_start(process, &start) == PPROC_OK;
    if (folder >= 0) {
        (void)keep->config.sys->close(keep->config.sys_ctx, folder);
    }
    return started;
}

void boxkeep_launch(boxkeep *keep) {
    int64_t folder = boxkeep_folder(keep);
    keep->code = BOXKEEP_NOT_STARTED_CODE;
    if (folder < 0) {
        keep->phase = BOXKEEP_ENDING;
    } else if (boxkeep_run(keep, &keep->program, keep->order.arguments, folder)) {
        keep->phase = BOXKEEP_STARTING;
    } else {
        boxkeep_clear_begin(keep, boxkeep_now(keep), true);
    }
}

static void boxkeep_confirm(boxkeep *keep, uint64_t now_ms) {
    pproc_rc_t result = pproc_start_poll(&keep->program);
    if (result == PPROC_OK) {
        keep->phase = BOXKEEP_RUNNING;
    } else if (result != PPROC_AGAIN) {
        boxkeep_clear_begin(keep, now_ms, keep->cause == ATTEMPTFILE_CAUSE_EXIT);
    }
}

static pproc_stream_t boxkeep_pipe(boxout_stream stream) {
    return stream == BOXOUT_OUTPUT ? PPROC_STDOUT : PPROC_STDERR;
}

static void boxkeep_read(boxkeep *keep, boxout_stream stream, uint64_t now_ms) {
    for (uint32_t piece = 0; piece < BOXKEEP_PIECES && !keep->closed[stream]; piece++) {
        size_t count = 0;
        size_t room = boxout_room(&keep->out, stream);
        pproc_buffer_t buffer = {keep->scratch, room < sizeof keep->scratch ? room : sizeof keep->scratch};
        if (room == 0u || pproc_read(&keep->program, boxkeep_pipe(stream), buffer, &count) != PPROC_OK) {
            return;
        }
        keep->closed[stream] = count == 0u;
        if (boxout_add(&keep->out, stream, (core_str_t){keep->scratch, count}, now_ms).code == BOXOUT_FAILED) {
            boxkeep_fail(keep, now_ms);
        }
    }
}

static void boxkeep_watch_exit(boxkeep *keep, uint64_t now_ms) {
    if (keep->exited || pproc_poll_exit(&keep->program, &keep->exit) != PPROC_OK) {
        return;
    }
    keep->exited = true;
    keep->drain_from_ms = now_ms;
    keep->code = keep->exit.signal_number != 0 ? BOXKEEP_SIGNAL_CODE + keep->exit.signal_number : keep->exit.status;
}

static void boxkeep_hold_drain(boxkeep *keep, uint64_t now_ms) {
    for (boxout_stream stream = BOXOUT_OUTPUT; stream < BOXOUT_STREAMS; stream++) {
        if (!keep->closed[stream] && boxout_room(&keep->out, stream) == 0u) {
            keep->drain_from_ms = now_ms;
        }
    }
}

static bool boxkeep_drained(const boxkeep *keep, uint64_t now_ms) {
    bool all_closed = keep->closed[BOXOUT_OUTPUT] && keep->closed[BOXOUT_ERRORS];
    return all_closed || now_ms - keep->drain_from_ms >= keep->config.drain_ms;
}

static void boxkeep_follow(boxkeep *keep, uint64_t now_ms) {
    boxkeep_watch_exit(keep, now_ms);
    boxkeep_read(keep, BOXOUT_OUTPUT, now_ms);
    boxkeep_read(keep, BOXOUT_ERRORS, now_ms);
    boxkeep_hold_drain(keep, now_ms);
    (void)boxkeep_save(keep, now_ms, false);
    if (keep->exited && boxkeep_drained(keep, now_ms)) {
        boxkeep_clear_begin(keep, now_ms, keep->cause == ATTEMPTFILE_CAUSE_EXIT);
    }
}

static void boxkeep_leave(boxkeep *keep, uint64_t now_ms) {
    (void)pproc_kill_step(&keep->program, now_ms, 0);
    (void)pproc_kill_step(&keep->program, now_ms, 0);
    keep->gone = true;
    keep->failing = false;
    if (keep->phase == BOXKEEP_STARTING || keep->phase == BOXKEEP_RUNNING) {
        boxkeep_clear_begin(keep, now_ms, false);
    }
}

static uint32_t boxkeep_wait(const boxkeep *keep, uint64_t now_ms) {
    uint32_t wait_ms = keep->phase == BOXKEEP_STARTING ? keep->config.start_wait_ms : keep->config.turn_wait_ms;
    if (keep->phase == BOXKEEP_RUNNING && keep->exited) {
        wait_ms = boxkeep_until(wait_ms, keep->drain_from_ms + keep->config.drain_ms, now_ms);
    }
    wait_ms = boxkeep_clear_wait(keep, wait_ms, now_ms);
    wait_ms = keep->failing ? boxkeep_until(wait_ms, keep->retry_at_ms, now_ms) : wait_ms;
    return boxkeep_limit_wait(keep, wait_ms);
}

static bool boxkeep_over(boxkeep *keep, uint64_t now_ms) {
    if (!keep->gone) {
        return boxkeep_finish(keep, now_ms);
    }
    boxkeep_release(keep);
    return true;
}

static bool boxkeep_advance(boxkeep *keep, uint64_t now_ms) {
    if (keep->phase == BOXKEEP_STARTING) {
        boxkeep_confirm(keep, now_ms);
    }
    if (keep->phase == BOXKEEP_RUNNING) {
        boxkeep_follow(keep, now_ms);
    }
    boxkeep_limit(keep);
    if (keep->phase == BOXKEEP_CLEARING) {
        boxkeep_clear_step(keep, now_ms);
    }
    return keep->phase == BOXKEEP_ENDING && boxkeep_over(keep, now_ms);
}

boxkeep_rc boxkeep_turn(boxkeep *keep, uint32_t *wait_ms) {
    uint64_t now_ms;
    if (keep == NULL || wait_ms == NULL || keep->phase == BOXKEEP_IDLE) {
        return BOXKEEP_WRONG_CALL;
    }
    now_ms = boxkeep_now(keep);
    *wait_ms = 0;
    if (keep->failing && boxkeep_look(keep, keep->records[ATTEMPTFILE_STARTED]) == BOXKEEP_ABSENT) {
        boxkeep_leave(keep, now_ms);
    }
    if (boxkeep_advance(keep, now_ms)) {
        return keep->gone ? BOXKEEP_GONE : BOXKEEP_ENDED;
    }
    *wait_ms = boxkeep_wait(keep, now_ms);
    return BOXKEEP_RUNS;
}
