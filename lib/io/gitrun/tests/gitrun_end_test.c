#include <poll.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/gitrun/tests/gitrun_kit.h"

static gitrun_kit end_kit;
static gitrun end_git;
static char large_message[GITRUN_MESSAGE_BYTES];
static char end_path_slot[GITRUN_KIT_PATH];
static char end_pid_buf[64];
static char end_stat_buf[256];
static posix_clock_t end_clock;

static uint64_t monotonic_now_ms(posix_clock_t *clock) {
    ports_clock_t port = posix_clock_port(clock);
    return port.ops->now_ms(port.ctx);
}

static bool stat_is_zombie(const char *stat_path) {
    size_t got = gitrun_kit_read_file(stat_path, end_stat_buf, sizeof end_stat_buf - 1u);
    if (got == 0u) {
        return true;
    }
    end_stat_buf[got] = '\0';
    const char *close_paren = strrchr(end_stat_buf, ')');
    return close_paren != NULL && close_paren[1] == ' ' && close_paren[2] == 'Z';
}

static size_t trim_pid(const char *pid_text) {
    size_t length = strlen(pid_text);
    while (length > 0u && (pid_text[length - 1u] == '\n' || pid_text[length - 1u] == ' ')) {
        length -= 1u;
    }
    return length;
}

static bool pid_gone_or_zombie(const char *pid_text) {
    char stat_path[128];
    size_t length = trim_pid(pid_text);
    int wrote = snprintf(stat_path, sizeof stat_path, "/proc/%.*s/stat", (int)length, pid_text);
    if (wrote <= 0 || (size_t)wrote >= sizeof stat_path) {
        return false;
    }
    for (int tries = 0; tries < 50; tries++) {
        if (stat_is_zombie(stat_path)) {
            return true;
        }
        (void)poll(NULL, 0, 10);
    }
    return false;
}

