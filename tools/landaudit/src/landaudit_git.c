#include "tools/landaudit/src/landaudit_internal.h"

#include <asm/fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>

enum { LANDAUDIT_SAID_DROP = 256, LANDAUDIT_SIGNAL_BASE = 128, LANDAUDIT_GIT_FATAL = 128 };

static bool copy_cstr(char *dest, size_t cap, const char *source) {
    if (source == NULL) return false;
    return landaudit_copy_text(dest, cap, core_str_from_cstr(source));
}

static void fail_why(landaudit_git *git, const char *message) {
    (void)snprintf(git->why, sizeof git->why, "%s", message);
}

bool landaudit_git_open(landaudit_git *git, const char *program, const char *repository) {
    memset(git, 0, sizeof *git);
    if (!copy_cstr(git->program, sizeof git->program, program) ||
        !copy_cstr(git->home, sizeof git->home, repository)) {
        return false;
    }
    gitrun_setup setup = {
        .program = git->program,
        .home = git->home,
        .output = git->list_buf,
        .output_bytes = sizeof git->list_buf,
        .time_ms = GITRUN_TIME_MS,
    };
    return gitrun_open(&git->handle, &setup) && posix_clock_init_real(&git->clock) && pproc_init_real(&git->process);
}

static uint64_t git_now_ms(landaudit_git *git) {
    ports_clock_t clock = posix_clock_port(&git->clock);
    return clock.ops->now_ms(clock.ctx);
}

static void add_word(landaudit_git *git, bool is_env, const char *first, const char *second) {
    size_t len_first = strlen(first);
    size_t len_second = strlen(second);
    size_t room = sizeof git->text - git->text_used;
    uint32_t *count = is_env ? &git->environment_count : &git->argument_count;
    char **list = is_env ? git->environment : git->arguments;
    if (*count >= GITRUN_WORDS - 1u || len_first >= room || len_second >= room - len_first) {
        git->words_fit = false;
        return;
    }
    char *start = git->text + git->text_used;
    memcpy(start, first, len_first);
    memcpy(start + len_first, second, len_second);
    start[len_first + len_second] = '\0';
    git->text_used += len_first + len_second + 1u;
    list[*count] = start;
    *count += 1u;
    list[*count] = NULL;
}

static void add_git_settings(landaudit_git *git) {
    static const char *const settings[] = {
        "core.hooksPath=/dev/null", "core.fsmonitor=false", "core.attributesFile=/dev/null", "core.autocrlf=false",
        "core.eol=lf", "i18n.commitEncoding=UTF-8"};
    static const char *const env_rows[] = {
        "PATH=/usr/bin:/bin", "LC_ALL=C", "HOME=/nonexistent", "GIT_CONFIG_NOSYSTEM=1",
        "GIT_CONFIG_GLOBAL=/dev/null", "GIT_TERMINAL_PROMPT=0", "GIT_NO_REPLACE_OBJECTS=1",
        "GIT_NO_LAZY_FETCH=1", "GIT_OPTIONAL_LOCKS=0", "GIT_ATTR_NOSYSTEM=1",
        "GIT_ATTR_SOURCE=4b825dc642cb6eb9a060e54bf8d69288fbee4904"};
    add_word(git, false, git->program, "");
    for (size_t index = 0u; index < sizeof settings / sizeof settings[0]; index++) {
        add_word(git, false, "-c", "");
        add_word(git, false, settings[index], "");
    }
    add_word(git, true, "GIT_DIR=", git->home);
    for (size_t index = 0u; index < sizeof env_rows / sizeof env_rows[0]; index++) {
        add_word(git, true, env_rows[index], "");
    }
}

static void begin_git(landaudit_git *git) {
    git->argument_count = 0u;
    git->environment_count = 0u;
    git->arguments[0] = NULL;
    git->environment[0] = NULL;
    git->text_used = 0u;
    git->words_fit = true;
    git->code = 0;
    git->output_used = 0u;
    add_git_settings(git);
}

static bool pump_output(landaudit_git *git, char *output, size_t cap) {
    for (;;) {
        size_t room = cap - git->output_used;
        char spare = 0;
        size_t got = 0u;
        pproc_buffer_t buffer =
            room > 0u ? (pproc_buffer_t){output + git->output_used, room} : (pproc_buffer_t){&spare, 1u};
        if (pproc_read(&git->process, PPROC_STDOUT, buffer, &got) != PPROC_OK || got == 0u) break;
        if (room == 0u) return false;
        git->output_used += got;
    }
    char drop[LANDAUDIT_SAID_DROP];
    size_t got = 0u;
    (void)pproc_read(&git->process, PPROC_STDERR, (pproc_buffer_t){drop, sizeof drop}, &got);
    return true;
}

