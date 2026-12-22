#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/discard_rows/discard_rows.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/run_discard/run_discard.h"

enum { LONG_PATH = 257 };

static const char *const want_prefixes[DISCARD_ROWS_COUNT] = {"/srv/factory/work/runs/", "/srv/factory/work/cache/",
                                                              "/srv/factory/work/briefs/", "/srv/factory/work/publish/"};
static const discard_rows_spec good = {.remove = "/usr/bin/rm", .work = "/srv/factory/work"};
static discard_rows rows;

static void t_every_row_is_pinned(ctest_t *test) {
    CHECK(test, discard_rows_build(&good, &rows));
    for (uint32_t row = 0; row < DISCARD_ROWS_COUNT; row++) {
        const procd_program *program = &rows.rows[row];
        CHECK_EQ_STR(test, program->path, "/usr/bin/rm");
        CHECK_EQ_U64(test, program->template_count, DISCARD_ROWS_TEMPLATES);
        CHECK_EQ_STR(test, program->templates[0].prefix, "-rf");
        CHECK_EQ_STR(test, program->templates[1].prefix, "--one-file-system");
        CHECK_EQ_STR(test, program->templates[2].prefix, "--");
        CHECK_EQ_STR(test, program->templates[3].prefix, want_prefixes[row]);
    }
}

static void t_only_the_number_is_asked_for(ctest_t *test) {
    CHECK(test, discard_rows_build(&good, &rows));
    for (uint32_t row = 0; row < DISCARD_ROWS_COUNT; row++) {
        const procd_program *program = &rows.rows[row];
        for (uint32_t index = 0; index < DISCARD_ROWS_TEMPLATES; index++) {
            bool last = index + 1u == DISCARD_ROWS_TEMPLATES;
            CHECK_EQ_U64(test, program->templates[index].slot, last ? PROCD_SLOT_UINT : PROCD_SLOT_NONE);
            CHECK_EQ_STR(test, program->templates[index].suffix, "");
        }
        CHECK_EQ_U64(test, program->env_count, DISCARD_ROWS_ENV);
        CHECK_EQ_STR(test, program->environment[0], "LC_ALL=C");
        CHECK_EQ_STR(test, program->environment[1], "PATH=/usr/bin:/bin");
    }
}

static void t_the_names_are_those_of_the_module(ctest_t *test) {
    CHECK_EQ_U64(test, DISCARD_ROWS_COUNT, RUN_DISCARD_STEPS);
    CHECK(test, discard_rows_build(&good, &rows));
    for (uint32_t row = 0; row < DISCARD_ROWS_COUNT; row++) {
        CHECK_EQ_STR(test, rows.rows[row].name, run_discard_programs[row]);
    }
}

static void refuses(ctest_t *test, const char *path) {
    discard_rows_spec remove = {.remove = path, .work = good.work};
    discard_rows_spec work = {.remove = good.remove, .work = path};
    CHECK(test, discard_rows_build(&good, &rows));
    CHECK(test, !discard_rows_build(&remove, &rows));
    CHECK(test, rows.rows[0].name == NULL && rows.prefixes[0][0] == '\0');
    CHECK(test, discard_rows_build(&good, &rows));
    CHECK(test, !discard_rows_build(&work, &rows));
    CHECK(test, rows.rows[0].name == NULL && rows.prefixes[0][0] == '\0');
}

static void t_bad_paths_are_refused(ctest_t *test) {
    char text[LONG_PATH + 1];
    memset(text, 'a', sizeof text);
    text[0] = '/';
    text[LONG_PATH] = '\0';
    refuses(test, "/srv/../x");
    refuses(test, "srv");
    refuses(test, "/");
    refuses(test, text);
    refuses(test, NULL);
    CHECK(test, !discard_rows_build(NULL, &rows));
    CHECK(test, !discard_rows_build(&good, NULL));
}

CTEST_SUITE("discard_rows",
            {"every_row_is_pinned", t_every_row_is_pinned},
            {"only_the_number_is_asked_for", t_only_the_number_is_asked_for},
            {"the_names_are_those_of_the_module", t_the_names_are_those_of_the_module},
            {"bad_paths_are_refused", t_bad_paths_are_refused})
