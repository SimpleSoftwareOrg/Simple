#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_settings.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum { DISK_FILES = 4, DISK_DATA = 4 * CREDFILE_BYTES, WHY_BYTES = 1024, PROBLEM_BYTES = 256 };

static secrets store;
static simfs_t disk;
static _Alignas(16) unsigned char disk_memory[DISK_FILES * 1024 + DISK_DATA];
static char why_memory[WHY_BYTES];
static _Alignas(8) unsigned char payload[ROOT_SETTING_BYTES];
static char problem[PROBLEM_BYTES];
static run_ledger_book book;

static bool loaded(const char *text) {
    core_buf_t why;
    ports_kfs_t files;
    if (!simfs_init(&disk, disk_memory, sizeof disk_memory, DISK_FILES, DISK_DATA)) return false;
    files = simfs_port(&disk);
    if (files.ops->replace(files.ctx, core_str_from_cstr("credentials"), text, strlen(text), 0600) != PORTS_KFS_OK) {
        return false;
    }
    return core_buf_init(&why, why_memory, sizeof why_memory) &&
           secrets_load(&store, files, core_str_from_cstr("credentials"), &why) == SECRETS_OK;
}

static uint8_t verdict_of(const char *file, uint32_t held) {
    root_setting_job job = {.store = &store, .state = &book, .payload = payload, .problem = problem,
                            .capacity = sizeof payload, .problem_bytes = sizeof problem};
    memset(payload, 0, sizeof payload);
    memset(problem, 0, sizeof problem);
    book.limit = held;
    if (!loaded(file)) return UINT8_MAX;
    return factory_settings[0].make(&job);
}

static void t_the_number_of_runs_is_posted_when_it_differs(ctest_t *test) {
    CHECK_EQ_U64(test, verdict_of("FACTORY_RUNS_AT_ONCE=2\n", 0u), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, payload[0], RUN_RUNS_MAX);
    CHECK_EQ_U64(test, verdict_of("FACTORY_RUNS_AT_ONCE=2\n", 2u), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, verdict_of("FACTORY_RUNS_AT_ONCE=1\n", 2u), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, payload[0], RUN_RUNS_DEFAULT);
}

static void t_one_run_is_the_default_and_posts_nothing(ctest_t *test) {
    CHECK_EQ_U64(test, verdict_of("OTHER=2\n", 0u), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, verdict_of("FACTORY_RUNS_AT_ONCE=1\n", 0u), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, verdict_of("OTHER=2\n", 2u), ROOT_SETTING_POST);
}

static void t_another_value_is_refused_by_name(ctest_t *test) {
    static const char *const files[] = {"FACTORY_RUNS_AT_ONCE=0\n", "FACTORY_RUNS_AT_ONCE=3\n",
                                        "FACTORY_RUNS_AT_ONCE=22\n", "FACTORY_RUNS_AT_ONCE=two\n"};
    for (uint32_t index = 0; index < sizeof files / sizeof files[0]; index++) {
        CHECK_EQ_U64(test, verdict_of(files[index], 0u), ROOT_SETTING_REFUSED);
        CHECK(test, strstr(problem, "FACTORY_RUNS_AT_ONCE") != NULL);
    }
}

static void t_agy_works_on_one_run_at_a_time(ctest_t *test) {
    CHECK_EQ_U64(test, verdict_of("FACTORY_ENGINE=agy\nFACTORY_RUNS_AT_ONCE=2\n", 0u), ROOT_SETTING_REFUSED);
    CHECK_EQ_STR(test, problem, "FACTORY_ENGINE=agy works on one run at a time: the way out has no limits and no socket per run yet; "
                                "take out FACTORY_RUNS_AT_ONCE");
    CHECK_EQ_U64(test, verdict_of("FACTORY_ENGINE=agy\nFACTORY_RUNS_AT_ONCE=2\n", 2u), ROOT_SETTING_REFUSED);
    CHECK_EQ_U64(test, verdict_of("FACTORY_ENGINE=agy\nFACTORY_RUNS_AT_ONCE=1\n", 0u), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, verdict_of("FACTORY_ENGINE=agy\n", 0u), ROOT_SETTING_SAME);
    CHECK_EQ_U64(test, verdict_of("FACTORY_ENGINE=agy\n", 2u), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, payload[0], RUN_RUNS_DEFAULT);
    CHECK_EQ_U64(test, verdict_of("FACTORY_ENGINE=opencode\nFACTORY_RUNS_AT_ONCE=2\n", 0u), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, payload[0], RUN_RUNS_MAX);
}

static void t_the_row_posts_run_limit_to_the_factory(ctest_t *test) {
    CHECK_EQ_STR(test, factory_settings[0].selector, "run.ledger");
    CHECK_EQ_U64(test, factory_settings[0].system, FACTORY_TASK);
    CHECK_EQ_U64(test, factory_settings[0].kind, RUN_LIMIT);
    CHECK_EQ_U64(test, factory_settings[0].state_bytes, sizeof book);
}

CTEST_SUITE("factory_settings",
            {"the_number_of_runs_is_posted_when_it_differs", t_the_number_of_runs_is_posted_when_it_differs},
            {"one_run_is_the_default_and_posts_nothing", t_one_run_is_the_default_and_posts_nothing},
            {"another_value_is_refused_by_name", t_another_value_is_refused_by_name},
            {"agy_works_on_one_run_at_a_time", t_agy_works_on_one_run_at_a_time},
            {"the_row_posts_run_limit_to_the_factory", t_the_row_posts_run_limit_to_the_factory})
