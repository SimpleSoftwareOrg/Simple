#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/run_keep/src/run_keep_internal.h"
#include "systems/factory_work/run/run_keep/tests/run_bench.h"
#include "systems/factory_work/run/steps/steps.h"

enum { FIRST = 7, SECOND = 8, LATER = 1000, OTHER = 2, THIRD = 3, NAME = 65, TASK = 5, STEPS = 18 };

typedef struct project_step {
    uint8_t field;
    const char *program;
    const char *folder;
    const char *plain;
    const char *named;
} project_step;

static const project_step way[STEPS] = {
    {STEPS_BRIEF_FIRST, "gh-issue", "gh", "gh-issue gh", "gh-issue-p2 gh"},
    {STEPS_BRIEF_FIRST + 1, "git-head", "mirror", "git-head mirror", "git-head mirror-p2"},
    {STEPS_BRIEF_FIRST + 2, "git-rules", "mirror", "git-rules mirror", "git-rules mirror-p2"},
    {STEPS_BRIEF_LAST, "factory-scan-text", "mirror", "factory-scan-text mirror", "factory-scan-text mirror-p2"},
    {STEPS_CLONE_FIRST, "git-clone", "runs/7", "git-clone runs/7", "git-clone-p2 runs/7"},
    {STEPS_CLONE_LAST, "git-gate", "runs/7", "git-gate runs/7", "git-gate-p2 runs/7"},
    {0, "docker", "runs/7", "docker runs/7", "docker-p2 runs/7"},
    {STEPS_HARVEST, "docker-harvest", "runs", "docker-harvest runs", "docker-harvest-p2 runs"},
    {STEPS_HARVEST_AGAIN, "docker-harvest-again", "runs", "docker-harvest-again runs", "docker-harvest-again-p2 runs"},
    {STEPS_PUBLISH_FIRST, "git-remote-ref", "mirror", "git-remote-ref mirror", "git-remote-ref-p2 mirror-p2"},
    {STEPS_PUBLISH_FIRST + 1, "git-clone", "publish/7/9", "git-clone publish/7/9", "git-clone-p2 publish/7/9"},
    {STEPS_PUBLISH_FIRST + 2, "git-fetch", "publish/7/9", "git-fetch publish/7/9", "git-fetch-p2 publish/7/9"},
    {STEPS_PUBLISH_LAST, "factory-scan-publish", "mirror", "factory-scan-publish mirror", "factory-scan-publish mirror-p2"},
    {STEPS_PUBLISH_FIRST + 4, "git-push", "publish/7/9", "git-push publish/7/9", "git-push-p2 publish/7/9"},
    {STEPS_PUBLISH_FIRST + 5, "gh-pull-find", "gh", "gh-pull-find gh", "gh-pull-find-p2 gh"},
    {STEPS_PUBLISH_FIRST + 6, "gh-pull-make", "gh", "gh-pull-make gh", "gh-pull-make-p2 gh"},
    {STEPS_PULL, "gh-pull", "gh", "gh-pull gh", "gh-pull-p2 gh"},
    {STEPS_DISCARD_FIRST, "rm-run", "runs", "rm-run runs", "rm-run runs"},
};

static char got[RUN_BENCH_TEXT_BYTES];
static uint64_t asked_step;

static bool names_its_run(uint8_t field) {
    return field < STEPS_PUBLISH_FIRST || field > STEPS_PULL;
}

static const char *starts(uint64_t run_id, const project_step *step) {
    bool named = names_its_run(step->field);
    run_bench_ask ask = {.run_id = run_id, .task_id = named ? TASK : run_id, .program = step->program, .folder = step->folder};
    if (step->field != 0u) ask.run_id = steps_id(named ? run_id : (uint64_t)LATER + LATER + run_id, step->field);
    asked_step = ask.run_id;
    memset(got, 0, sizeof got);
    if (run_bench_program(&ask) != EVTEST_OK || !run_bench_asked(got, sizeof got)) return "none";
    return got;
}

static void one_step(ctest_t *test, uint64_t run_id, const project_step *step) {
    CHECK_EQ_STR(test, starts(run_id, step), run_id == FIRST ? step->named : step->plain);
    CHECK_EQ_I64(test, run_bench_end(RUN_PROC_EXITED, asked_step), EVTEST_OK);
}

