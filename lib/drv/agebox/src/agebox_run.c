#include <asm/fcntl.h>

#include "lib/drv/agebox/src/agebox_parts.h"

enum { AGEBOX_STOP_TURNS = 1000 };

static uint64_t agebox_now(const agebox *box) {
    return box->config.clock.ops->now_ms(box->config.clock.ctx);
}

static bool agebox_over(const agebox_job *job) {
    return job->ended && job->output_closed && job->noise_closed;
}

static agebox_rc agebox_launch(agebox *box, const agebox_job *job) {
    const pproc_sys_t *sys = box->config.sys;
    char *const empty_env[] = {NULL};
    int64_t folder = sys->open(box->config.sys_context, box->folder_path, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
    pproc_start_t start = {
        .program = box->program_path,
        .argv = job->words,
        .environment = empty_env,
        .limits = {0, AGEBOX_WAIT_MS, 0},
    };
    bool started = folder >= 0 && pproc_int32_of(folder, &start.cwd_fd) && pproc_start_with_input(&box->program, &start) == PPROC_OK;
    if (folder >= 0) {
        (void)sys->close(box->config.sys_context, folder);
    }
    return started ? AGEBOX_OK : AGEBOX_NOT_STARTED;
}

static void agebox_give(agebox *box, agebox_job *job) {
    size_t left = job->input.len - job->given;
    size_t count = 0;
    const char *base = job->input.ptr == NULL ? "" : job->input.ptr + job->given;
    pproc_piece_t piece = {base, left < AGEBOX_WORK_BYTES ? left : AGEBOX_WORK_BYTES};
    pproc_rc_t said = left == 0u ? PPROC_ERR : pproc_write(&box->program, piece, &count);
    if (said == PPROC_AGAIN) {
        return;
    }
    job->moved = true;
    job->given += count;
    if (said == PPROC_OK) {
        return;
    }
    (void)pproc_end_input(&box->program);
    job->input_closed = true;
}

static agebox_rc agebox_hear(agebox *box, agebox_job *job) {
    agebox_room *out = job->output;
    size_t room = out->cap - out->len;
    size_t count = 0;
    pproc_buffer_t buffer = {box->work, sizeof box->work};
    pproc_rc_t said;
    if (room > 0u) {
        buffer = (pproc_buffer_t){out->bytes + out->len, room};
    }
    said = pproc_read(&box->program, PPROC_STDOUT, buffer, &count);
    if (said == PPROC_AGAIN) return AGEBOX_OK;
    if (said != PPROC_OK) return AGEBOX_BROKEN;
    job->moved = true;
    job->output_closed = count == 0u;
    if (count > 0u && room == 0u) return AGEBOX_TOO_MUCH;
    out->len += count;
    return AGEBOX_OK;
}

static void agebox_drain_noise(agebox *box, agebox_job *job) {
    size_t count = 0;
    pproc_buffer_t buffer = {box->work, sizeof box->work};
    pproc_rc_t said = pproc_read(&box->program, PPROC_STDERR, buffer, &count);
    if (said == PPROC_AGAIN) {
        return;
    }
    job->moved = true;
    job->noise_closed = said != PPROC_OK || count == 0u;
}

static agebox_rc agebox_confirm(agebox *box, agebox_job *job) {
    pproc_rc_t polled = pproc_start_poll(&box->program);
    if (polled == PPROC_AGAIN) {
        return AGEBOX_OK;
    }
    if (polled != PPROC_OK) {
        return AGEBOX_NOT_STARTED;
    }
    job->started = true;
    job->moved = true;
    return AGEBOX_OK;
}

static agebox_rc agebox_step_io(agebox *box, agebox_job *job) {
    if (!job->input_closed) {
        agebox_give(box, job);
    }
    if (!job->output_closed) {
        agebox_rc code = agebox_hear(box, job);
        if (code != AGEBOX_OK) {
            return code;
        }
    }
    if (!job->noise_closed) {
        agebox_drain_noise(box, job);
    }
    return AGEBOX_OK;
}

static agebox_rc agebox_round(agebox *box, agebox_job *job) {
    agebox_rc code;
    if (!job->started) {
        code = agebox_confirm(box, job);
        if (code != AGEBOX_OK || !job->started) {
            return code;
        }
    }
    code = agebox_step_io(box, job);
    if (code != AGEBOX_OK) {
        return code;
    }
    if (!job->ended && pproc_poll_exit(&box->program, &job->exit) == PPROC_OK) {
        job->ended = true;
        job->moved = true;
    }
    return AGEBOX_OK;
}

static agebox_rc agebox_follow(agebox *box, agebox_job *job) {
    agebox_rc code = AGEBOX_OK;
    while (code == AGEBOX_OK && !agebox_over(job)) {
        job->moved = false;
        code = agebox_round(box, job);
        if (code != AGEBOX_OK || agebox_over(job)) {
            break;
        }
        if (agebox_now(box) - job->begun_ms >= AGEBOX_WAIT_MS) {
            return AGEBOX_TOO_LATE;
        }
        if (!job->moved) {
            box->config.pause(box->config.pause_context, AGEBOX_PAUSE_MS);
        }
    }
    return code;
}

static agebox_rc agebox_judge(const agebox_job *job) {
    if (job->exit.signal_number != 0) {
        return AGEBOX_BROKEN;
    }
    if (job->exit.status != 0) {
        return AGEBOX_REFUSED;
    }
    if (job->given != job->input.len) {
        return AGEBOX_BROKEN;
    }
    return AGEBOX_OK;
}

static bool agebox_reap(agebox *box, agebox_job *job) {
    uint64_t now_ms = agebox_now(box);
    (void)pproc_kill_step(&box->program, now_ms, 0);
    (void)pproc_kill_step(&box->program, now_ms, 0);
    for (uint32_t turn = 0; turn < AGEBOX_STOP_TURNS; turn++) {
        if (pproc_poll_exit(&box->program, &job->exit) == PPROC_OK) {
            return true;
        }
        box->config.pause(box->config.pause_context, AGEBOX_PAUSE_MS);
    }
    return false;
}

agebox_rc agebox_run(agebox *box, agebox_job *job) {
    agebox_rc code;
    job->begun_ms = agebox_now(box);
    code = agebox_launch(box, job);
    if (code == AGEBOX_OK) {
        code = agebox_follow(box, job);
    }
    if (code == AGEBOX_OK) {
        code = agebox_judge(job);
    }
    if (pproc_pid(&box->program) < 0) {
        return code;
    }
    if (code != AGEBOX_OK && !agebox_reap(box, job)) {
        box->ready = false;
        return code;
    }
    (void)pproc_close(&box->program);
    return code;
}
