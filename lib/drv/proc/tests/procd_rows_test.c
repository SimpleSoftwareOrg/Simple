#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/proc/proc.h"
#include "lib/drv/proc/src/procd_internal.h"

static procd driver;
static evhost host;
static blobs store;
static procd_program rows[2];
static procd_template spoilt[1];

static const procd_template run_args[] = {{"--run=", NULL, PROCD_SLOT_UINT, PROCD_FROM_RUN_ID, {0}}};
static const char *const lang_env[] = {"LANG=C"};
static const char *const bad_env[] = {"=C"};
static const char long_name[] = "aaaaaaaaaa" "aaaaaaaaaa" "aaaaaaaaaa" "aaaaaaaaaa" "aaaaaaaaaa" "aaaaaaaaaa" "aaaaa";

static uint64_t fixed_now(void *ctx) {
    (void)ctx;
    return 1000u;
}

static const ports_clock_ops_t clock_ops = {fixed_now};

static int64_t open_none(void *ctx, const char *handle, size_t len) {
    (void)ctx;
    (void)handle;
    (void)len;
    return -1;
}

static void close_none(void *ctx, int64_t descriptor) {
    (void)ctx;
    (void)descriptor;
}

static const procd_dirs_ops none_dirs_ops = {open_none, close_none};
static const procd_scan_ops real_scan_ops = {pproc_scan_libc};

static procd_config base_config(void) {
    rows[0] = (procd_program){.name = "echo", .path = "/sim/bin/echo", .templates = run_args,
                              .environment = lang_env, .template_count = 1u, .env_count = 1u};
    rows[1] = (procd_program){.name = "hang", .path = "/sim/bin/hang", .nproc_limit = 16u, .cpu_default_ms = 2000u,
                              .mem_default_bytes = 1073741824u, .untrusted = true};
    procd_kinds kinds = {0u, EV_SCOPE_KINDS + 2u, EV_SCOPE_KINDS + 3u, EV_SCOPE_KINDS + 4u, EV_SCOPE_KINDS + 5u,
                         EV_SCOPE_KINDS + 6u, EV_SCOPE_KINDS + 7u, EV_SCOPE_KINDS + 8u, EV_SCOPE_KINDS + 9u,
                         EV_SCOPE_KINDS + 10u, EV_SCOPE_KINDS + 11u};
    return (procd_config){.host = &host, .mono = {&clock_ops, NULL}, .sys = &pproc_sys_libc,
                          .dirs = {&none_dirs_ops, NULL}, .store = &store, .programs = rows,
                          .work_root = "/work", .kinds = kinds, .program_count = 2u};
}

static bool refuses(const procd_config *config) {
    bool refused = !procd_init(&driver, config);
    return refused && !driver.ready && driver.config.host == NULL;
}

static void t_a_valid_config_is_accepted(ctest_t *test) {
    procd_config config = base_config();
    CHECK(test, procd_init(&driver, &config));
    drv port = procd_driver(&driver);
    CHECK(test, port.ops->report == NULL);
    CHECK_EQ_U64(test, port.watch_max, 0u);
    CHECK_EQ_U64(test, port.ops->idle_ms(port.self), UINT32_MAX);
    CHECK_EQ_U64(test, procd_active(&driver), 0u);
    CHECK_EQ_U64(test, driver.config.kill_grace_ms, 5000u);
    CHECK_EQ_U64(test, driver.config.drain_grace_ms, 1000u);
    CHECK_EQ_U64(test, driver.config.poll_ms, 50u);
    CHECK_EQ_U64(test, driver.config.run_limit, 4u);
    CHECK_EQ_U64(test, driver.config.flush_ms, 2000u);
    CHECK(test, procd_run_of(&driver, 7u) == NULL);
    config.watches = true;
    CHECK(test, procd_init(&driver, &config));
    port = procd_driver(&driver);
    CHECK(test, port.ops->report != NULL);
    CHECK_EQ_U64(test, port.watch_max, 24u);
    CHECK(test, !procd_init(&driver, NULL));
    CHECK(test, !procd_init(NULL, &config));
}