static bool end_process(landaudit_git *git, uint64_t now) {
    (void)pproc_kill_step(&git->process, now, 0u);
    (void)pproc_kill_step(&git->process, now, 0u);
    pproc_exit_t ended;
    uint64_t limit = now + GITRUN_END_MS;
    while (pproc_poll_exit(&git->process, &ended) == PPROC_AGAIN && git_now_ms(git) < limit) {
        (void)poll(NULL, 0, 1);
    }
    (void)pproc_close(&git->process);
    return false;
}

static bool poll_start(landaudit_git *git, uint64_t deadline) {
    while (pproc_start_poll(&git->process) == PPROC_AGAIN) {
        if (git_now_ms(git) >= deadline) return end_process(git, git_now_ms(git));
        (void)poll(NULL, 0, 1);
    }
    return true;
}

static bool wait_child(landaudit_git *git, char *output, size_t cap) {
    uint64_t deadline = git_now_ms(git) + GITRUN_TIME_MS;
    if (!poll_start(git, deadline)) return false;
    pproc_exit_t ended;
    for (;;) {
        pproc_rc_t left = pproc_poll_exit(&git->process, &ended);
        if (!pump_output(git, output, cap) || git_now_ms(git) >= deadline) {
            return end_process(git, git_now_ms(git));
        }
        if (left == PPROC_OK) {
            (void)pproc_close(&git->process);
            git->code = ended.signal_number != 0 ? LANDAUDIT_SIGNAL_BASE + ended.signal_number : ended.status;
            return true;
        }
        if (left != PPROC_AGAIN) return end_process(git, git_now_ms(git));
        (void)poll(NULL, 0, 1);
    }
}

static bool exec_git(landaudit_git *git, char *output, size_t cap) {
    if (!git->words_fit) return false;
    int64_t folder = pproc_sys_libc.open(NULL, git->home, O_RDONLY | O_DIRECTORY | O_CLOEXEC, 0);
    int32_t cwd_fd = -1;
    if (folder < 0 || !pproc_int32_of(folder, &cwd_fd)) {
        if (folder >= 0) (void)pproc_sys_libc.close(NULL, folder);
        return false;
    }
    pproc_start_t start = {
        .program = git->arguments[0], .argv = git->arguments, .environment = git->environment,
        .cwd_fd = cwd_fd, .limits = {0u, 0u, 0u}};
    pproc_rc_t code = pproc_start(&git->process, &start);
    (void)pproc_sys_libc.close(NULL, cwd_fd);
    return code == PPROC_OK && wait_child(git, output, cap);
}

static bool build_branch_ref(landaudit_git *git, core_str_t branch) {
    if (core_str_starts_with(branch, core_str_from_cstr("refs/"))) {
        return landaudit_copy_text(git->ref_buf, sizeof git->ref_buf, branch);
    }
    static const char prefix[] = "refs/heads/";
    size_t prefix_len = sizeof prefix - 1u;
    if (branch.len == 0u || branch.len >= sizeof git->ref_buf - prefix_len) {
        return false;
    }
    memcpy(git->ref_buf, prefix, prefix_len);
    memcpy(git->ref_buf + prefix_len, branch.ptr, branch.len);
    git->ref_buf[prefix_len + branch.len] = '\0';
    return true;
}

static bool resolve_branch(landaudit_git *git, core_str_t branch, gitrun_id *out_id) {
    if (!build_branch_ref(git, branch)) {
        fail_why(git, "branch name too long");
        return false;
    }
    if (gitrun_id_of(&git->handle, core_str_from_cstr(git->ref_buf), out_id) != GITRUN_OK) {
        fail_why(git, "cannot resolve branch");
        return false;
    }
    return true;
}

static bool check_ancestor(landaudit_git *git, const gitrun_id *from_id, const gitrun_id *tip_id) {
    bool is_before = false;
    gitrun_result res = gitrun_is_before(&git->handle, from_id, tip_id, &is_before);
    if (res != GITRUN_OK) {
        fail_why(git, "cannot compare the from commit with the branch");
        return false;
    }
    if (!is_before) {
        fail_why(git, "from commit is not an ancestor of branch");
        return false;
    }
    return true;
}

static bool fetch_commit_text(landaudit_git *git, const char *hex_buf) {
    begin_git(git);
    add_word(git, false, "cat-file", "");
    add_word(git, false, "commit", "");
    add_word(git, false, hex_buf, "");
    if (!exec_git(git, git->commit_buf, sizeof git->commit_buf) || git->code != 0) {
        fail_why(git, "cannot read commit object");
        return false;
    }
    return true;
}

