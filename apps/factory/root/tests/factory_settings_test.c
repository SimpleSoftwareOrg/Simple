#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_program.h"
#include "apps/factory/root/factory_settings.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/mod/project/catalog/project_book.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/factory_work/projects/catalog/projects_kinds.h"
#include "systems/factory_work/run/catalog/run_catalog.h"
#include "systems/factory_work/run/run_disk/run_disk.h"
#include "systems/factory_work/run/run_ledger/run_ledger.h"

enum { DISK_FILES = 4, DISK_DATA = 4 * CREDFILE_BYTES, WHY_BYTES = 1024, PROBLEM_BYTES = 256, PATH_BYTES = 192 };

extern char *mkdtemp(char *template_name);
extern int symlink(const char *target, const char *path);

typedef struct fake_program {
    uint8_t kind;
    bool exec;
} fake_program;

static secrets store;
static simfs_t disk;
static _Alignas(16) unsigned char disk_memory[DISK_FILES * 1024 + DISK_DATA];
static char why_memory[WHY_BYTES];
static _Alignas(8) unsigned char payload[ROOT_SETTING_BYTES];
static char problem[PROBLEM_BYTES];
static run_ledger_book book;
static run_disk_state disk_state;
static fake_program program_state;
static char real_dir[PATH_BYTES];
static char real_file[PATH_BYTES];
static char real_link[PATH_BYTES];
static char real_pipe[PATH_BYTES];

static uint8_t fake_kind_of(void *ctx, const char *path) {
    const fake_program *state = ctx;
    (void)path;
    return state->kind;
}

static bool fake_can_exec(void *ctx, const char *path) {
    const fake_program *state = ctx;
    (void)path;
    return state->exec;
}

static const factory_program_sys fake_program_sys = {
    .kind_of = fake_kind_of,
    .can_exec = fake_can_exec,
};