static void walk(ctest_t *test, bool again) {
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_bench_project(FIRST, OTHER), EVTEST_OK);
    for (uint32_t index = 0; index < STEPS; index++) {
        if (again) CHECK_EQ_I64(test, run_keep_bench_restart(index + 2u), EVTEST_OK);
        one_step(test, FIRST, &way[index]);
        one_step(test, SECOND, &way[index]);
    }
}

static void every_step(ctest_t *test) {
    walk(test, false);
}

static void over_restarts(ctest_t *test) {
    walk(test, true);
}

static void both_places(ctest_t *test) {
    static const project_step first = {.program = "docker", .folder = "runs/7"};
    static const project_step second = {.program = "docker-2", .folder = "runs/8"};
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_bench_project(FIRST, OTHER), EVTEST_OK);
    CHECK_EQ_I64(test, run_bench_project(SECOND, THIRD), EVTEST_OK);
    CHECK_EQ_STR(test, starts(FIRST, &first), "docker-p2 runs/7");
    CHECK_EQ_STR(test, starts(SECOND, &second), "docker-2-p3 runs/8");
}

static void named_first(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_bench_project(FIRST, RUN_PROJECT_FIRST), EVTEST_OK);
    CHECK_EQ_STR(test, starts(FIRST, &way[1]), "git-head mirror");
    CHECK_EQ_U64(test, run_bench_table()->projects.used, 0);
}

static void refused(ctest_t *test, const project_step *step) {
    run_refused want = {.run_id = steps_id(FIRST, step->field), .task_id = TASK, .reason = RUN_REFUSED_AT_CAPACITY};
    CHECK_EQ_STR(test, starts(FIRST, step), "none");
    CHECK(test, run_bench_is(0, RUN_REFUSED, &want, sizeof want));
}

static void forgotten(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    CHECK_EQ_I64(test, run_bench_project(FIRST, OTHER), EVTEST_OK);
    for (uint32_t index = 0; index < RUN_KEEP_PROJECTS; index++) {
        CHECK_EQ_I64(test, run_bench_project((uint64_t)LATER + index, OTHER), EVTEST_OK);
    }
    refused(test, &way[0]);
    refused(test, &way[1]);
    CHECK_EQ_STR(test, starts(FIRST, &way[STEPS - 1]), "rm-run runs");
    CHECK_EQ_STR(test, starts(SECOND, &way[0]), "gh-issue gh");
    CHECK_EQ_STR(test, starts(LATER, &way[0]), "gh-issue-p2 gh");
}

static void longest_name(ctest_t *test) {
    char name[NAME];
    project_step step = {.program = name, .folder = "runs"};
    memset(name, 'a', sizeof name - 1u);
    name[NAME - 1] = 0;
    CHECK(test, run_keep_bench_open());
    CHECK(test, strncmp(starts(FIRST, &step), name, sizeof name - 1u) == 0);
}

static bool has_tail(uint32_t program, uint32_t folder, uint32_t given) {
    static unsigned char tail[RUN_BENCH_TEXT_BYTES];
    run_wanted want = {.run_id = FIRST, .task_id = TASK, .program_bytes = program & UINT16_MAX, .cwd_bytes = folder & UINT16_MAX};
    run_keep_tail made;
    memset(tail, 'a', sizeof tail);
    return run_keep_tail_of(run_bench_table(), &want, (ev_bytes){.bytes = tail, .len = given}, &made) &&
           made.name_bytes == program && made.folder_bytes == folder;
}

static void too_long(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    CHECK(test, has_tail(NAME - 1, 1, NAME));
    CHECK(test, !has_tail(NAME, 1, NAME + 1));
}

static void too_short(ctest_t *test) {
    CHECK(test, run_keep_bench_open());
    CHECK(test, has_tail(TASK, FIRST, TASK + FIRST));
    CHECK(test, !has_tail(TASK, FIRST, TASK + FIRST - 1));
}

CTEST_SUITE("run_keep_project",
            {"every_step_of_a_run_starts_a_program_of_its_project", every_step},
            {"a_restart_before_every_step_changes_nothing", over_restarts},
            {"the_second_place_has_its_own_name", both_places},
            {"a_run_that_names_project_one_has_plain_names", named_first},
            {"a_run_whose_project_is_forgotten_starts_nothing_of_a_project", forgotten},
            {"the_longest_name_passes", longest_name},
            {"a_longer_name_starts_nothing", too_long},
            {"a_text_that_ends_early_starts_nothing", too_short})
