#include <asm/fcntl.h>
#include <poll.h>
#include <string.h>

#include "tools/landfit/src/landfit_internal.h"

enum { LANDFIT_SAID_DROP = 256, LANDFIT_SIGNAL_BASE = 128 };

static bool copy_cstr(char *dest, size_t cap, const char *source) {
    size_t length = strlen(source);
    if (length == 0u || length >= cap) return false;
    memcpy(dest, source, length + 1u);
    return true;
}

bool landfit_git_init(landfit_git_state *state, const landfit_options *options, const char *repository) {
    memset(state, 0, sizeof *state);
    if (options == NULL || repository == NULL || options->git_program == NULL) return false;
    if (!copy_cstr(state->program, sizeof state->program, options->git_program) ||
        !copy_cstr(state->home, sizeof state->home, repository)) {
        return false;
    }
    state->made_table = options->made_table;
    state->guard_program = options->guard_program;
    gitrun_setup setup = {
        .program = state->program, .home = state->home,
        .output = state->join_buf, .output_bytes = sizeof state->join_buf, .time_ms = GITRUN_TIME_MS,
    };
    return gitrun_open(&state->handle, &setup) && posix_clock_init_real(&state->clock) &&
           pproc_init_real(&state->process);
}

static uint64_t git_now_ms(landfit_git_state *state) {
    ports_clock_t clock = posix_clock_port(&state->clock);
    return clock.ops->now_ms(clock.ctx);
}

void landfit_git_word(landfit_git_state *state, bool is_env, const char *first, const char *second) {
    size_t len_first = strlen(first);
    size_t len_second = strlen(second);
    size_t room = sizeof state->text - state->text_used;
    uint32_t *count = is_env ? &state->environment_count : &state->argument_count;
    char **list = is_env ? state->environment : state->arguments;
    if (*count >= GITRUN_WORDS - 1u || len_first >= room || len_second >= room - len_first) {
        state->words_fit = false;
        return;
    }
    char *start = state->text + state->text_used;
    memcpy(start, first, len_first);
    memcpy(start + len_first, second, len_second);
    start[len_first + len_second] = '\0';
    state->text_used += len_first + len_second + 1u;
    list[*count] = start;
    *count += 1u;
    list[*count] = NULL;
}

void landfit_git_reset(landfit_git_state *state) {
    state->argument_count = 0u;
    state->environment_count = 0u;
    state->arguments[0] = NULL;
    state->environment[0] = NULL;
    state->text_used = 0u;
    state->words_fit = true;
    state->code = 0;
    state->output_used = 0u;
    state->said_used = 0u;
    state->said[0] = '\0';
    state->input = (core_str_t){NULL, 0u};
}

static void add_safe_env(landfit_git_state *state) {
    static const char *const env_rows[] = {
        "PATH=/usr/bin:/bin", "LC_ALL=C", "HOME=/nonexistent", "GIT_CONFIG_NOSYSTEM=1",
        "GIT_CONFIG_GLOBAL=/dev/null", "GIT_TERMINAL_PROMPT=0", "GIT_NO_REPLACE_OBJECTS=1",
        "GIT_NO_LAZY_FETCH=1", "GIT_OPTIONAL_LOCKS=0", "GIT_ATTR_NOSYSTEM=1",
        "GIT_ATTR_SOURCE=4b825dc642cb6eb9a060e54bf8d69288fbee4904",
    };
    landfit_git_word(state, true, "GIT_DIR=", state->home);
    for (size_t index = 0u; index < sizeof env_rows / sizeof env_rows[0]; index++) {
        landfit_git_word(state, true, env_rows[index], "");
    }
}

void landfit_git_begin(landfit_git_state *state) {
    static const char *const settings[] = {
        "core.hooksPath=/dev/null", "core.fsmonitor=false", "core.attributesFile=/dev/null",
        "core.autocrlf=false", "core.eol=lf", "i18n.commitEncoding=UTF-8",
    };
    landfit_git_reset(state);
    landfit_git_word(state, false, state->program, "");
    for (size_t index = 0u; index < sizeof settings / sizeof settings[0]; index++) {
        landfit_git_word(state, false, "-c", "");
        landfit_git_word(state, false, settings[index], "");
    }
    add_safe_env(state);
}

static void pump_input(landfit_git_state *state) {
    while (state->input.len > 0u) {
        size_t written = 0u;
        pproc_piece_t piece = {state->input.ptr, state->input.len};
        pproc_rc_t status = pproc_write(&state->process, piece, &written);
        if (status == PPROC_AGAIN) break;
        if (status != PPROC_OK) {
            state->input.len = 0u;
            break;
        }
        state->input.ptr += written;
        state->input.len -= written;
        if (state->input.len == 0u) (void)pproc_end_input(&state->process);
    }
}

