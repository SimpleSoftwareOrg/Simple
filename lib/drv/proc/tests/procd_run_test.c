#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/proc/tests/kit.h"

static void t_a_declared_program_runs_and_its_exit_is_reported(ctest_t *test) {
    proc_started begun;
    proc_exited ended;
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_started(7u, KIT_ECHO, KIT_WALL_MS));
    CHECK(test, procd_kit_copy(KIT_IN_STARTED, 7u, &begun, sizeof begun));
    CHECK(test, procd_kit_copy(KIT_IN_EXITED, 7u, &ended, sizeof ended));
    CHECK_EQ_U64(test, begun.starts, evhost_starts(&procd_kit.host));
    CHECK(test, begun.request_seq > 0u);
    CHECK_EQ_U64(test, ended.request_seq, begun.request_seq);
    CHECK_EQ_I64(test, ended.exit_code, 0);
    CHECK_EQ_I64(test, ended.signal, 0);
    CHECK_EQ_U64(test, ended.term_kind, PROC_TERM_EXITED);
    CHECK_EQ_U64(test, ended.output_truncated, 0u);
    CHECK_EQ_U64(test, ended.stdout_chunks, 1u);
    CHECK_EQ_U64(test, ended.stderr_chunks, 0u);
    CHECK_EQ_U64(test, ended.wall_time_us, 0u);
    CHECK_EQ_U64(test, ended.user_time_us, 1500u);
    CHECK_EQ_U64(test, ended.sys_time_us, 2500u);
    CHECK_EQ_U64(test, ended.max_rss_bytes, 4096u);
    CHECK_EQ_U64(test, procd_get_counts(&procd_kit.driver).output_bytes, 6u);
    CHECK_EQ_U64(test, procd_active(&procd_kit.driver), 0u);
    CHECK_EQ_U64(test, simproc_starts(&procd_kit.world, "/sim/bin/echo"), 1u);
    CHECK_EQ_U64(test, procd_kit.opens, 1u);
    CHECK_EQ_U64(test, procd_kit.closes, 1u);
    CHECK_EQ_U64(test, simproc_open_fds(&procd_kit.world), 0u);
}

static void t_the_child_gets_the_rows_arguments_environment_and_cwd(ctest_t *test) {
    static const char words[] = "/sim/bin/echo\0--run=7";
    static const char lang[] = "LANG=C";
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_started(7u, KIT_ECHO, KIT_WALL_MS));
    const simproc_child *child = simproc_child_of(&procd_kit.world, SIMPROC_FIRST_PID);
    CHECK(test, child != NULL);
    if (child == NULL) return;
    CHECK_EQ_U64(test, child->arg_count, 2u);
    CHECK_EQ_MEM(test, child->args, child->args_len, words, sizeof words);
    CHECK_EQ_U64(test, child->env_count, 1u);
    CHECK_EQ_MEM(test, child->env, child->env_len, lang, sizeof lang);
    CHECK_EQ_U64(test, child->limits.memory_bytes, 0u);
    CHECK_EQ_U64(test, child->limits.cpu_ms, 0u);
    CHECK_EQ_U64(test, child->limits.process_count, 0u);
    CHECK_EQ_I64(test, child->cwd_fd, KIT_CWD_FD);
    CHECK(test, child->deathsig);
}

static void t_an_untrusted_row_gets_its_default_limits(ctest_t *test) {
    static const char words[] = "/sim/bin/hang\0--wait=5";
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_started(8u, KIT_HANG, KIT_WALL_MS));
    const simproc_child *child = simproc_child_of(&procd_kit.world, SIMPROC_FIRST_PID);
    CHECK(test, child != NULL);
    if (child == NULL) return;
    CHECK_EQ_MEM(test, child->args, child->args_len, words, sizeof words);
    CHECK_EQ_U64(test, child->env_count, 0u);
    CHECK_EQ_U64(test, child->limits.memory_bytes, 1073741824u);
    CHECK_EQ_U64(test, child->limits.cpu_ms, 2000u);
    CHECK_EQ_U64(test, child->limits.process_count, 16u);
    CHECK_EQ_U64(test, procd_active(&procd_kit.driver), 1u);
    CHECK(test, procd_kit_find(KIT_IN_EXITED, 8u) == NULL);
}