static bool loaded(const char *text) {
    core_buf_t why;
    ports_kfs_t files;
    if (!simfs_init(&disk, (simfs_storage){disk_memory, sizeof disk_memory}, DISK_FILES, DISK_DATA)) return false;
    files = simfs_port(&disk);
    if (files.ops->replace(files.ctx, core_str_from_cstr("credentials"), (ports_bytes_t){text, strlen(text)}, 0600) != PORTS_KFS_OK) {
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
    CHECK_EQ_U64(test, payload[0], 2u);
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
    static const char *const files[] = {"FACTORY_RUNS_AT_ONCE=0\n", "FACTORY_RUNS_AT_ONCE=5\n",
                                        "FACTORY_RUNS_AT_ONCE=22\n", "FACTORY_RUNS_AT_ONCE=two\n"};
    for (uint32_t index = 0; index < sizeof files / sizeof files[0]; index++) {
        CHECK_EQ_U64(test, verdict_of(files[index], 0u), ROOT_SETTING_REFUSED);
        CHECK(test, strstr(problem, "FACTORY_RUNS_AT_ONCE") != NULL);
    }
}

static void t_agy_works_on_two_runs_as_opencode_does(ctest_t *test) {
    CHECK_EQ_U64(test, verdict_of("FACTORY_ENGINE=agy\nFACTORY_RUNS_AT_ONCE=2\n", 0u), ROOT_SETTING_POST);
    CHECK_EQ_U64(test, payload[0], 2u);
    CHECK_EQ_U64(test, verdict_of("FACTORY_ENGINE=agy\nFACTORY_RUNS_AT_ONCE=2\n", 2u), ROOT_SETTING_SAME);
}

static void t_the_row_posts_run_limit_to_the_factory(ctest_t *test) {
    CHECK_EQ_U64(test, FACTORY_SETTINGS, 7u);
    CHECK_EQ_STR(test, factory_settings[0].selector, "run.ledger");
    CHECK_EQ_U64(test, factory_settings[0].system, FACTORY_TASK);
    CHECK_EQ_U64(test, factory_settings[0].kind, RUN_LIMIT);
    CHECK_EQ_U64(test, factory_settings[0].state_bytes, sizeof book);
}

static void t_the_other_rows_are_the_watch_and_the_projects(ctest_t *test) {
    CHECK_EQ_STR(test, factory_settings[1].selector, "run.disk");
    CHECK_EQ_U64(test, factory_settings[1].kind, RUN_DISK_WATCH);
    for (uint32_t row = 2; row < FACTORY_SETTINGS; row++) {
        CHECK_EQ_STR(test, factory_settings[row].selector, "projects.book");
        CHECK_EQ_U64(test, factory_settings[row].system, FACTORY_TASK);
        CHECK_EQ_U64(test, factory_settings[row].kind, PROJECTS_SET);
        CHECK_EQ_U64(test, factory_settings[row].state_bytes, sizeof(project_book));
    }
}

static uint8_t watch_verdict(uint8_t value, uint8_t held, bool with_state) {
    root_setting_job job = {.store = &store, .state = with_state ? &disk_state : NULL, .payload = payload,
                            .problem = problem, .capacity = sizeof payload, .problem_bytes = sizeof problem};
    memset(payload, 0xAA, sizeof payload);
    memset(problem, 0, sizeof problem);
    disk_state.look.watch = held;
    return factory_settings_watch(&job, value);
}

static bool watch_payload_matches(uint8_t expected) {
    static const unsigned char zeros[RUN_DISK_WATCH_RESERVED];
    return payload[0] == expected && memcmp(payload + 1, zeros, sizeof zeros) == 0;
}

static void t_the_row_posts_run_disk_watch_to_the_factory(ctest_t *test) {
    CHECK_EQ_STR(test, factory_settings[1].selector, "run.disk");
    CHECK_EQ_U64(test, factory_settings[1].system, FACTORY_TASK);
    CHECK_EQ_U64(test, factory_settings[1].kind, RUN_DISK_WATCH);
    CHECK_EQ_U64(test, factory_settings[1].state_bytes, sizeof disk_state);
}

static void t_the_disk_watch_matches_only_when_equal(ctest_t *test) {
    for (uint8_t value = RUN_DISK_WATCH_ON; value <= RUN_DISK_WATCH_WORK_LONG; value++) {
        for (uint8_t held = 0u; held <= 4u; held++) {
            uint8_t expected = held == value ? ROOT_SETTING_SAME : ROOT_SETTING_POST;
            CHECK_EQ_U64(test, watch_verdict(value, held, true), expected);
            CHECK(test, watch_payload_matches(value));
        }
    }
}

static void t_the_disk_watch_check_with_no_state_passes_for_zero(ctest_t *test) {
    root_setting_job job = {.store = &store, .state = NULL, .payload = payload, .problem = problem,
                            .capacity = sizeof payload, .problem_bytes = sizeof problem};
    memset(payload, 0xAA, sizeof payload);
    memset(problem, 0, sizeof problem);
    CHECK_EQ_U64(test, factory_settings[1].make(&job), ROOT_SETTING_SAME);
    CHECK(test, watch_payload_matches(0u));
    CHECK_EQ_U64(test, watch_verdict(0u, 0u, true), ROOT_SETTING_REFUSED);
    CHECK(test, problem[0] != '\0');
}

static void t_the_disk_program_check_with_a_stand_in(ctest_t *test) {
    static const char fake_path[] = "/fake/factory-disk";
    program_state = (fake_program){.kind = FACTORY_PROGRAM_MISSING, .exec = true};
    CHECK(test, !factory_program_runnable(&fake_program_sys, &program_state, fake_path));
    program_state = (fake_program){.kind = FACTORY_PROGRAM_OTHER, .exec = true};
    CHECK(test, !factory_program_runnable(&fake_program_sys, &program_state, fake_path));
    program_state = (fake_program){.kind = FACTORY_PROGRAM_REGULAR, .exec = false};
    CHECK(test, !factory_program_runnable(&fake_program_sys, &program_state, fake_path));
    program_state = (fake_program){.kind = FACTORY_PROGRAM_REGULAR, .exec = true};
    CHECK(test, factory_program_runnable(&fake_program_sys, &program_state, fake_path));
}

static bool make_real_entries(void) {
    const char *base = getenv("TMPDIR");
    int descriptor;
    if (base == NULL || base[0] == '\0') base = "/tmp";
    if (snprintf(real_dir, sizeof real_dir, "%s/factory-program-XXXXXX", base) <= 0) return false;
    if (mkdtemp(real_dir) == NULL) return false;
    if (snprintf(real_file, sizeof real_file, "%s/prog", real_dir) <= 0) return false;
    if (snprintf(real_link, sizeof real_link, "%s/link", real_dir) <= 0) return false;
    if (snprintf(real_pipe, sizeof real_pipe, "%s/pipe", real_dir) <= 0) return false;
    descriptor = open(real_file, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (descriptor < 0) return false;
    (void)close(descriptor);
    return symlink(real_file, real_link) == 0 && mkfifo(real_pipe, 0700) == 0;
}

static void drop_real_entries(void) {
    (void)unlink(real_pipe);
    (void)unlink(real_link);
    (void)unlink(real_file);
    (void)rmdir(real_dir);
}

static void t_the_disk_program_check_with_real_files(ctest_t *test) {
    CHECK(test, make_real_entries());
    CHECK(test, !factory_program_runnable(&factory_program_sys_libc, NULL, real_file));
    CHECK_EQ_I64(test, chmod(real_file, 0700), 0);
    CHECK(test, factory_program_runnable(&factory_program_sys_libc, NULL, real_file));
    CHECK(test, factory_program_runnable(&factory_program_sys_libc, NULL, real_link));
    CHECK(test, !factory_program_runnable(&factory_program_sys_libc, NULL, real_dir));
    CHECK(test, !factory_program_runnable(&factory_program_sys_libc, NULL, real_pipe));
    drop_real_entries();
}

CTEST_SUITE("factory_settings",
            {"the_number_of_runs_is_posted_when_it_differs", t_the_number_of_runs_is_posted_when_it_differs},
            {"one_run_is_the_default_and_posts_nothing", t_one_run_is_the_default_and_posts_nothing},
            {"another_value_is_refused_by_name", t_another_value_is_refused_by_name},
            {"agy_works_on_two_runs_as_opencode_does", t_agy_works_on_two_runs_as_opencode_does},
            {"the_row_posts_run_limit_to_the_factory", t_the_row_posts_run_limit_to_the_factory},
            {"the_other_rows_are_the_watch_and_the_projects", t_the_other_rows_are_the_watch_and_the_projects},
            {"the_row_posts_run_disk_watch_to_the_factory", t_the_row_posts_run_disk_watch_to_the_factory},
            {"the_disk_watch_matches_only_when_equal", t_the_disk_watch_matches_only_when_equal},
            {"the_disk_watch_check_with_no_state_passes_for_zero",
             t_the_disk_watch_check_with_no_state_passes_for_zero},
            {"the_disk_program_check_with_a_stand_in", t_the_disk_program_check_with_a_stand_in},
            {"the_disk_program_check_with_real_files", t_the_disk_program_check_with_real_files})
