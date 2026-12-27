#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "lib/drv/boxrun/src/boxrun_parts.h"
#include "lib/drv/boxrun/tests/runkit.h"

extern char **environ;

typedef struct wrong {
    const char *call;
    const char *folder;
    const char *key;
    int32_t count;
} wrong;

enum { WORDS = 4, WORD_BYTES = 640, FAR_MS = 4000, FEW_TURNS = 50, OWNER_ONLY = 0700, SHORT_MS = 500, SHORT_TEXT = 64, HELD_MS = 600, HEXADECIMAL = 16 };

static int32_t called(const wrong *now) {
    static char words[WORDS][WORD_BYTES] = {"boxkeep"};
    char *const list[] = {words[0], words[1], words[2], words[3], NULL};
    (void)strncpy(words[1], now->call, WORD_BYTES - 1u);
    (void)strncpy(words[2], now->folder, WORD_BYTES - 1u);
    (void)strncpy(words[3], now->key, WORD_BYTES - 1u);
    return boxrun_main(now->count, list);
}

static void t_a_wrong_call_is_2(ctest_t *test) {
    static const wrong rows[] = {{"start", "/tmp", "c1-e1-a1", 3},   {"start", "/tmp", "c1-e1-a1", 5}, {"begin", "/tmp", "c1-e1-a1", 4},
                                 {"", "/tmp", "c1-e1-a1", 4},        {"start", "tmp", "c1-e1-a1", 4},  {"start", "", "c1-e1-a1", 4},
                                 {"stay", "/tmp", "c0-e1-a1", 4},    {"stay", "/tmp", "", 4},          {"settle", "/tmp", "c1-e1-a1.spec", 4},
                                 {"stay", "/tmp", "../c1-e1-a1", 4}, {"stay", "/tmp", "c1-e1-a01", 4}};
    for (size_t place = 0; place < sizeof rows / sizeof rows[0]; place++) {
        CHECK_EQ_I64(test, called(&rows[place]), BOXRUN_WRONG_CALL);
    }
    CHECK_EQ_I64(test, boxrun_main(4, NULL), BOXRUN_WRONG_CALL);
}

static void t_a_missing_folder_is_not_made(ctest_t *test) {
    static char folder[WORD_BYTES];
    const runkit *kit = runkit_begin(test);
    CHECK(test, snprintf(folder, sizeof folder, "%s/absent", kit->folder) > 0);
    CHECK_EQ_I64(test, called(&(wrong){"stay", folder, "c1-e1-a1", 4}), BOXRUN_NO_FOLDER);
    CHECK_EQ_I64(test, called(&(wrong){"start", folder, "c1-e1-a1", 4}), BOXRUN_NO_FOLDER);
    CHECK(test, !runkit_there("absent"));
    runkit_finish(test);
}

static void t_the_boot_number_is_the_first_half_of_the_boot_id(ctest_t *test) {
    static boxrun run;
    boxkeep_config config;
    char want[WORD_BYTES / 10];
    char have[WORD_BYTES / 10];
    FILE *file = fopen("/proc/sys/kernel/random/boot_id", "rb");
    unsigned int part[3] = {0};
    run.folder = runkit_begin(test)->folder;
    CHECK(test, file != NULL && fscanf(file, "%8x-%4x-%4x", &part[0], &part[1], &part[2]) == 3);
    if (file != NULL) {
        (void)fclose(file);
    }
    CHECK_EQ_I64(test, boxrun_open(&run, &config), BOXRUN_OK);
    (void)snprintf(want, sizeof want, "%08x%04x%04x", part[0], part[1], part[2]);
    (void)snprintf(have, sizeof have, "%016llx", (unsigned long long)config.boot);
    CHECK_EQ_STR(test, have, want);
    runkit_finish(test);
}

static void t_a_refusal_has_its_own_code(ctest_t *test) {
    (void)runkit_begin(test);
    CHECK_EQ_I64(test, runkit_call("start", "c1-e1-a1"), BOXRUN_REFUSED + (int32_t)BOXKEEP_NO_SPEC);
    CHECK_EQ_I64(test, runkit_call("settle", "c1-e1-a1"), BOXRUN_REFUSED + (int32_t)BOXKEEP_NOT_STARTED);
    runkit_order(test, "c1-e1-a1", "exit 0");
    CHECK_EQ_I64(test, runkit_call("stay", "c1-e1-a1"), BOXRUN_OK);
    CHECK_EQ_I64(test, runkit_call("stay", "c1-e1-a1"), BOXRUN_REFUSED + (int32_t)BOXKEEP_HAS_END);
    runkit_finish(test);
}

