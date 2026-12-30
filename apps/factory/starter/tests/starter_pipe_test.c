#include <poll.h>
#include <stdio.h>
#include <unistd.h>

#include "apps/factory/starter/tests/starterkit.h"
#include "ctest/ctest.h"

enum { READY_MS = 4000, WAIT_TURNS = 4000 };

static starterkit *const kit = &starterkit_bench;

static const char waits_for_go[] = "#!/bin/sh\necho here >>\"$1/starts\"\nwhile [ ! -e \"$1/go\" ]; do sleep 0.02; done\n"
                                   "echo ready >&3\nexec sleep 60\n";
static const char uses_its_number[] = "#!/bin/sh\nexec 3<>\"$1/other\"\necho here >>\"$1/starts\"\nexec sleep 60\n";

static bool remove_pipe(void) {
    static char path[STARTER_PATH];
    (void)snprintf(path, sizeof path, "%s/pipe", kit->folder);
    return unlink(path) == 0;
}

static bool wait_begun(void) {
    for (uint32_t turn = 0; turn < WAIT_TURNS && starterkit_count(kit, "starts", "here") == 0; turn++) (void)poll(NULL, 0, 1);
    return starterkit_wait_noted(kit, STARTER_RUNS, STARTER_WHY_NOT);
}

static bool lost_its_pipe(const char *script) {
    int32_t first;
    if (!starterkit_begin(kit) || !starterkit_take(kit, script)) return false;
    first = starterkit_apart(kit, NULL);
    if (!wait_begun() || !starterkit_kill(first)) return false;
    return starterkit_noted(kit) && remove_pipe();
}

static void t_a_program_whose_pipe_file_is_gone_is_still_heard(ctest_t *test) {
    CHECK(test, lost_its_pipe(waits_for_go));
    kit->setup.times.ready_ms = READY_MS;
    CHECK(test, starterkit_open(kit) && starterkit_until(kit, STARTER_LIVE, STARTER_RUNS));
    CHECK(test, starterkit_write(kit, "go", ""));
    CHECK(test, starterkit_until(kit, STARTER_LIVE, STARTER_READY));
    CHECK_EQ_U64(test, kit->machine.note.process, kit->noted.process);
    CHECK(test, starterkit_alive(kit->noted.process));
    CHECK_EQ_STR(test, starterkit_read(kit, "starts"), "here\n");
    starterkit_end(kit);
}

static void t_a_program_that_shut_its_pipe_is_not_heard_and_is_late(ctest_t *test) {
    CHECK(test, lost_its_pipe(uses_its_number));
    CHECK(test, starterkit_open(kit) && starterkit_until(kit, STARTER_LIVE, STARTER_RUNS));
    CHECK(test, kit->machine.program.pipe < 0);
    kit->machine.setup.times.ready_ms = 1;
    CHECK(test, starterkit_until(kit, STARTER_STOPPED, STARTER_IDLE));
    CHECK(test, !starterkit_alive(kit->noted.process));
    starterkit_end(kit);
}

CTEST_SUITE("starter_pipe",
            {"a_program_whose_pipe_file_is_gone_is_still_heard", t_a_program_whose_pipe_file_is_gone_is_still_heard},
            {"a_program_that_shut_its_pipe_is_not_heard_and_is_late", t_a_program_that_shut_its_pipe_is_not_heard_and_is_late})
