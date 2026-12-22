#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/proc/src/procd_internal.h"

static drv_push_rc push_answer(procd *driver, const procd_answer *answer) {
    evhost_input input = {driver->config.kinds.system, answer->kind, answer->len, answer->payload};
    return drv_inlet_push(&driver->inlet, &input);
}

void procd_flush(procd *driver) {
    if (drv_inlet_retry(&driver->inlet) != DRV_PUSHED) return;
    while (driver->answer_count > 0u && !drv_inlet_holding(&driver->inlet)) {
        procd_answer answer = driver->answers[driver->answer_first];
        driver->answer_first = (driver->answer_first + 1u) % PROCD_PENDING_MAX;
        driver->answer_count--;
        if (push_answer(driver, &answer) == DRV_STOPPED) return;
    }
}

void procd_emit(procd *driver, uint16_t kind, const void *payload, uint16_t len) {
    procd_answer answer = {.kind = kind, .len = len};
    memcpy(answer.payload, payload, len);
    procd_flush(driver);
    if (driver->answer_count == 0u && !drv_inlet_holding(&driver->inlet)) {
        (void)push_answer(driver, &answer);
        return;
    }
    if (driver->answer_count >= PROCD_PENDING_MAX) {
        driver->counts.dropped_answers++;
        return;
    }
    driver->answers[(driver->answer_first + driver->answer_count) % PROCD_PENDING_MAX] = answer;
    driver->answer_count++;
}

void procd_refuse(procd *driver, uint64_t run_id, uint64_t request_seq, uint8_t reason) {
    proc_start_refused record = {.run_id = run_id, .request_seq = request_seq, .reason = reason};
    driver->counts.refused++;
    procd_emit(driver, driver->config.kinds.start_refused, &record, PROC_START_REFUSED_BYTES);
}

void procd_started(procd *driver, const procd_run *run) {
    proc_started record = {.starts = run->starts, .run_id = run->run_id, .request_seq = run->request_seq};
    procd_emit(driver, driver->config.kinds.started, &record, PROC_STARTED_BYTES);
}

static uint64_t wall_us(const procd_run *run) {
    return (run->ended_ms - run->started_ms) * PROCD_MICROS;
}

static void emit_exited(procd *driver, const procd_run *run) {
    bool signaled = run->exit_info.signal_number != 0;
    proc_exited record = {.run_id = run->run_id, .request_seq = run->request_seq, .wall_time_us = wall_us(run),
                          .user_time_us = run->exit_info.user_time_us,
                          .sys_time_us = run->exit_info.system_time_us,
                          .max_rss_bytes = run->exit_info.max_rss_bytes,
                          .exit_code = signaled ? 0 : run->exit_info.status,
                          .signal = run->exit_info.signal_number,
                          .term_kind = signaled ? PROC_TERM_SIGNALED : PROC_TERM_EXITED,
                          .stdout_chunks = run->chunks[PPROC_STDOUT], .stderr_chunks = run->chunks[PPROC_STDERR],
                          .output_truncated = run->truncated};
    procd_emit(driver, driver->config.kinds.exited, &record, PROC_EXITED_BYTES);
}

static void emit_killed(procd *driver, const procd_run *run) {
    proc_killed record = {.run_id = run->run_id, .request_seq = run->kill_seq, .wall_time_us = wall_us(run),
                          .signal = run->exit_info.signal_number, .reason = run->kill_reason,
                          .stdout_chunks = run->chunks[PPROC_STDOUT], .stderr_chunks = run->chunks[PPROC_STDERR],
                          .output_truncated = run->truncated};
    procd_emit(driver, driver->config.kinds.killed, &record, PROC_KILLED_BYTES);
}

static void emit_timed_out(procd *driver, const procd_run *run) {
    proc_timed_out record = {.run_id = run->run_id, .request_seq = run->request_seq, .wall_time_us = wall_us(run),
                             .wall_limit_ms = run->wall_limit_ms, .signal = run->exit_info.signal_number,
                             .killed_cleanly = 1u, .output_truncated = run->truncated,
                             .stdout_chunks = run->chunks[PPROC_STDOUT], .stderr_chunks = run->chunks[PPROC_STDERR]};
    procd_emit(driver, driver->config.kinds.timed_out, &record, PROC_TIMED_OUT_BYTES);
}

void procd_finish(procd *driver, const procd_run *run) {
    if (run->cause == PROCD_CAUSE_KILL) {
        emit_killed(driver, run);
    } else if (run->cause == PROCD_CAUSE_TIMEOUT) {
        emit_timed_out(driver, run);
    } else {
        emit_exited(driver, run);
    }
}