static void t_nothing_starts_while_halted(ctest_t *test) {
    (void)runkit_begin(test);
    runkit_order(test, "c1-e1-a1", "echo ran > witness");
    for (uint32_t round = 0; round < 2u; round++) {
        runkit_remove("witness");
        runkit_put(test, "HALT", "", 0);
        CHECK_EQ_I64(test, runkit_call("start", "c1-e1-a1"), BOXRUN_HALTED);
        CHECK_EQ_I64(test, runkit_call("stay", "c1-e1-a1"), BOXRUN_HALTED);
        CHECK(test, runkit_all_gone() && !runkit_there("witness") && !runkit_there("c1-e1-a1.started"));
        runkit_remove("HALT");
        CHECK_EQ_I64(test, runkit_call("start", "c1-e1-a1"), BOXRUN_OK);
        CHECK(test, runkit_all_gone() && runkit_there("witness"));
        runkit_remove("c1-e1-a1.started");
        runkit_remove("c1-e1-a1.end");
        runkit_remove("c1-e1-a1.out");
        runkit_remove("c1-e1-a1.err");
    }
    runkit_finish(test);
}

static uint32_t entries_in(const char *text) {
    uint32_t count = 0;
    for (char **entry = environ; *entry != NULL; entry++) {
        count += strstr(text, *entry) != NULL ? 1u : 0u;
    }
    return count;
}

static uint64_t signals_in(const char *status, const char *name) {
    const char *line = strstr(status, name);
    return line != NULL ? strtoull(line + strlen(name), NULL, HEXADECIMAL) : UINT64_MAX;
}

static uint64_t signal_bit(int32_t number) {
    return UINT64_C(1) << (uint32_t)(number - 1);
}

static void t_the_keeper_lets_go_of_its_caller(ctest_t *test) {
    static const char script[] =
        "readlink /proc/$PPID/fd/4 > hearing; readlink /proc/$$/fd/1 /proc/$$/fd/2 > own; "
        "readlink /proc/$PPID/cwd /proc/$PPID/fd/0 /proc/$PPID/fd/1 /proc/$PPID/fd/2; "
        "readlink /proc/$PPID/fd/* | grep -c /test$; cat /proc/$PPID/status > status; tr '\\0' '\\n' < /proc/$PPID/environ > keeper; "
        "tr '\\0' '\\n' < /proc/$(cat test)/environ > tester";
    char hearing[SHORT_TEXT] = "";
    int32_t held;
    (void)runkit_begin(test);
    runkit_put(test, "script", script, sizeof script - 1u);
    runkit_order(test, "c1-e1-a1", ". ./script");
    runkit_put_number(test, "test", (uint64_t)getpid());
    held = runkit_hold("test");
    CHECK(test, held >= 0);
    CHECK_EQ_I64(test, runkit_call("start", "c1-e1-a1"), BOXRUN_OK);
    (void)close(held);
    CHECK(test, runkit_all_gone());
    CHECK_EQ_STR(test, runkit_read("c1-e1-a1.out"), "/\n/dev/null\n/dev/null\n/dev/null\n0\n");
    CHECK_EQ_U64(test, signals_in(runkit_read("status"), "SigBlk:"), 0);
    (void)strncpy(hearing, runkit_read("hearing"), sizeof hearing - 1u);
    CHECK(test, strncmp(hearing, "pipe:", strlen("pipe:")) == 0 && strstr(runkit_read("own"), "pipe:") != NULL);
    CHECK(test, strstr(runkit_read("own"), hearing) == NULL);
    CHECK_EQ_U64(test, signals_in(runkit_read("status"), "SigIgn:") & signal_bit(SIGCHLD), 0);
    CHECK(test, entries_in(runkit_read("tester")) > 0u);
    CHECK(test, runkit_there("keeper"));
    CHECK_EQ_U64(test, entries_in(runkit_read("keeper")), 0);
    runkit_finish(test);
}

