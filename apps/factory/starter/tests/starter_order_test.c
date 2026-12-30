#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "apps/factory/starter/tests/starterkit.h"
#include "ctest/ctest.h"

static starterkit *const kit = &starterkit_bench;

static bool ask_apart(const char *order) {
    int32_t status = 0;
    const int32_t child = fork();
    if (child == 0) {
        const bool good = starterkit_order(kit, order);
        _exit(starterkit_write(kit, "answer", kit->text) && good ? 0 : 1);
    }
    while (waitpid(child, &status, WNOHANG) == 0) (void)starter_turn(&kit->machine, 5);
    return status == 0;
}

static void t_back_works_when_the_app_is_dead(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "old") && starterkit_bad(kit, "bad"));
    CHECK(test, starterkit_order(kit, "back"));
    CHECK_EQ_STR(test, kit->text, "done\n");
    CHECK_EQ_U64(test, starterkit_count(kit, "app/journal", " back done 1 "), 1);
    CHECK(test, starterkit_runs(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "old\n");
    CHECK_EQ_U64(test, kit->machine.note.backs, 0);
    starterkit_end(kit);
}

static void t_back_brings_a_stopped_starter_on(ctest_t *test) {
    static const char *const names[] = {"one", "two", "three", "four"};
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good"));
    for (uint32_t index = 0; index < 4; index++) CHECK(test, starterkit_bad(kit, names[index]));
    CHECK(test, starterkit_open(kit) && starterkit_until(kit, STARTER_STOPPED, STARTER_IDLE));
    CHECK(test, ask_apart("back") && starterkit_ready(kit));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "four\nthree\ntwo\none\ngood\n");
    CHECK_EQ_U64(test, kit->machine.note.backs, 0);
    CHECK(test, !ask_apart("back"));
    CHECK_EQ_STR(test, starterkit_read(kit, "answer"), "refused: there is no version before\n");
    starterkit_end(kit);
}

static void t_a_new_version_is_taken_while_the_old_one_runs(ctest_t *test) {
    char order[STARTER_ORDER_BYTES] = "take ";
    verbook_digest digest;
    core_buf_t into;
    uint64_t before;
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "old") && starterkit_runs(kit));
    before = kit->machine.note.process;
    CHECK(test, starterkit_put(kit, "app", "#!/bin/sh\necho new >>\"$1/starts\"\necho ready >&3\nexec sleep 60\n", &digest));
    (void)core_buf_init(&into, order + 5, sizeof order - 5);
    starter_hex_put(&into, &digest);
    CHECK(test, ask_apart(order) && starterkit_until_starts(kit, "old\nnew\n"));
    CHECK(test, starterkit_ready(kit) && !starterkit_alive(before));
    CHECK_EQ_U64(test, starterkit_count(kit, "app/journal", " change done 1 "), 2);
    CHECK(test, !ask_apart(order));
    CHECK_EQ_STR(test, starterkit_read(kit, "answer"), "refused: it is the current version already\n");
    starterkit_end(kit);
}

static void t_a_freeze_keeps_new_versions_out_and_ends(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "old") && starterkit_runs(kit));
    CHECK(test, ask_apart("freeze") && !ask_apart("freeze"));
    CHECK_EQ_I64(test, ask_apart("status"), 1);
    CHECK_EQ_U64(test, starterkit_count(kit, "answer", "\nfrozen yes\n"), 1);
    CHECK(test, starterkit_stop(kit));
    CHECK(test, !starterkit_good(kit, "new"));
    CHECK_EQ_STR(test, kit->text, "refused: frozen by a person\n");
    CHECK(test, starterkit_order(kit, "thaw"));
    CHECK(test, starterkit_good(kit, "new"));
    starterkit_end(kit);
}

static void t_a_version_left_comes_again_only_after_a_lift(ctest_t *test) {
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "old") && starterkit_good(kit, "new"));
    CHECK(test, starterkit_order(kit, "back") && !starterkit_good(kit, "new"));
    CHECK_EQ_STR(test, kit->text, "refused: the version is held after a going back\n");
    CHECK(test, starterkit_order(kit, "lift") && starterkit_good(kit, "new"));
    starterkit_end(kit);
}

static void t_the_socket_is_only_for_the_owner(ctest_t *test) {
    char path[STARTER_PATH];
    struct stat found;
    const uint32_t before = umask(0);
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good") && starterkit_open(kit));
    (void)umask(before);
    (void)snprintf(path, sizeof path, "%s/socket", kit->folder);
    CHECK(test, stat(path, &found) == 0);
    CHECK_EQ_U64(test, found.st_mode & 0777u, 0600);
    starterkit_end(kit);
}

static void t_a_second_starter_does_not_begin(ctest_t *test) {
    static starter second;
    const int64_t input = pproc_sys_libc.fcntl(NULL, STDIN_FILENO, F_GETFD, 0);
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good") && starterkit_runs(kit));
    CHECK(test, !starter_open(&second, &kit->setup));
    starter_close(&second);
    CHECK_EQ_I64(test, pproc_sys_libc.fcntl(NULL, STDIN_FILENO, F_GETFD, 0), input);
    starterkit_turns(kit, 100);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\n");
    starterkit_end(kit);
}

static void t_silent_and_wordy_callers_do_not_block_it(ctest_t *test) {
    char path[STARTER_PATH];
    int32_t lines[STARTER_CALLERS + 1];
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good") && starterkit_runs(kit));
    (void)snprintf(path, sizeof path, "%s/socket", kit->folder);
    for (uint32_t index = 0; index <= STARTER_CALLERS; index++) {
        CHECK(test, pproc_int32_of(punix_sys_libc.socket(NULL), &lines[index]));
        (void)punix_sys_libc.connect(NULL, lines[index], path);
        (void)punix_sys_libc.send(NULL, lines[index], path, index);
    }
    CHECK(test, ask_apart("status"));
    CHECK_EQ_U64(test, starterkit_count(kit, "answer", "state runs\ntrial open\n"), 1);
    for (uint32_t index = 0; index <= STARTER_CALLERS; index++) (void)punix_sys_libc.close(NULL, lines[index]);
    starterkit_end(kit);
}