static bool pump_output(landfit_git_state *state, char *output, size_t cap) {
    for (;;) {
        size_t room = cap - state->output_used;
        char spare = 0;
        size_t got = 0u;
        pproc_buffer_t buffer = room > 0u ? (pproc_buffer_t){output + state->output_used, room}
                                          : (pproc_buffer_t){&spare, 1u};
        if (pproc_read(&state->process, PPROC_STDOUT, buffer, &got) != PPROC_OK || got == 0u) break;
        if (room == 0u) return false;
        state->output_used += got;
    }
    char drop[LANDFIT_SAID_DROP];
    size_t got = 0u;
    (void)pproc_read(&state->process, PPROC_STDERR, (pproc_buffer_t){drop, sizeof drop}, &got);
    return true;
}

static bool end_process(landfit_git_state *state, uint64_t now) {
    (void)pproc_kill_step(&state->process, now, 0u);
    (void)pproc_kill_step(&state->process, now, 0u);
    pproc_exit_t ended;
    uint64_t limit = now + GITRUN_END_MS;
    while (pproc_poll_exit(&state->process, &ended) == PPROC_AGAIN && git_now_ms(state) < limit) {
        (void)poll(NULL, 0, 1);
    }
    (void)pproc_close(&state->process);
    return false;
}

static bool poll_started(landfit_git_state *state, uint64_t deadline) {
    while (pproc_start_poll(&state->process) == PPROC_AGAIN) {
        if (git_now_ms(state) >= deadline) return end_process(state, git_now_ms(state));
        (void)poll(NULL, 0, 1);
    }
    return true;
}

static bool wait_child(landfit_git_state *state, char *output, size_t cap, uint64_t deadline) {
    if (!poll_started(state, deadline)) return false;
    pproc_exit_t ended;
    for (;;) {
        pproc_rc_t left = pproc_poll_exit(&state->process, &ended);
        pump_input(state);
        if (!pump_output(state, output, cap) || git_now_ms(state) >= deadline) {
            return end_process(state, git_now_ms(state));
        }
        if (left == PPROC_OK) {
            (void)pproc_close(&state->process);
            state->code = ended.signal_number != 0 ? LANDFIT_SIGNAL_BASE + ended.signal_number : ended.status;
            return true;
        }
        if (left != PPROC_AGAIN) return end_process(state, git_now_ms(state));
        (void)poll(NULL, 0, 1);
    }
}