static void t_the_program_sees_only_its_own_environment(ctest_t *test) {
    (void)runkit_begin(test);
    CHECK(test, environ[0] != NULL);
    runkit_order(test, "c1-e1-a1", "tr '\\0' '~' < /proc/$$/environ");
    CHECK_EQ_I64(test, runkit_call("start", "c1-e1-a1"), BOXRUN_OK);
    CHECK(test, runkit_all_gone());
    CHECK_EQ_STR(test, runkit_read("c1-e1-a1.out"), "ONLY=this~");
    runkit_finish(test);
}

static void few_turns(ctest_t *test, const char *script) {
    static boxrun run;
    char name[] = "boxkeep";
    char call[] = "stay";
    char key[] = "c1-e1-a1";
    runkit *kit = runkit_begin(test);
    char *const words[] = {name, call, kit->folder, key, NULL};
    uint64_t from_ms = runkit_time();
    runkit_order(test, "c1-e1-a1", script);
    CHECK(test, boxrun_read_call(&run, WORDS, words));
    CHECK_EQ_I64(test, boxrun_begin(&run), BOXRUN_OK);
    run.keep.config.turn_wait_ms = FAR_MS;
    run.keep.config.stop_look_ms = FAR_MS;
    run.keep.config.retry_ms = SHORT_MS;
    CHECK_EQ_I64(test, boxrun_turns(&run), BOXRUN_OK);
    CHECK(test, runkit_time() - from_ms < FAR_MS);
    CHECK(test, run.turns < FEW_TURNS);
    runkit_finish(test);
}

static void t_closed_streams_do_not_spin(ctest_t *test) {
    few_turns(test, "exec >&- 2>&-; sleep 1");
}

static void t_a_stream_held_after_the_end_does_not_spin(ctest_t *test) {
    few_turns(test, "setsid sleep 3 & sleep 0.2; exit 0");
}

static void t_a_full_disk_does_not_spin(ctest_t *test) {
    few_turns(test, "ln -sf /dev/full c1-e1-a1.out; setsid sh -c 'sleep 2; rm c1-e1-a1.out' > /dev/null 2>&1 & echo late; sleep 0.2");
    CHECK_EQ_STR(test, runkit_read("c1-e1-a1.out"), "late\n");
}

static void t_a_halt_during_the_wait_for_the_lock_counts(ctest_t *test) {
    int32_t status = 0;
    int32_t held;
    pid_t caller;
    (void)runkit_begin(test);
    runkit_order(test, "c1-e1-a1", "echo ran > witness");
    runkit_put(test, "c1-e1-a1.hold", "", 0);
    held = runkit_hold("c1-e1-a1.hold");
    CHECK_EQ_I64(test, flock(held, LOCK_EX), 0);
    caller = fork();
    if (caller == 0) {
        (void)close(held);
        _exit(runkit_run("start", "c1-e1-a1"));
    }
    runkit_pause(HELD_MS * 1000u);
    runkit_put(test, "HALT", "", 0);
    runkit_pause(HELD_MS * 100u);
    (void)close(held);
    CHECK_EQ_I64(test, waitpid(caller, &status, 0), caller);
    CHECK(test, WIFEXITED(status) && WEXITSTATUS(status) == BOXRUN_HALTED);
    CHECK(test, runkit_all_gone() && !runkit_there("witness"));
    runkit_finish(test);
}

static void t_whatever_is_called_halt_halts(ctest_t *test) {
    (void)runkit_begin(test);
    runkit_order(test, "c1-e1-a1", "ln -s /nowhere HALT");
    CHECK_EQ_I64(test, runkit_call("stay", "c1-e1-a1"), BOXRUN_OK);
    CHECK_EQ_I64(test, runkit_call("stay", "c1-e1-a1"), BOXRUN_HALTED);
    runkit_remove("HALT");
    CHECK_EQ_I64(test, mkfifo(runkit_path("HALT"), OWNER_ONLY), 0);
    CHECK_EQ_I64(test, runkit_call("start", "c1-e1-a1"), BOXRUN_HALTED);
    CHECK_EQ_I64(test, runkit_call("settle", "c1-e1-a1"), BOXRUN_REFUSED + (int32_t)BOXKEEP_HAS_END);
    runkit_remove("HALT");
    CHECK_EQ_I64(test, mkdir(runkit_path("HALT"), 0), 0);
    CHECK_EQ_I64(test, runkit_call("start", "c1-e1-a1"), BOXRUN_HALTED);
    runkit_finish(test);
}

