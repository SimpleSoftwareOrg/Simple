#include <asm/fcntl.h>
#include <errno.h>
#include <poll.h>
#include <string.h>

#include "lib/io/gitrun/src/gitrun_parts.h"

enum { GITRUN_SAID_PIECES = 64, GITRUN_SAID_DROP = 256, GITRUN_SIGNAL_BASE = 128 };

static uint64_t now_of(gitrun *git) {
    ports_clock_t clock = posix_clock_port(&git->clock);
    return clock.ops->now_ms(clock.ctx);
}

static uint64_t deadline_after(gitrun *git, uint64_t span_ms) {
    uint64_t now = now_of(git);
    return now > UINT64_MAX - span_ms ? UINT64_MAX : now + span_ms;
}

static bool setup_ok(const gitrun_setup *setup) {
    if (setup == NULL || !gitrun_path_ok(setup->program) || !gitrun_path_ok(setup->home)) {
        return false;
    }
    if (setup->output == NULL || setup->output_bytes < 1u || setup->output_bytes > GITRUN_OUTPUT_BYTES) {
        return false;
    }
    return setup->time_ms >= 1u && setup->time_ms <= GITRUN_TIME_MS;
}

bool gitrun_open(gitrun *git, const gitrun_setup *setup) {
    if (git == NULL) {
        return false;
    }
    memset(git, 0, sizeof *git);
    if (!setup_ok(setup)) {
        return false;
    }
    git->setup = *setup;
    git->ready = posix_clock_init_real(&git->clock) && pproc_init_real(&git->process);
    return git->ready;
}

gitrun_result gitrun_refuse(gitrun *git) {
    if (git != NULL) {
        git->code = 0;
        git->output_used = 0u;
        git->said_used = 0u;
        git->said[0] = '\0';
    }
    return GITRUN_REFUSED;
}

int32_t gitrun_code(const gitrun *git) {
    return git == NULL ? 0 : git->code;
}

core_str_t gitrun_said(const gitrun *git) {
    if (git == NULL) {
        return (core_str_t){NULL, 0u};
    }
    return (core_str_t){git->said, git->said_used};
}

bool gitrun_answer_id(const gitrun *git, gitrun_id *out_id) {
    if (git->output_used != GITRUN_ID_BYTES + 1u || git->setup.output[GITRUN_ID_BYTES] != '\n') {
        return false;
    }
    return gitrun_id_from((core_str_t){git->setup.output, GITRUN_ID_BYTES}, out_id);
}

static bool reap(gitrun *git) {
    uint64_t limit = deadline_after(git, GITRUN_END_MS);
    pproc_exit_t ended;
    pproc_kill_now(&git->process, now_of(git));
    while (now_of(git) < limit) {
        pproc_rc_t left = pproc_poll_exit(&git->process, &ended);
        if (left != PPROC_AGAIN) {
            return left == PPROC_OK;
        }
        (void)poll(NULL, 0, 1);
    }
    return false;
}

static gitrun_result end_now(gitrun *git, gitrun_result result) {
    if (!reap(git)) {
        git->ready = false;
        return result;
    }
    pproc_drop(&git->process);
    return result;
}

static void give_input(gitrun *git) {
    while (git->input.len > 0u) {
        size_t written = 0u;
        pproc_piece_t piece = {git->input.ptr, git->input.len};
        pproc_rc_t status = pproc_write(&git->process, piece, &written);
        if (status == PPROC_AGAIN) {
            return;
        }
        if (status != PPROC_OK) {
            git->input.len = 0u;
            return;
        }
        git->input.ptr += written;
        git->input.len -= written;
        if (git->input.len == 0u) {
            pproc_drop_input(&git->process);
        }
    }
}

static bool take_output(gitrun *git) {
    for (;;) {
        size_t room = git->setup.output_bytes - git->output_used;
        char spare = 0;
        size_t got = 0u;
        pproc_buffer_t buffer = room > 0u ? (pproc_buffer_t){git->setup.output + git->output_used, room}
                                          : (pproc_buffer_t){&spare, 1u};
        if (pproc_read(&git->process, PPROC_STDOUT, buffer, &got) != PPROC_OK || got == 0u) {
            return true;
        }
        if (room == 0u) {
            return false;
        }
        git->output_used += got;
    }
}