static void t_rows_are_checked_at_init(ctest_t *test) {
    procd_config config = base_config();
    config.program_count = 0u;
    CHECK(test, refuses(&config));
    config = base_config();
    config.program_count = PROCD_PROGRAMS_MAX + 1u;
    CHECK(test, refuses(&config));
    config = base_config();
    rows[1].name = "echo";
    CHECK(test, refuses(&config));
    config = base_config();
    rows[1].name = "-hang";
    CHECK(test, refuses(&config));
    config = base_config();
    rows[1].name = long_name;
    CHECK(test, refuses(&config));
    config = base_config();
    rows[1].path = "sim/bin/hang";
    CHECK(test, refuses(&config));
    config = base_config();
    rows[1].path = "/sim/../hang";
    CHECK(test, refuses(&config));
    config = base_config();
    rows[1].cpu_default_ms = 0u;
    CHECK(test, refuses(&config));
}

static void t_templates_and_environment_are_checked_at_init(ctest_t *test) {
    procd_config config = base_config();
    rows[1].template_count = 1u;
    CHECK(test, refuses(&config));
    config = base_config();
    rows[0].environment = bad_env;
    CHECK(test, refuses(&config));
    config = base_config();
    spoilt[0] = (procd_template){"--at=", NULL, PROCD_SLOT_PATH, PROCD_FROM_RUN_ID, {0}};
    rows[1] = (procd_program){.name = "hang", .path = "/sim/bin/hang", .templates = spoilt, .template_count = 1u};
    CHECK(test, refuses(&config));
    spoilt[0] = (procd_template){NULL, NULL, PROCD_SLOT_NONE, PROCD_FROM_REQUEST, {0}};
    CHECK(test, refuses(&config));
    spoilt[0] = (procd_template){"a\nb", NULL, PROCD_SLOT_NONE, PROCD_FROM_REQUEST, {0}};
    CHECK(test, refuses(&config));
    spoilt[0] = (procd_template){"--x=", NULL, 4u, PROCD_FROM_REQUEST, {0}};
    CHECK(test, refuses(&config));
    spoilt[0] = (procd_template){"--x", NULL, PROCD_SLOT_NONE, PROCD_FROM_REQUEST, {0}};
    CHECK(test, procd_init(&driver, &config));
}

static void t_kinds_and_ports_are_checked_at_init(ctest_t *test) {
    procd_config config = base_config();
    config.host = NULL;
    CHECK(test, refuses(&config));
    config = base_config();
    config.mono.ops = NULL;
    CHECK(test, refuses(&config));
    config = base_config();
    config.sys = NULL;
    CHECK(test, refuses(&config));
    config = base_config();
    config.dirs.ops = NULL;
    CHECK(test, refuses(&config));
    config = base_config();
    config.kinds.system = 16u;
    CHECK(test, refuses(&config));
    config = base_config();
    config.kinds.exited = config.kinds.started;
    CHECK(test, refuses(&config));
    config = base_config();
    config.kinds.unknown = 5u;
    CHECK(test, refuses(&config));
    config = base_config();
    config.store = NULL;
    CHECK(test, refuses(&config));
}

static void t_a_folder_port_with_a_gap_is_refused(ctest_t *test) {
    procd_config config = base_config();
    const procd_dirs_ops whole = *config.dirs.ops;
    procd_dirs_ops without_open = whole;
    without_open.open_dir = NULL;
    config.dirs.ops = &without_open;
    CHECK(test, refuses(&config));
    procd_dirs_ops without_close = whole;
    without_close.close_dir = NULL;
    config.dirs.ops = &without_close;
    CHECK(test, refuses(&config));
    config.dirs.ops = &whole;
    CHECK(test, procd_init(&driver, &config));
}