static void t_a_git_that_hangs_ends_after_the_limit(ctest_t *test) {
    gitrun_id out_id;
    CHECK(test, posix_clock_init_real(&end_clock));
    CHECK(test, gitrun_kit_setup(&end_kit, &end_git, 300u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&end_kit, "trap \"\" TERM; sleep 300 & echo $! > \"$GIT_DIR/pid\"; sleep 300"));
    uint64_t started = monotonic_now_ms(&end_clock);
    CHECK_EQ_I64(test, gitrun_id_of(&end_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_TOO_LATE);
    CHECK_EQ_I64(test, gitrun_code(&end_git), 0);
    CHECK(test, monotonic_now_ms(&end_clock) - started < 3000u);
    CHECK(test, gitrun_kit_id_zero(&out_id));
    CHECK(test, gitrun_kit_path_of(&end_kit, "pid", end_path_slot, sizeof end_path_slot));
    size_t got = gitrun_kit_read_file(end_path_slot, end_pid_buf, sizeof end_pid_buf - 1u);
    CHECK(test, got > 0u);
    end_pid_buf[got] = '\0';
    CHECK(test, pid_gone_or_zombie(end_pid_buf));
}

static void t_a_git_that_never_reads_its_input_ends(ctest_t *test) {
    gitrun_id out_id;
    memset(large_message, 'x', sizeof large_message);
    gitrun_commit_order order = {
        .tree = &end_kit.first,
        .parent = &end_kit.second,
        .person = core_str_from_cstr("Ann Example"),
        .address = core_str_from_cstr("ann@example.invalid"),
        .seconds = 5u,
        .message = {large_message, sizeof large_message},
    };
    CHECK(test, gitrun_kit_setup(&end_kit, &end_git, 300u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&end_kit, "sleep 300"));
    CHECK_EQ_I64(test, gitrun_commit(&end_git, &order, &out_id), GITRUN_TOO_LATE);
    CHECK(test, gitrun_kit_id_zero(&out_id));
}

static void t_too_much_output(ctest_t *test) {
    gitrun_id out_id;
    CHECK(test, gitrun_kit_setup(&end_kit, &end_git, 5000u, GITRUN_ID_BYTES + 1u));
    CHECK(test, gitrun_kit_script(&end_kit, "printf 'aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\n'"));
    CHECK_EQ_I64(test, gitrun_id_of(&end_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_OK);
    CHECK_EQ_MEM(test, out_id.hex, GITRUN_ID_BYTES, end_kit.first.hex, GITRUN_ID_BYTES);
    end_git.setup.output_bytes = GITRUN_ID_BYTES;
    CHECK_EQ_I64(test, gitrun_id_of(&end_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_TOO_MUCH_OUTPUT);
    CHECK_EQ_I64(test, gitrun_code(&end_git), 0);
    CHECK(test, gitrun_kit_id_zero(&out_id));
}

static void t_endless_output_ends(ctest_t *test) {
    gitrun_id out_id;
    CHECK(test, gitrun_kit_setup(&end_kit, &end_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&end_kit, "while :; do echo aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa; done"));
    CHECK_EQ_I64(test, gitrun_id_of(&end_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_TOO_MUCH_OUTPUT);
    CHECK_EQ_I64(test, gitrun_code(&end_git), 0);
    CHECK(test, gitrun_kit_id_zero(&out_id));
}

static void t_endless_words_end(ctest_t *test) {
    gitrun_id out_id;
    CHECK(test, gitrun_kit_setup(&end_kit, &end_git, 300u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&end_kit, "while :; do echo aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa >&2; done"));
    CHECK_EQ_I64(test, gitrun_id_of(&end_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_TOO_LATE);
    CHECK_EQ_U64(test, gitrun_said(&end_git).len, GITRUN_SAID_BYTES);
}

static void t_a_program_that_is_missing(ctest_t *test) {
    gitrun_id out_id;
    CHECK(test, gitrun_kit_setup(&end_kit, &end_git, 5000u, GITRUN_OUTPUT_BYTES));
    int wrote = snprintf(end_path_slot, sizeof end_path_slot, "%s/none", end_kit.base);
    CHECK(test, wrote > 0 && (size_t)wrote < sizeof end_path_slot);
    end_git.setup.program = end_path_slot;
    CHECK_EQ_I64(test, gitrun_id_of(&end_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_COULD_NOT_START);
    CHECK(test, gitrun_kit_script(&end_kit, "echo aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
    end_git.setup.program = end_kit.program;
    CHECK_EQ_I64(test, gitrun_id_of(&end_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_OK);
}

static void t_ended_by_a_signal(ctest_t *test) {
    gitrun_id out_id;
    CHECK(test, gitrun_kit_setup(&end_kit, &end_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&end_kit, "kill -9 $$"));
    CHECK_EQ_I64(test, gitrun_id_of(&end_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_SAID_NO);
    CHECK_EQ_I64(test, gitrun_code(&end_git), 137);
}

static int64_t never_seen_to_end(void *context, int64_t pid, int32_t options, pproc_wait_t *out) {
    (void)context;
    (void)pid;
    (void)options;
    memset(out, 0, sizeof *out);
    return 0;
}

static bool child_seen_at_last(void) {
    pproc_exit_t ended;
    end_git.process.sys = &pproc_sys_libc;
    for (int tries = 0; tries < 500; tries++) {
        if (pproc_poll_exit(&end_git.process, &ended) == PPROC_OK) {
            return pproc_close(&end_git.process) == PPROC_OK;
        }
        (void)poll(NULL, 0, 10);
    }
    return false;
}

static void t_a_git_that_is_not_gone_in_time_ends_the_handle(ctest_t *test) {
    static pproc_sys_t calls;
    gitrun_id out_id;
    CHECK(test, gitrun_kit_setup(&end_kit, &end_git, 300u, GITRUN_OUTPUT_BYTES));
    CHECK(test, gitrun_kit_script(&end_kit, "sleep 300"));
    calls = pproc_sys_libc;
    calls.wait4 = never_seen_to_end;
    end_git.process.sys = &calls;
    CHECK_EQ_I64(test, gitrun_id_of(&end_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_TOO_LATE);
    CHECK(test, !end_git.ready);
    CHECK_EQ_I64(test, gitrun_id_of(&end_git, core_str_from_cstr("refs/heads/latest"), &out_id), GITRUN_REFUSED);
    CHECK(test, gitrun_kit_id_zero(&out_id));
    CHECK(test, child_seen_at_last());
    CHECK(test, gitrun_kit_setup(&end_kit, &end_git, 5000u, GITRUN_OUTPUT_BYTES));
    CHECK(test, end_git.ready);
}

CTEST_SUITE("gitrun_end",
    {"a_git_that_is_not_gone_in_time_ends_the_handle", t_a_git_that_is_not_gone_in_time_ends_the_handle},
    {"a_git_that_hangs_ends_after_the_limit", t_a_git_that_hangs_ends_after_the_limit},
    {"a_git_that_never_reads_its_input_ends", t_a_git_that_never_reads_its_input_ends},
    {"too_much_output", t_too_much_output},
    {"endless_output_ends", t_endless_output_ends},
    {"endless_words_end", t_endless_words_end},
    {"a_program_that_is_missing", t_a_program_that_is_missing},
    {"ended_by_a_signal", t_ended_by_a_signal})
