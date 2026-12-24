#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ctest/ctest.h"
#include "lib/drv/boxgroup/boxgroup.h"
#include "lib/io/posix_proc/posix_proc.h"

enum { ROOM = 1024, TURNS = 800, TURN_MS = 10, LIMIT_BYTES = 67108864, LIMIT_PROCESSES = 32 };

typedef struct box {
    boxgroup group;
    pproc_t program;
    pproc_exit_t ended;
    char said[ROOM];
    size_t used;
} box;

static char shell[] = "/bin/sh";
static box hungry;
static box modest;

static const char *handed_over(ctest_t *test) {
    const char *parent = getenv("BOXGROUP_PARENT");
    if (parent == NULL) {
        (void)fprintf(stderr, "SKIPPED: BOXGROUP_PARENT names no folder of control groups that was handed over\n");
        CHECK(test, parent == NULL);
    }
    return parent;
}

static void open_box(ctest_t *test, box *into, const char *parent, uint64_t seq) {
    const attemptfile_key key = {.seq = seq, .cluster = 1, .epoch = 1};
    const boxgroup_limits limits = {.memory_bytes = LIMIT_BYTES, .processes = LIMIT_PROCESSES};
    const boxgroup_config config = {&boxgroup_sys_libc, NULL, core_str_from_cstr(parent), limits, true};
    CHECK(test, boxgroup_init(&into->group, &config, &key));
    CHECK_EQ_I64(test, boxgroup_open(&into->group), BOXGROUP_OK);
    CHECK_EQ_U64(test, into->group.not_limited, 0);
}

static void start_box(ctest_t *test, box *into, char *script) {
    char flag[] = "-c";
    char path[] = "PATH=/usr/bin:/bin";
    char *const words[] = {shell, flag, script, NULL};
    char *const environment[] = {path, NULL};
    int32_t root = open("/", O_RDONLY);
    const pproc_start_t start = {shell, words, environment, root, {0u, 0u, 0u}};
    CHECK(test, pproc_init_real(&into->program));
    CHECK_EQ_I64(test, boxgroup_enter(&into->group), BOXGROUP_OK);
    CHECK_EQ_I64(test, pproc_start(&into->program, &start), PPROC_OK);
    CHECK_EQ_I64(test, boxgroup_leave(&into->group), BOXGROUP_OK);
    (void)close(root);
}

static bool box_ended(box *look) {
    size_t got = 0;
    pproc_buffer_t rest = {look->said + look->used, sizeof look->said - 1u - look->used};
    if (pproc_start_poll(&look->program) == PPROC_AGAIN) {
        return false;
    }
    if (pproc_read(&look->program, PPROC_STDOUT, rest, &got) == PPROC_OK) {
        look->used += got;
    }
    return pproc_poll_exit(&look->program, &look->ended) == PPROC_OK;
}

static void wait_box(ctest_t *test, box *look) {
    uint32_t turn = 0;
    while (!box_ended(look) && turn < TURNS) {
        (void)poll(NULL, 0, TURN_MS);
        turn++;
    }
    CHECK(test, turn < TURNS);
    (void)box_ended(look);
}

static void close_box(ctest_t *test, box *look) {
    boxgroup_rc closed = boxgroup_close(&look->group);
    for (uint32_t turn = 0; turn < TURNS && closed == BOXGROUP_BUSY; turn++) {
        (void)poll(NULL, 0, TURN_MS);
        closed = boxgroup_close(&look->group);
    }
    CHECK_EQ_I64(test, closed, BOXGROUP_OK);
    CHECK_EQ_I64(test, access(look->group.folder, F_OK), -1);
}

static void say_box(const char *name, const box *look, attemptfile_cause cause) {
    (void)fprintf(stderr, "%s: code %d, signal %d, cause %s\n", name, look->ended.status, look->ended.signal_number,
                  cause == ATTEMPTFILE_CAUSE_MEMORY ? "memory" : "none");
}

static void t_a_program_over_its_memory_is_ended_and_its_neighbour_is_not(ctest_t *test) {
    char takes_much[] = "cat /proc/self/cgroup; head -c 209715200 /dev/zero | tail -c 209715200 | wc -c";
    char takes_little[] = "cat /proc/self/cgroup; head -c 20971520 /dev/zero | tail -c 20971520 | wc -c; sleep 1";
    const char *parent = handed_over(test);
    if (parent == NULL) {
        return;
    }
    open_box(test, &modest, parent, 8);
    open_box(test, &hungry, parent, 7);
    start_box(test, &modest, takes_little);
    start_box(test, &hungry, takes_much);
    wait_box(test, &hungry);
    CHECK(test, !box_ended(&modest));
    wait_box(test, &modest);
    say_box("200 MiB", &hungry, boxgroup_cause(&hungry.group));
    say_box("20 MiB", &modest, boxgroup_cause(&modest.group));
    CHECK_EQ_I64(test, hungry.ended.signal_number, SIGKILL);
    CHECK_EQ_I64(test, boxgroup_cause(&hungry.group), ATTEMPTFILE_CAUSE_MEMORY);
    CHECK_EQ_I64(test, modest.ended.status, 0);
    CHECK_EQ_I64(test, modest.ended.signal_number, 0);
    CHECK_EQ_I64(test, boxgroup_cause(&modest.group), ATTEMPTFILE_CAUSE_NONE);
    CHECK(test, strstr(hungry.said, "/c1-e1-a7\n") != NULL && strstr(modest.said, "/c1-e1-a8\n20971520\n") != NULL);
    close_box(test, &hungry);
    close_box(test, &modest);
}

static void t_a_child_that_stays_behind_is_ended_by_closing(ctest_t *test) {
    char leaves_child[] = "setsid sleep 60 > /dev/null 2>&1 & cat /proc/self/cgroup";
    const char *parent = handed_over(test);
    if (parent == NULL) {
        return;
    }
    open_box(test, &modest, parent, 9);
    start_box(test, &modest, leaves_child);
    wait_box(test, &modest);
    CHECK_EQ_I64(test, modest.ended.status, 0);
    CHECK(test, strstr(modest.said, "/c1-e1-a9\n") != NULL);
    CHECK_EQ_I64(test, rmdir(modest.group.folder), -1);
    close_box(test, &modest);
}

CTEST_SUITE("boxgroup_program",
            {"a_program_over_its_memory_is_ended_and_its_neighbour_is_not", t_a_program_over_its_memory_is_ended_and_its_neighbour_is_not},
            {"a_child_that_stays_behind_is_ended_by_closing", t_a_child_that_stays_behind_is_ended_by_closing})
