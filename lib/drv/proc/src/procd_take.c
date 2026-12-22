#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/proc/src/procd_internal.h"

static bool tail_ok(const proc_start_wanted *fixed, uint32_t len) {
    uint64_t tail = (uint64_t)fixed->program_bytes + fixed->cwd_bytes + fixed->cred_ref_bytes + fixed->args_bytes;
    return tail + PROC_START_WANTED_BYTES == len;
}

static bool request_read(const evhost_delivery *delivery, procd_request *request) {
    memset(request, 0, sizeof *request);
    if (delivery->payload == NULL || delivery->head.len < PROC_START_WANTED_BYTES) return false;
    memcpy(&request->fixed, delivery->payload, sizeof request->fixed);
    request->seq = delivery->head.seq;
    if (!tail_ok(&request->fixed, delivery->head.len)) return true;
    request->program = (const char *)delivery->payload + PROC_START_WANTED_BYTES;
    request->cwd = request->program + request->fixed.program_bytes;
    request->args = request->cwd + request->fixed.cwd_bytes + request->fixed.cred_ref_bytes;
    return true;
}

static bool limits_ok(const proc_start_wanted *fixed) {
    if (fixed->wall_limit_ms == 0u || fixed->wall_limit_ms > PROC_WALL_LIMIT_MAX_MS) return false;
    return fixed->cred_ref_bytes == 0u;
}

static uint8_t request_check(const procd *driver, const procd_request *request, const procd_program **found) {
    if (request->program == NULL || !limits_ok(&request->fixed)) return PROC_REFUSED_BAD_ARGS;
    *found = procd_program_find(driver, request->program, request->fixed.program_bytes);
    if (*found == NULL) return PROC_REFUSED_NOT_ALLOWED;
    if (request->fixed.cwd_bytes > PROC_CWD_BYTES_MAX || !procd_path_ok(request->cwd, request->fixed.cwd_bytes)) {
        return PROC_REFUSED_BAD_CWD;
    }
    if (procd_run_of(driver, request->fixed.run_id) != NULL) return PROC_REFUSED_BAD_ARGS;
    return 0;
}

static void admit(procd_run *run, const procd_request *request) {
    run->run_id = request->fixed.run_id;
    run->starts = request->fixed.starts;
    run->request_seq = request->seq;
    run->wall_limit_ms = request->fixed.wall_limit_ms;
    run->cwd_len = request->fixed.cwd_bytes;
    memcpy(run->cwd, request->cwd, run->cwd_len);
    run->cwd[run->cwd_len] = '\0';
    run->state = PROCD_WAITING;
}

static void take_start(procd *driver, const evhost_delivery *delivery) {
    procd_request request;
    const procd_program *program = NULL;
    if (!request_read(delivery, &request)) {
        driver->counts.malformed++;
        return;
    }
    uint8_t reason = request_check(driver, &request, &program);
    procd_run *run = reason == 0u ? procd_free_run(driver) : NULL;
    if (reason == 0u && run == NULL) reason = PROC_REFUSED_AT_LIMIT;
    if (reason == 0u && !procd_build(driver, run, program, &request)) reason = PROC_REFUSED_BAD_ARGS;
    if (reason != 0u) {
        procd_refuse(driver, request.fixed.run_id, request.seq, reason);
        return;
    }
    admit(run, &request);
}

static void take_kill(procd *driver, const evhost_delivery *delivery) {
    proc_kill_wanted request;
    if (delivery->payload == NULL || delivery->head.len != PROC_KILL_WANTED_BYTES) {
        driver->counts.malformed++;
        return;
    }
    memcpy(&request, delivery->payload, sizeof request);
    procd_run *run = procd_run_find(driver, request.run_id);
    if (run == NULL || run->cause != PROCD_CAUSE_NONE) {
        driver->counts.kills_ignored++;
        return;
    }
    run->cause = PROCD_CAUSE_KILL;
    run->kill_seq = delivery->head.seq;
    run->kill_reason = request.reason;
    run->grace_ms = request.grace_ms;
}

static void take_again(procd *driver, const evhost_delivery *delivery) {
    uint64_t run_id = 0;
    if (delivery->payload == NULL || delivery->head.len < PROC_KILL_WANTED_BYTES) {
        driver->counts.malformed++;
        return;
    }
    memcpy(&run_id, delivery->payload + offsetof(proc_kill_wanted, run_id), sizeof run_id);
    proc_unknown record = {.run_id = run_id, .request_seq = delivery->head.seq,
                           .request_kind = delivery->head.kind, .reason = PROC_UNKNOWN_AGAIN};
    procd_emit(driver, driver->config.kinds.unknown, &record, PROC_UNKNOWN_BYTES);
}

bool procd_take(void *self, const evhost_delivery *delivery) {
    procd *driver = self;
    if (driver == NULL || !driver->ready || delivery == NULL) return false;
    const procd_kinds *kinds = &driver->config.kinds;
    bool ours = delivery->head.kind == kinds->start_wanted || delivery->head.kind == kinds->kill_wanted;
    if (delivery->system != kinds->system || !ours) return true;
    if (delivery->again) {
        take_again(driver, delivery);
    } else if (delivery->head.kind == kinds->start_wanted) {
        take_start(driver, delivery);
    } else {
        take_kill(driver, delivery);
    }
    return true;
}