static void t_graces_and_root_are_checked_at_init(ctest_t *test) {
    procd_config config = base_config();
    config.kill_grace_ms = 60001u;
    CHECK(test, refuses(&config));
    config = base_config();
    config.drain_grace_ms = 60001u;
    CHECK(test, refuses(&config));
    config = base_config();
    config.poll_ms = 1001u;
    CHECK(test, refuses(&config));
    config = base_config();
    config.work_root = "work";
    CHECK(test, refuses(&config));
    config = base_config();
    config.work_root = "/a/../b";
    CHECK(test, refuses(&config));
    config = base_config();
    config.run_limit = PROCD_RUNS_MAX;
    CHECK(test, procd_init(&driver, &config));
    config.run_limit = PROCD_RUNS_MAX + 1u;
    CHECK(test, refuses(&config));
    config = base_config();
    config.flush_ms = 60001u;
    CHECK(test, refuses(&config));
    config = base_config();
    config.kill_grace_ms = 60000u;
    CHECK(test, procd_init(&driver, &config));
    CHECK_EQ_U64(test, driver.config.kill_grace_ms, 60000u);
}

static void t_values_are_checked_by_type(ctest_t *test) {
    CHECK_EQ_U64(test, procd_ident_ok("run-7.a_b", 9u), 1u);
    CHECK_EQ_U64(test, procd_ident_ok("", 0u), 0u);
    CHECK_EQ_U64(test, procd_ident_ok("-x", 2u), 0u);
    CHECK_EQ_U64(test, procd_ident_ok("a b", 3u), 0u);
    CHECK_EQ_U64(test, procd_uint_ok("18446744073709551615", 20u), 1u);
    CHECK_EQ_U64(test, procd_uint_ok("123456789012345678901", 21u), 0u);
    CHECK_EQ_U64(test, procd_uint_ok("1x", 2u), 0u);
    CHECK_EQ_U64(test, procd_uint_ok("", 0u), 0u);
    CHECK_EQ_U64(test, procd_path_ok("work/one/.git", 13u), 1u);
    CHECK_EQ_U64(test, procd_path_ok("/abs", 4u), 0u);
    CHECK_EQ_U64(test, procd_path_ok("a//b", 4u), 0u);
    CHECK_EQ_U64(test, procd_path_ok("a/../b", 6u), 0u);
    CHECK_EQ_U64(test, procd_path_ok("a/.", 3u), 0u);
    CHECK_EQ_U64(test, procd_path_ok("a/", 2u), 0u);
    CHECK_EQ_U64(test, procd_path_ok("a b", 3u), 0u);
    CHECK_EQ_U64(test, procd_ident_ok("caf\xc3\xa9", 5u), 0u);
}

static void t_an_instance_key_is_checked_at_init(ctest_t *test) {
    procd_config config = base_config();
    config.instance = "kitkey01";
    CHECK(test, refuses(&config));
    config.scan = &real_scan_ops;
    CHECK(test, procd_init(&driver, &config));
    config.instance = "";
    CHECK(test, refuses(&config));
    config.instance = "kit-key";
    CHECK(test, refuses(&config));
    config.instance = "abcdefghijklmnopqrstuvwxyzABCDEFG";
    CHECK(test, refuses(&config));
    config.instance = "abcdefghijklmnopqrstuvwxyzABCDEF";
    CHECK(test, procd_init(&driver, &config));
    config.instance = NULL;
    config.scan = NULL;
    CHECK(test, procd_init(&driver, &config));
}

CTEST_SUITE("procd_rows",
            {"a_valid_config_is_accepted", t_a_valid_config_is_accepted},
            {"rows_are_checked_at_init", t_rows_are_checked_at_init},
            {"templates_and_environment_are_checked_at_init", t_templates_and_environment_are_checked_at_init},
            {"kinds_and_ports_are_checked_at_init", t_kinds_and_ports_are_checked_at_init},
            {"a_folder_port_with_a_gap_is_refused", t_a_folder_port_with_a_gap_is_refused},
            {"graces_and_root_are_checked_at_init", t_graces_and_root_are_checked_at_init},
            {"values_are_checked_by_type", t_values_are_checked_by_type},
            {"an_instance_key_is_checked_at_init", t_an_instance_key_is_checked_at_init})