static bool read_one_commit(landaudit_git *git, landaudit_state *state, core_str_t commit_hex) {
    char hex_buf[LANDAUDIT_HEX_ID + 1];
    if (!landaudit_is_hex(commit_hex, LANDAUDIT_HEX_ID) ||
        !landaudit_copy_text(hex_buf, sizeof hex_buf, commit_hex)) {
        fail_why(git, "invalid commit id from rev-list");
        return false;
    }
    if (state->commit_count >= LANDAUDIT_COMMITS_MOST) {
        fail_why(git, "too many commits in range");
        return false;
    }
    if (!fetch_commit_text(git, hex_buf)) return false;
    landaudit_commit_input input = {{git->commit_buf, git->output_used}, hex_buf, &state->scratch_mark};
    if (!landaudit_parse_commit(&input, &state->commits[state->commit_count])) {
        fail_why(git, "cannot parse commit object");
        return false;
    }
    state->commit_count += 1u;
    return true;
}

static bool run_rev_list(landaudit_git *git, const gitrun_id *from_id, const gitrun_id *tip_id) {
    (void)snprintf(git->range_buf, sizeof git->range_buf, "%s..%s", from_id->hex, tip_id->hex);
    begin_git(git);
    add_word(git, false, "rev-list", "");
    add_word(git, false, "--reverse", "");
    add_word(git, false, "--topo-order", "");
    add_word(git, false, git->range_buf, "");
    if (!exec_git(git, git->list_buf, sizeof git->list_buf) || git->code != 0) {
        fail_why(git, "git rev-list failed");
        return false;
    }
    return true;
}

bool landaudit_git_load(landaudit_git *git, landaudit_state *state, core_str_t branch, core_str_t from_hex) {
    gitrun_id tip_id;
    gitrun_id from_id;
    if (!gitrun_id_from(from_hex, &from_id)) {
        fail_why(git, "invalid from commit id");
        return false;
    }
    if (!resolve_branch(git, branch, &tip_id) || !check_ancestor(git, &from_id, &tip_id)) return false;
    if (!run_rev_list(git, &from_id, &tip_id)) return false;
    core_str_t rest = {git->list_buf, git->output_used};
    core_str_t line = {NULL, 0u};
    while (rest.len > 0u) {
        if (!core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
            fail_why(git, "rev-list output cut off");
            return false;
        }
        if (!read_one_commit(git, state, line)) return false;
    }
    return true;
}

static bool is_in_range(const landaudit_state *state, const char *commit_hex) {
    for (uint32_t index = 0u; index < state->commit_count; index++) {
        if (strcmp(state->commits[index].commit, commit_hex) == 0) return true;
    }
    return false;
}

static bool missing_commit(const gitrun *handle, gitrun_result result, const gitrun_id *rec_id) {
    static const char prefix[] = "fatal: Not a valid commit name ";
    char expected[sizeof prefix + GITRUN_ID_BYTES + 1u];
    int len;
    if (result != GITRUN_SAID_NO || gitrun_code(handle) != LANDAUDIT_GIT_FATAL) return false;
    len = snprintf(expected, sizeof expected, "%s%s\n", prefix, rec_id->hex);
    if (len <= 0 || (size_t)len >= sizeof expected) return false;
    return core_str_eq(gitrun_said(handle), (core_str_t){expected, (size_t)len});
}

static bool drop_one_record(landaudit_git *git, landaudit_record *rec, const gitrun_id *from_id) {
    gitrun_id rec_id;
    gitrun_result result;
    if (!gitrun_id_from(core_str_from_cstr(rec->commit), &rec_id)) return false;
    result = gitrun_is_before(&git->handle, &rec_id, from_id, &rec->contained);
    if (missing_commit(&git->handle, result, &rec_id)) {
        rec->contained = false;
        return true;
    }
    if (result == GITRUN_OK) return true;
    fail_why(git, "cannot compare a recorded commit with the from commit");
    return false;
}

bool landaudit_git_drop_contained(landaudit_git *git, landaudit_state *state, core_str_t from_hex) {
    gitrun_id from_id;
    if (!gitrun_id_from(from_hex, &from_id)) return false;
    for (uint32_t index = 0u; index < state->record_count; index++) {
        landaudit_record *rec = &state->records[index];
        if (!is_in_range(state, rec->commit) && !drop_one_record(git, rec, &from_id)) return false;
    }
    landaudit_drop_contained(state);
    return true;
}