static void t_a_kill_request_ends_the_run_with_sigterm(ctest_t *test) {
    proc_started begun;
    proc_killed ended;
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_started(9u, KIT_HANG, KIT_WALL_MS));
    CHECK(test, procd_kit_kill(9u, 1000u));
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK(test, procd_kit_copy(KIT_IN_STARTED, 9u, &begun, sizeof begun));
    CHECK(test, procd_kit_copy(KIT_IN_KILLED, 9u, &ended, sizeof ended));
    CHECK_EQ_I64(test, ended.signal, 15);
    CHECK_EQ_U64(test, ended.reason, PROC_KILL_CANCEL);
    CHECK(test, ended.request_seq > begun.request_seq);
    CHECK(test, procd_kit_find(KIT_IN_EXITED, 9u) == NULL);
    CHECK_EQ_U64(test, procd_active(&procd_kit.driver), 0u);
    CHECK_EQ_U64(test, simproc_open_fds(&procd_kit.world), 0u);
}

static void t_a_child_that_ignores_sigterm_gets_sigkill_after_the_grace(ctest_t *test) {
    proc_killed ended;
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_started(10u, KIT_STUBBORN, KIT_WALL_MS));
    CHECK(test, procd_kit_kill(10u, 1000u));
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK(test, procd_kit_find(KIT_IN_KILLED, 10u) == NULL);
    procd_kit_advance(999u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK(test, procd_kit_find(KIT_IN_KILLED, 10u) == NULL);
    procd_kit_advance(1u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK(test, procd_kit_copy(KIT_IN_KILLED, 10u, &ended, sizeof ended));
    CHECK_EQ_I64(test, ended.signal, 9);
    CHECK_EQ_U64(test, ended.wall_time_us, 1000000u);
    CHECK_EQ_U64(test, procd_active(&procd_kit.driver), 0u);
}

static void t_the_wall_limit_kills_and_reports_timed_out(ctest_t *test) {
    proc_timed_out ended;
    CHECK(test, procd_kit_ready());
    CHECK(test, procd_kit_started(11u, KIT_HANG, 1000u));
    procd_kit_advance(999u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK(test, procd_kit_find(KIT_IN_TIMED_OUT, 11u) == NULL);
    procd_kit_advance(1u);
    CHECK_EQ_I64(test, procd_kit_turns(KIT_CYCLE_TURNS), DRVLOOP_OK);
    CHECK(test, procd_kit_copy(KIT_IN_TIMED_OUT, 11u, &ended, sizeof ended));
    CHECK_EQ_I64(test, ended.signal, 15);
    CHECK_EQ_U64(test, ended.wall_limit_ms, 1000u);
    CHECK_EQ_U64(test, ended.killed_cleanly, 1u);
    CHECK_EQ_U64(test, ended.wall_time_us, 1000000u);
    CHECK(test, procd_kit_find(KIT_IN_KILLED, 11u) == NULL);
    CHECK_EQ_U64(test, procd_active(&procd_kit.driver), 0u);
}

CTEST_SUITE("procd_run",
            {"a_declared_program_runs_and_its_exit_is_reported",
             t_a_declared_program_runs_and_its_exit_is_reported},
            {"the_child_gets_the_rows_arguments_environment_and_cwd",
             t_the_child_gets_the_rows_arguments_environment_and_cwd},
            {"an_untrusted_row_gets_its_default_limits", t_an_untrusted_row_gets_its_default_limits},
            {"a_kill_request_ends_the_run_with_sigterm", t_a_kill_request_ends_the_run_with_sigterm},
            {"a_child_that_ignores_sigterm_gets_sigkill_after_the_grace",
             t_a_child_that_ignores_sigterm_gets_sigkill_after_the_grace},
            {"the_wall_limit_kills_and_reports_timed_out", t_the_wall_limit_kills_and_reports_timed_out})
