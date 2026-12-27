#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

#include "apps/factory/starter/tests/starterkit.h"
#include "ctest/ctest.h"

enum { LOOKS_MOST = 1600, LOOK_MS = 5, LATER_MS = 300 };

static starterkit *const kit = &starterkit_bench;
static int64_t (*begin_now)(void *ctx, const char *path, char *const argv[], char *const envp[]);

static bool wait_for(const char *name) {
    for (uint32_t look = 0; look < LOOKS_MOST; look++) {
        if (starterkit_count(kit, name, "yes") > 0) return true;
        (void)poll(NULL, 0, LOOK_MS);
    }
    return false;
}

static int64_t begin_on_a_sign(void *ctx, const char *path, char *const argv[], char *const envp[]) {
    if (!starterkit_write(kit, "let-go", "yes\n") || !wait_for("sign")) _exit(1);
    return begin_now(ctx, path, argv, envp);
}

static void hold_before_it_begins(starter *self) {
    begin_now = self->program.sys.execve;
    self->program.sys.execve = begin_on_a_sign;
}

static bool died_before_it_began(void) {
    int32_t child;
    if (!starterkit_begin(kit) || !starterkit_good(kit, "good")) return false;
    child = starterkit_apart(kit, hold_before_it_begins);
    return wait_for("let-go") && starterkit_wait_noted(kit, STARTER_BEGINS, STARTER_WHY_NOT) && starterkit_kill(child) &&
           starterkit_alive(kit->noted.process);
}

static void t_a_program_that_has_not_begun_is_ended_and_starts_again(ctest_t *test) {
    CHECK(test, died_before_it_began());
    CHECK(test, starterkit_runs(kit));
    CHECK(test, !starterkit_alive(kit->noted.process));
    CHECK(test, starterkit_write(kit, "sign", "yes\n"));
    starterkit_turns(kit, LATER_MS);
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "good\n");
    CHECK(test, kit->machine.note.process != kit->noted.process);
    starterkit_end(kit);
}

static void t_an_end_asked_for_just_then_leaves_nothing(ctest_t *test) {
    CHECK(test, died_before_it_began() && starterkit_open(kit));
    starter_end_program(&kit->machine);
    CHECK_EQ_I64(test, kit->machine.state, STARTER_DONE);
    CHECK(test, !starterkit_alive(kit->noted.process));
    starterkit_end(kit);
}

static bool number_belongs_to(int64_t process) {
    if (!starterkit_begin(kit) || !starterkit_good(kit, "good") || starterkit_dies(kit) == 0) return false;
    if (!starterkit_end_process(kit->noted.process) || process <= 0) return false;
    kit->noted.process = (uint64_t)process;
    kit->noted.stage = STARTER_BEGINS;
    return starterkit_note_write(kit);
}

static void t_another_starter_that_has_the_number_is_left_alone(ctest_t *test) {
    const int32_t child = fork();
    if (child == 0) {
        (void)pause();
        _exit(0);
    }
    CHECK(test, number_belongs_to(child));
    CHECK(test, starterkit_runs(kit) && starterkit_until_starts(kit, "good\ngood\n"));
    starterkit_end(kit);
    CHECK(test, starterkit_alive((uint64_t)child) && starterkit_kill(child));
}

static void t_a_starter_that_has_the_number_itself_starts_the_program(ctest_t *test) {
    CHECK(test, number_belongs_to(getpid()));
    CHECK(test, starterkit_runs(kit) && starterkit_until_starts(kit, "good\ngood\n"));
    starterkit_end(kit);
}

CTEST_SUITE("starter_begin",
            {"a_program_that_has_not_begun_is_ended_and_starts_again", t_a_program_that_has_not_begun_is_ended_and_starts_again},
            {"an_end_asked_for_just_then_leaves_nothing", t_an_end_asked_for_just_then_leaves_nothing},
            {"another_starter_that_has_the_number_is_left_alone", t_another_starter_that_has_the_number_is_left_alone},
            {"a_starter_that_has_the_number_itself_starts_the_program",
             t_a_starter_that_has_the_number_itself_starts_the_program})