bool landfit_git_exec(landfit_git_state *state, char *output, size_t cap) {
    if (!state->words_fit) return false;
    int64_t folder = pproc_sys_libc.open(NULL, state->home, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
    int32_t cwd_fd = -1;
    if (folder < 0 || !pproc_int32_of(folder, &cwd_fd)) {
        if (folder >= 0) (void)pproc_sys_libc.close(NULL, folder);
        return false;
    }
    pproc_start_t start = {
        .program = state->arguments[0], .argv = state->arguments, .environment = state->environment,
        .cwd_fd = cwd_fd, .limits = {0u, 0u, 0u},
    };
    pproc_rc_t code = state->input.len > 0u ? pproc_start_with_input(&state->process, &start)
                                            : pproc_start(&state->process, &start);
    (void)pproc_sys_libc.close(NULL, cwd_fd);
    return code == PPROC_OK && wait_child(state, output, cap, git_now_ms(state) + GITRUN_TIME_MS);
}

bool landfit_parse_id_line(const char *buffer, size_t len, gitrun_id *out_id) {
    if (len != GITRUN_ID_BYTES + 1u || buffer[GITRUN_ID_BYTES] != '\n') return false;
    return gitrun_id_from((core_str_t){buffer, GITRUN_ID_BYTES}, out_id);
}

static landfit_git_status op_tree_of(void *context, const gitrun_id *object, gitrun_id *tree) {
    landfit_git_state *state = context;
    gitrun_result result = gitrun_tree_of(&state->handle, object, tree);
    if (result == GITRUN_OK) return LANDFIT_GIT_OK;
    return (result == GITRUN_SAID_NO && gitrun_code(&state->handle) == 1) ? LANDFIT_GIT_MISSING : LANDFIT_GIT_ERROR;
}

static landfit_git_status op_read_commit(void *context, const gitrun_id *commit, landfit_commit_info *info) {
    landfit_git_state *state = context;
    landfit_git_begin(state);
    landfit_git_word(state, false, "cat-file", "");
    landfit_git_word(state, false, "commit", "");
    landfit_git_word(state, false, commit->hex, "");
    if (!landfit_git_exec(state, state->commit_buf, sizeof state->commit_buf)) return LANDFIT_GIT_ERROR;
    if (state->code != 0) return LANDFIT_GIT_MISSING;
    return landfit_parse_commit((core_str_t){state->commit_buf, state->output_used}, info)
               ? LANDFIT_GIT_OK
               : LANDFIT_GIT_ERROR;
}

static landfit_git_status op_merge_base(void *context, const gitrun_id *first, const gitrun_id *second,
                                        gitrun_id *base) {
    landfit_git_state *state = context;
    landfit_git_begin(state);
    landfit_git_word(state, false, "merge-base", "");
    landfit_git_word(state, false, first->hex, "");
    landfit_git_word(state, false, second->hex, "");
    if (!landfit_git_exec(state, state->work_buf, sizeof state->work_buf) || state->code != 0) return LANDFIT_GIT_ERROR;
    return landfit_parse_id_line(state->work_buf, state->output_used, base) ? LANDFIT_GIT_OK : LANDFIT_GIT_ERROR;
}

static landfit_git_status op_join(void *context, const gitrun_join_order *order, gitrun_joined *joined) {
    landfit_git_state *state = context;
    gitrun_result result = gitrun_join(&state->handle, order, joined);
    if (result == GITRUN_OK) return LANDFIT_GIT_OK;
    return result == GITRUN_CONFLICT ? LANDFIT_GIT_CONFLICT : LANDFIT_GIT_ERROR;
}

landfit_git_status landfit_op_diff_paths(void *context, const gitrun_id *from, const gitrun_id *into,
                                         core_str_t *paths) {
    landfit_git_state *state = context;
    landfit_git_begin(state);
    landfit_git_word(state, false, "diff-tree", "");
    landfit_git_word(state, false, "-r", "");
    landfit_git_word(state, false, "-z", "");
    landfit_git_word(state, false, "--name-only", "");
    landfit_git_word(state, false, "--no-commit-id", "");
    landfit_git_word(state, false, "--no-renames", "");
    landfit_git_word(state, false, "--ignore-submodules=none", "");
    landfit_git_word(state, false, from->hex, "");
    landfit_git_word(state, false, into->hex, "");
    if (!landfit_git_exec(state, state->diff_buf, sizeof state->diff_buf) || state->code != 0) return LANDFIT_GIT_ERROR;
    *paths = (core_str_t){state->diff_buf, state->output_used};
    return LANDFIT_GIT_OK;
}

static landfit_git_status op_list_tree(void *context, const gitrun_id *tree, core_str_t *listing) {
    landfit_git_state *state = context;
    landfit_git_begin(state);
    landfit_git_word(state, false, "ls-tree", "");
    landfit_git_word(state, false, "-r", "");
    landfit_git_word(state, false, "-z", "");
    landfit_git_word(state, false, "-l", "");
    landfit_git_word(state, false, tree->hex, "");
    if (!landfit_git_exec(state, state->list_buf, sizeof state->list_buf) || state->code != 0) return LANDFIT_GIT_ERROR;
    *listing = (core_str_t){state->list_buf, state->output_used};
    return LANDFIT_GIT_OK;
}

static landfit_git_status op_read_blob(void *context, const gitrun_id *object, core_str_t *bytes) {
    landfit_git_state *state = context;
    landfit_git_begin(state);
    landfit_git_word(state, false, "cat-file", "");
    landfit_git_word(state, false, "blob", "");
    landfit_git_word(state, false, object->hex, "");
    if (!landfit_git_exec(state, state->blob_buf, sizeof state->blob_buf) || state->code != 0) return LANDFIT_GIT_ERROR;
    *bytes = (core_str_t){state->blob_buf, state->output_used};
    return LANDFIT_GIT_OK;
}

static landfit_git_status op_make_commit(void *context, const gitrun_commit_order *order, gitrun_id *commit) {
    landfit_git_state *state = context;
    return gitrun_commit(&state->handle, order, commit) == GITRUN_OK ? LANDFIT_GIT_OK : LANDFIT_GIT_ERROR;
}

static const landfit_git_ops landfit_real_ops = {
    .tree_of = op_tree_of,
    .read_commit = op_read_commit,
    .merge_base = op_merge_base,
    .join = op_join,
    .diff_paths = landfit_op_diff_paths,
    .list_tree = op_list_tree,
    .read_blob = op_read_blob,
    .make_commit = op_make_commit,
    .replace_made = landfit_op_replace_made,
    .run_guard = landfit_op_run_guard,
};

const landfit_git_ops *landfit_git_table(void) {
    return &landfit_real_ops;
}