static void take_said(gitrun *git) {
    char drop[GITRUN_SAID_DROP];
    for (uint32_t piece = 0u; piece < GITRUN_SAID_PIECES; piece++) {
        size_t room = GITRUN_SAID_BYTES - git->said_used;
        size_t ask = room > sizeof drop ? sizeof drop : room;
        size_t got = 0u;
        pproc_buffer_t buffer = room > 0u ? (pproc_buffer_t){git->said + git->said_used, ask}
                                          : (pproc_buffer_t){drop, sizeof drop};
        if (pproc_read(&git->process, PPROC_STDERR, buffer, &got) != PPROC_OK || got == 0u) {
            return;
        }
        if (room > 0u) {
            git->said_used += got;
        }
    }
}

static gitrun_result judge(gitrun *git, const pproc_exit_t *ended) {
    static const char missing[] = "fatal: not a git repository";
    pproc_drop(&git->process);
    git->code = ended->signal_number != 0 ? GITRUN_SIGNAL_BASE + ended->signal_number : ended->status;
    if (git->code == 0) {
        return GITRUN_OK;
    }
    if (core_str_starts_with(gitrun_said(git), core_str_from_cstr(missing))) {
        return GITRUN_NOT_A_REPOSITORY;
    }
    return GITRUN_SAID_NO;
}

static gitrun_result follow_wait(gitrun *git, pproc_rc_t left, const pproc_exit_t *ended, uint64_t until_ms) {
    if (left == PPROC_OK) {
        return judge(git, ended);
    }
    if (left != PPROC_AGAIN) {
        return end_now(git, GITRUN_COULD_NOT_START);
    }
    if (now_of(git) >= until_ms) {
        return end_now(git, GITRUN_TOO_LATE);
    }
    (void)poll(NULL, 0, 1);
    return GITRUN_OK;
}

static gitrun_result follow(gitrun *git, uint64_t until_ms) {
    pproc_exit_t ended;
    for (;;) {
        pproc_rc_t left = pproc_poll_exit(&git->process, &ended);
        give_input(git);
        if (!take_output(git)) {
            return end_now(git, GITRUN_TOO_MUCH_OUTPUT);
        }
        take_said(git);
        gitrun_result step = follow_wait(git, left, &ended, until_ms);
        if (left != PPROC_AGAIN || step != GITRUN_OK) {
            return step;
        }
    }
}

static gitrun_result confirm(gitrun *git, uint64_t until_ms) {
    for (;;) {
        pproc_rc_t status = pproc_start_poll(&git->process);
        if (status == PPROC_OK) {
            return GITRUN_OK;
        }
        if (status != PPROC_AGAIN) {
            return GITRUN_COULD_NOT_START;
        }
        if (now_of(git) >= until_ms) {
            return end_now(git, GITRUN_TOO_LATE);
        }
        (void)poll(NULL, 0, 1);
    }
}

static gitrun_result open_home(gitrun *git, int32_t *cwd_fd) {
    int64_t folder = pproc_sys_libc.open(NULL, git->setup.home, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
    if (folder == -ENOENT || folder == -ENOTDIR) {
        return GITRUN_NOT_A_REPOSITORY;
    }
    if (folder < 0) {
        return GITRUN_COULD_NOT_START;
    }
    if (!pproc_int32_of(folder, cwd_fd)) {
        (void)pproc_sys_libc.close(NULL, folder);
        return GITRUN_COULD_NOT_START;
    }
    return GITRUN_OK;
}

static gitrun_result start_child(gitrun *git, int32_t cwd_fd) {
    pproc_start_t start = {
        .program = git->setup.program,
        .argv = git->arguments.words,
        .environment = git->environment.words,
        .cwd_fd = cwd_fd,
        .limits = {0u, 0u, 0u},
    };
    pproc_rc_t status = git->input.len > 0u ? pproc_start_with_input(&git->process, &start)
                                            : pproc_start(&git->process, &start);
    (void)pproc_sys_libc.close(NULL, cwd_fd);
    return status == PPROC_OK ? GITRUN_OK : GITRUN_COULD_NOT_START;
}

gitrun_result gitrun_run(gitrun *git) {
    if (!git->ready || !git->words_fit) {
        return gitrun_refuse(git);
    }
    uint64_t until_ms = deadline_after(git, git->setup.time_ms);
    int32_t cwd_fd = -1;
    gitrun_result result = open_home(git, &cwd_fd);
    if (result != GITRUN_OK) {
        return result;
    }
    result = start_child(git, cwd_fd);
    if (result != GITRUN_OK) {
        return result;
    }
    result = confirm(git, until_ms);
    return result == GITRUN_OK ? follow(git, until_ms) : result;
}
