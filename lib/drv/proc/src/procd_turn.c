#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/proc/src/procd_internal.h"

static void run_clear(procd *driver, procd_run *run) {
    memset(run, 0, offsetof(procd_run, text));
    if (!pproc_init(&run->proc, driver->config.sys, driver->config.sys_ctx)) driver->ready = false;
    run->cwd_fd = -1;
}

static void cwd_close(procd *driver, procd_run *run) {
    if (run->cwd_fd >= 0) driver->config.dirs.ops->close_dir(driver->config.dirs.ctx, run->cwd_fd);
    run->cwd_fd = -1;
}

static void refuse_run(procd *driver, procd_run *run, uint8_t reason) {
    cwd_close(driver, run);
    procd_refuse(driver, run->run_id, run->request_seq, reason);
    run_clear(driver, run);
}

static void spawn(procd *driver, procd_run *run, uint64_t starts, uint64_t now) {
    int32_t cwd = -1;
    if (run->starts != starts) {
        refuse_run(driver, run, PROC_REFUSED_BAD_ARGS);
        return;
    }
    run->cwd_fd = driver->config.dirs.ops->open_dir(driver->config.dirs.ctx, run->cwd, run->cwd_len);
    if (run->cwd_fd < 0 || !pproc_int32_of(run->cwd_fd, &cwd)) {
        refuse_run(driver, run, PROC_REFUSED_BAD_CWD);
        return;
    }
    pproc_start_t spec = {run->argv[0], run->argv, run->envp, cwd, run->limits};
    if (pproc_start(&run->proc, &spec) != PPROC_OK) {
        refuse_run(driver, run, PROC_REFUSED_EXEC_FAILED);
        return;
    }
    run->started_ms = now;
    run->state = PROCD_STARTING;
}

static void confirm(procd *driver, procd_run *run) {
    pproc_rc_t polled = pproc_start_poll(&run->proc);
    if (polled == PPROC_AGAIN) return;
    if (polled != PPROC_OK) {
        refuse_run(driver, run, PROC_REFUSED_EXEC_FAILED);
        return;
    }
    cwd_close(driver, run);
    run->state = PROCD_RUNNING;
    procd_started(driver, run);
}

static void ladder(procd *driver, procd_run *run, uint64_t now) {
    bool live = run->state == PROCD_RUNNING || run->state == PROCD_LOST;
    if (!live || run->exited) return;
    if (run->cause == PROCD_CAUSE_NONE && now - run->started_ms >= run->wall_limit_ms) {
        run->cause = PROCD_CAUSE_TIMEOUT;
        run->grace_ms = driver->config.kill_grace_ms;
    }
    if (run->cause != PROCD_CAUSE_NONE) pproc_kill_ask(&run->proc, now, run->grace_ms);
}

static void lose(procd *driver, procd_run *run) {
    proc_unknown record = {.run_id = run->run_id, .request_seq = run->request_seq,
                           .request_kind = driver->config.kinds.start_wanted, .reason = PROC_UNKNOWN_WAIT_FAILED};
    procd_emit(driver, driver->config.kinds.unknown, &record, PROC_UNKNOWN_BYTES);
    run->state = PROCD_LOST;
    run->cause = PROCD_CAUSE_KILL;
    run->grace_ms = 0;
}

static void observe(procd *driver, procd_run *run, uint64_t now) {
    if (run->exited) return;
    pproc_rc_t polled = pproc_poll_exit(&run->proc, &run->exit_info);
    if (polled == PPROC_OK) {
        run->exited = true;
        run->ended_ms = now;
    } else if (polled != PPROC_AGAIN && run->state == PROCD_RUNNING) {
        lose(driver, run);
    }
}

static bool drained(const procd *driver, procd_run *run, uint64_t now) {
    if (run->ended[PPROC_STDOUT] && run->ended[PPROC_STDERR]) return true;
    if (now - run->ended_ms < driver->config.drain_grace_ms) return false;
    if (!run->ended[PPROC_STDOUT]) run->truncated |= PROC_CUT_STDOUT;
    if (!run->ended[PPROC_STDERR]) run->truncated |= PROC_CUT_STDERR;
    return true;
}

static void close_run(procd *driver, procd_run *run) {
    if (run->state == PROCD_RUNNING) procd_finish(driver, run);
    pproc_drop(&run->proc);
    run_clear(driver, run);
}

static void begin(procd *driver, procd_run *run, const drv_turn *turn, uint64_t now) {
    if (driver->sweep.state == PROCD_SWEEP_FAILED) {
        refuse_run(driver, run, PROC_REFUSED_AT_LIMIT);
        return;
    }
    if (!turn->low_space && procd_swept(driver)) spawn(driver, run, turn->starts, now);
}

static void step_run(procd *driver, procd_run *run, const drv_turn *turn, uint64_t now) {
    if (run->state == PROCD_WAITING) begin(driver, run, turn, now);
    if (run->state == PROCD_STARTING) confirm(driver, run);
    if (run->state != PROCD_RUNNING && run->state != PROCD_LOST) return;
    procd_read(driver, run, PPROC_STDOUT, now);
    procd_read(driver, run, PPROC_STDERR, now);
    procd_due(driver, run, now);
    observe(driver, run, now);
    bool over = run->exited && (run->state == PROCD_LOST || drained(driver, run, now));
    if (over && procd_store_all(driver, run)) close_run(driver, run);
}

void procd_turn(void *self, const drv_turn *turn) {
    procd *driver = self;
    if (driver == NULL || !driver->ready || turn == NULL) return;
    uint64_t now = procd_now(driver);
    procd_flush(driver);
    for (uint32_t index = 0; index < PROCD_RUNS_MAX; index++) ladder(driver, &driver->runs[index], now);
    if (drv_inlet_holding(&driver->inlet)) return;
    procd_sweep_turn(driver, now);
    for (uint32_t index = 0; index < PROCD_RUNS_MAX; index++) {
        if (driver->runs[index].state != PROCD_FREE) step_run(driver, &driver->runs[index], turn, now);
    }
}

static bool listening(const procd_run *run, pproc_stream_t stream) {
    return !run->ended[stream] && run->out_used[stream] < PROCD_CHUNK_BYTES;
}

static uint32_t watch_add(drv_watch *watches, uint32_t count, uint32_t capacity, int64_t descriptor) {
    int32_t narrow = -1;
    if (descriptor < 0 || count >= capacity || !pproc_int32_of(descriptor, &narrow)) return count;
    watches[count] = (drv_watch){.descriptor = narrow, .interest = DRV_WATCH_READ};
    return count + 1u;
}

uint32_t procd_report(const void *self, drv_watch *watches, uint32_t capacity) {
    const procd *driver = self;
    uint32_t count = 0;
    if (driver == NULL || watches == NULL) return 0;
    for (uint32_t index = 0; index < PROCD_RUNS_MAX; index++) {
        const procd_run *run = &driver->runs[index];
        if (run->state < PROCD_STARTING) continue;
        count = watch_add(watches, count, capacity, listening(run, PPROC_STDOUT) ? run->proc.out_fd : -1);
        count = watch_add(watches, count, capacity, listening(run, PPROC_STDERR) ? run->proc.err_fd : -1);
        count = watch_add(watches, count, capacity, run->exited ? -1 : run->proc.pidfd);
    }
    return count;
}