static void t_the_words_of_the_program_line(ctest_t *test) {
    static starter self;
    char *none[] = {(char[]){"starter"}, NULL};
    char *zero[] = {(char[]){"starter"}, kit->folder, (char[]){"run"}, (char[]){"--ready-ms"}, (char[]){"0"}, NULL};
    char *twice[] = {(char[]){"starter"}, kit->folder, (char[]){"run"}, (char[]){"--system"}, (char[]){"a"},
                     (char[]){"--system"}, (char[]){"a"}, NULL};
    char *back[] = {(char[]){"starter"}, kit->folder, (char[]){"back"}, NULL};
    char *half[] = {(char[]){"starter"}, kit->folder, (char[]){"take"}, NULL};
    CHECK(test, starterkit_begin(kit));
    CHECK_EQ_I64(test, starter_main(&self, 1, none, none), 2);
    CHECK_EQ_I64(test, starter_main(&self, 5, zero, none), 2);
    CHECK_EQ_I64(test, starter_main(&self, 7, twice, none), 2);
    CHECK_EQ_I64(test, starter_main(&self, 3, half, none), 2);
    CHECK_EQ_I64(test, starter_main(&self, 3, back, none), 1);
    CHECK(test, starterkit_good(kit, "old") && starterkit_good(kit, "new"));
    CHECK_EQ_I64(test, starter_main(&self, 3, back, none), 0);
    starterkit_end(kit);
}

static void t_the_end_of_the_service_ends_the_program(ctest_t *test) {
    static starter self;
    char *words[] = {(char[]){"starter"}, kit->folder, (char[]){"run"}, (char[]){"--ready-ms"}, (char[]){"5000"},
                     (char[]){"--"}, kit->folder, NULL};
    char *environment[] = {(char[]){"PATH=/usr/bin:/bin"}, NULL};
    int32_t status = 0;
    int32_t child;
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good"));
    child = fork();
    if (child == 0) _exit(starter_main(&self, 7, words, environment));
    for (uint32_t turn = 0; turn < 4000 && starterkit_count(kit, "run", " ready ") == 0; turn++) (void)poll(NULL, 0, 1);
    CHECK_EQ_U64(test, starterkit_count(kit, "starts", "good"), 1);
    CHECK(test, child > 1 && pproc_sys_libc.kill(NULL, child, SIGTERM) == 0 && waitpid(child, &status, 0) == child);
    CHECK_EQ_I64(test, status, 0);
    CHECK_EQ_U64(test, starterkit_count(kit, "run", " idle 0 "), 1);
    starterkit_end(kit);
}

static int32_t starter_with_a_lost_output(void) {
    static starter self;
    char *words[] = {(char[]){"starter"}, kit->folder, (char[]){"run"}, (char[]){"--"}, kit->folder, NULL};
    char *environment[] = {(char[]){"PATH=/usr/bin:/bin"}, NULL};
    int32_t ends[2];
    const int32_t child = pipe(ends) == 0 ? fork() : -1;
    if (child != 0) {
        (void)close(ends[0]);
        (void)close(ends[1]);
        return child;
    }
    (void)signal(SIGPIPE, SIG_DFL);
    if (close(ends[0]) != 0 || dup2(ends[1], STDERR_FILENO) < 0) _exit(1);
    _exit(starter_main(&self, 5, words, environment));
}

static void t_it_goes_on_when_nobody_reads_what_it_says(ctest_t *test) {
    int32_t status = 0;
    int32_t child;
    CHECK(test, starterkit_begin(kit) && starterkit_good(kit, "good") && starterkit_bad(kit, "bad"));
    child = starter_with_a_lost_output();
    for (uint32_t turn = 0; turn < 4000 && starterkit_count(kit, "run", " ready ") == 0; turn++) (void)poll(NULL, 0, 1);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "bad\ngood\n");
    CHECK(test, child > 1 && pproc_sys_libc.kill(NULL, child, SIGTERM) == 0 && waitpid(child, &status, 0) == child);
    CHECK_EQ_I64(test, status, 0);
    starterkit_end(kit);
}

CTEST_SUITE("starter_order",
            {"back_works_when_the_app_is_dead", t_back_works_when_the_app_is_dead},
            {"back_brings_a_stopped_starter_on", t_back_brings_a_stopped_starter_on},
            {"a_new_version_is_taken_while_the_old_one_runs", t_a_new_version_is_taken_while_the_old_one_runs},
            {"a_freeze_keeps_new_versions_out_and_ends", t_a_freeze_keeps_new_versions_out_and_ends},
            {"a_version_left_comes_again_only_after_a_lift", t_a_version_left_comes_again_only_after_a_lift},
            {"the_socket_is_only_for_the_owner", t_the_socket_is_only_for_the_owner},
            {"a_second_starter_does_not_begin", t_a_second_starter_does_not_begin},
            {"silent_and_wordy_callers_do_not_block_it", t_silent_and_wordy_callers_do_not_block_it},
            {"the_words_of_the_program_line", t_the_words_of_the_program_line},
            {"the_end_of_the_service_ends_the_program", t_the_end_of_the_service_ends_the_program},
            {"it_goes_on_when_nobody_reads_what_it_says", t_it_goes_on_when_nobody_reads_what_it_says})
