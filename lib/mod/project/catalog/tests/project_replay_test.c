#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/project/catalog/tests/project_bench.h"

static project_bench_log story;
static project_bench_log rest;
static project_book whole;
static project_book again;

static const project_bench_facts projects[] = {
    {1, 1, "Clock", "someone/clock", PROJECT_OPEN, 1},   {2, 1, "Kettle", "someone/kettle", PROJECT_OPEN, 2},
    {3, 1, "Pot", "another/pot", PROJECT_OPEN, 3},       {2, 2, "Kettle", "someone/kettle", PROJECT_OPEN, 9},
    {1, 2, "Clock", "someone/other", PROJECT_OPEN, 1},   {3, 2, "Pot", "another/pot", PROJECT_CLOSED, 3},
};

static void tell(ctest_t *test) {
    const project_held holds[] = {
        {.project = 2, .person = 5, .act = PROJECT_HOLDS, .holder = PROJECT_BY_PERSON, .runs = PROJECT_RUNS_STOP},
        {.project = 2, .reference = 8, .act = PROJECT_HOLDS, .holder = PROJECT_BY_RELEASE, .runs = PROJECT_RUNS_GO_ON},
        {.project = 2, .person = 5, .act = PROJECT_LIFTS, .holder = PROJECT_BY_PERSON},
        {.project = 6, .person = 5, .act = PROJECT_HOLDS, .holder = PROJECT_BY_PERSON, .runs = PROJECT_RUNS_STOP}};
    memset(&story, 0, sizeof story);
    for (size_t index = 0; index < 3; index++) CHECK(test, project_bench_set(&story, &projects[index]));
    for (size_t index = 0; index < 2; index++) CHECK(test, project_bench_held(&story, &holds[index], "a note"));
    for (size_t index = 3; index < 6; index++) CHECK(test, project_bench_set(&story, &projects[index]));
    for (size_t index = 2; index < 4; index++) CHECK(test, project_bench_held(&story, &holds[index], ""));
}

static void t_a_replay_with_a_stop_after_each_event_gives_the_same_book(ctest_t *test) {
    tell(test);
    memset(&whole, 0, sizeof whole);
    project_bench_fold(&whole, &story, 0);
    CHECK(test, whole.count == 3 && whole.refused == 2);
    CHECK(test, project_find(&whole, 2)->facts.version == 2 && project_is_held(project_find(&whole, 2)));
    CHECK_EQ_U64(test, project_find(&whole, 3)->facts.state, PROJECT_CLOSED);
    for (uint32_t stop = 0; stop <= story.count; stop++) {
        rest = story;
        rest.count = stop;
        memset(&again, 0, sizeof again);
        project_bench_fold(&again, &rest, 0);
        project_bench_fold(&again, &story, stop);
        CHECK(test, memcmp(&again, &whole, sizeof whole) == 0);
    }
}

CTEST_SUITE("project_replay",
            {"a_replay_with_a_stop_after_each_event_gives_the_same_book",
             t_a_replay_with_a_stop_after_each_event_gives_the_same_book})