static void t_a_record_that_cannot_be_read_is_not_settled(ctest_t *test) {
    static const char *const names[] = {"c1-e1-a1.end", "c1-e1-a1.stop"};
    (void)runkit_begin(test);
    runkit_order(test, "c1-e1-a1", "exit 0");
    CHECK_EQ_I64(test, runkit_call("stay", "c1-e1-a1"), BOXRUN_OK);
    runkit_remove("c1-e1-a1.end");
    for (size_t place = 0; place < sizeof names / sizeof names[0]; place++) {
        runkit_put(test, names[place], "x\n", 2);
        CHECK_EQ_I64(test, chmod(runkit_path(names[place]), 0), 0);
        CHECK_EQ_I64(test, runkit_call("settle", "c1-e1-a1"), BOXRUN_REFUSED + (int32_t)BOXKEEP_UNREADABLE);
        CHECK(test, runkit_there(names[place]));
        runkit_remove(names[place]);
    }
    CHECK_EQ_I64(test, runkit_call("settle", "c1-e1-a1"), BOXRUN_OK);
    runkit_finish(test);
}

static void t_the_keeper_that_stays_shows_no_environment_either(ctest_t *test) {
    (void)runkit_begin(test);
    runkit_order(test, "c1-e1-a1", "tr '\\0' '\\n' < /proc/$PPID/environ > keeper");
    CHECK_EQ_I64(test, runkit_call("stay", "c1-e1-a1"), BOXRUN_OK);
    CHECK(test, runkit_there("keeper"));
    CHECK_EQ_U64(test, entries_in(runkit_read("keeper")), 0);
    runkit_finish(test);
}

static void t_the_limits_are_those_of_the_issue(ctest_t *test) {
    static boxrun run;
    boxkeep_config config;
    run.folder = runkit_begin(test)->folder;
    CHECK_EQ_I64(test, boxrun_open(&run, &config), BOXRUN_OK);
    CHECK_EQ_U64(test, config.limits[BOXOUT_OUTPUT], 64u * 1024u * 1024u);
    CHECK_EQ_U64(test, config.limits[BOXOUT_ERRORS], 4u * 1024u * 1024u);
    CHECK_EQ_U64(test, config.output_wait_ms, 2000);
    CHECK_EQ_U64(test, config.term_wait_ms, 5000);
    CHECK_EQ_U64(test, config.clear_limit_ms, 60000);
    CHECK_EQ_U64(test, config.clear_gap_ms, 5000);
    runkit_finish(test);
}

CTEST_SUITE("boxrun_call", {"a_wrong_call_is_2", t_a_wrong_call_is_2}, {"a_refusal_has_its_own_code", t_a_refusal_has_its_own_code},
            {"nothing_starts_while_halted", t_nothing_starts_while_halted},
            {"the_keeper_lets_go_of_its_caller", t_the_keeper_lets_go_of_its_caller},
            {"the_program_sees_only_its_own_environment", t_the_program_sees_only_its_own_environment},
            {"a_missing_folder_is_not_made", t_a_missing_folder_is_not_made},
            {"the_boot_number_is_the_first_half_of_the_boot_id", t_the_boot_number_is_the_first_half_of_the_boot_id},
            {"closed_streams_do_not_spin", t_closed_streams_do_not_spin},
            {"a_stream_held_after_the_end_does_not_spin", t_a_stream_held_after_the_end_does_not_spin},
            {"a_full_disk_does_not_spin", t_a_full_disk_does_not_spin},
            {"a_halt_during_the_wait_for_the_lock_counts", t_a_halt_during_the_wait_for_the_lock_counts},
            {"whatever_is_called_halt_halts", t_whatever_is_called_halt_halts},
            {"a_record_that_cannot_be_read_is_not_settled", t_a_record_that_cannot_be_read_is_not_settled},
            {"the_keeper_that_stays_shows_no_environment_either", t_the_keeper_that_stays_shows_no_environment_either},
            {"the_limits_are_those_of_the_issue", t_the_limits_are_those_of_the_issue})
