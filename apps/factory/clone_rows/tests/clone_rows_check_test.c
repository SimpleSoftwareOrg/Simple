#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/clone/clone.h"

enum { LONG_PATH = 256 };

static const clone_rows_spec good_spec = {.git = "/usr/bin/git", .usage = "/usr/bin/du",
                                          .mirror = "/srv/factory/work/mirror", .hooks = "/srv/factory/work/hooks",
                                          .gate = "/srv/factory/work/gate-mirror", .blobs = "/srv/factory/blobs"};
static const char *const refused_paths[] = {"", "usr/bin/git", "/", "/usr/bin/", "//usr", "/usr//git", "/usr/./git",
                                            "/usr/../git", "/usr/bin/g it", "/usr/bin/g:it", "/a\nb", "/a\\b", "/a$b"};
static char long_path[LONG_PATH + 2];

static const char *long_of(size_t len) {
    memset(long_path, 'a', sizeof long_path);
    long_path[0] = '/';
    long_path[len] = '\0';
    return long_path;
}

static void t_paths_are_absolute_and_plain(ctest_t *test) {
    CHECK(test, clone_rows_path_ok("/usr/bin/git"));
    CHECK(test, clone_rows_path_ok("/srv/factory-1/work_2/.mirror"));
    CHECK(test, !clone_rows_path_ok(NULL));
    for (size_t index = 0; index < sizeof refused_paths / sizeof refused_paths[0]; index++) {
        CHECK(test, !clone_rows_path_ok(refused_paths[index]));
    }
    CHECK(test, clone_rows_path_ok(long_of(LONG_PATH)));
    CHECK(test, !clone_rows_path_ok(long_of(LONG_PATH + 1)));
}

static void t_a_spec_needs_six_plain_paths(ctest_t *test) {
    clone_rows_spec spec = good_spec;
    CHECK(test, clone_rows_spec_ok(&spec));
    CHECK(test, !clone_rows_spec_ok(NULL));
    spec.hooks = "hooks";
    CHECK(test, !clone_rows_spec_ok(&spec));
    spec = good_spec;
    spec.mirror = NULL;
    CHECK(test, !clone_rows_spec_ok(&spec));
    spec = good_spec;
    spec.usage = "/usr/bin/d u";
    CHECK(test, !clone_rows_spec_ok(&spec));
    spec = good_spec;
    spec.git = "/usr/bin/git/";
    CHECK(test, !clone_rows_spec_ok(&spec));
    spec = good_spec;
    spec.gate = "gate-mirror";
    CHECK(test, !clone_rows_spec_ok(&spec));
    spec.blobs = "blobs";
    CHECK(test, !clone_rows_spec_ok(&spec));
    spec.blobs = NULL;
    CHECK(test, !clone_rows_spec_ok(&spec));
}

static void t_a_repository_is_an_owner_and_a_name(ctest_t *test) {
    static const char *const good[] = {"a/b", "someone/clock", "some-one/clock.app_2"};
    static const char *const bad[] = {NULL, "", "clock", "/clock", "someone/", "someone/clock/x", "-u/clock", "someone/-x",
                                      "someone/..", ".x/clock", "some one/clock", "someone/clock\"", "someone/clock\n"};
    static char wide[CLONE_ROWS_REPOSITORY_MAX + 2];
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) CHECK(test, clone_rows_repository_ok(good[index]));
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) CHECK(test, !clone_rows_repository_ok(bad[index]));
    memset(wide, 'a', sizeof wide - 1u);
    wide[1] = '/';
    CHECK(test, !clone_rows_repository_ok(wide));
    wide[CLONE_ROWS_REPOSITORY_MAX] = '\0';
    CHECK(test, clone_rows_repository_ok(wide));
}

static void t_the_rows_match_the_run_module(ctest_t *test) {
    CHECK_EQ_U64(test, CLONE_ROWS_STEPS, CLONE_STEPS);
    for (uint32_t step = 0; step < CLONE_ROWS_STEPS; step++) {
        CHECK_EQ_STR(test, clone_rows_programs[step], clone_programs[step]);
    }
    CHECK_EQ_U64(test, CLONE_ROWS_SWITCH, CLONE_STEP_SWITCH);
    CHECK_EQ_U64(test, CLONE_ROWS_SIZE, CLONE_STEP_SIZE);
    CHECK_EQ_U64(test, CLONE_ROWS_GATE, CLONE_STEP_GATE);
    CHECK_EQ_U64(test, CLONE_ROWS_APPLY, CLONE_STEP_APPLY);
    CHECK_EQ_U64(test, CLONE_ROWS_DIFF, CLONE_STEP_DIFF);
    CHECK_EQ_STR(test, clone_rows_environment[0], "LC_ALL=C");
    CHECK_EQ_STR(test, clone_rows_environment[1], "PATH=/usr/bin:/bin");
    CHECK_EQ_STR(test, clone_rows_environment[2], "GIT_CONFIG_NOSYSTEM=1");
    CHECK_EQ_STR(test, clone_rows_environment[3], "GIT_CONFIG_GLOBAL=/dev/null");
    CHECK_EQ_STR(test, clone_rows_environment[4], "GIT_TERMINAL_PROMPT=0");
}

CTEST_SUITE("clone_rows_check",
            {"a_repository_is_an_owner_and_a_name", t_a_repository_is_an_owner_and_a_name},
            {"paths_are_absolute_and_plain", t_paths_are_absolute_and_plain},
            {"a_spec_needs_six_plain_paths", t_a_spec_needs_six_plain_paths},
            {"the_rows_match_the_run_module", t_the_rows_match_the_run_module})
