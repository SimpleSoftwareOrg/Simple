#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_procs.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum { MADE_MAX = 8, PATH_ROOM = 64, OPENED_FD = 7, FILE_ROOM = 32, KEY_ROOM = 17, LONG_KEY = 18, BAD_AT = 3 };

static char made[MADE_MAX][PATH_ROOM];
static uint32_t made_count;
static char opened[PATH_ROOM];
static uint32_t closed_count;
static char file[FILE_ROOM];
static size_t file_len;
static bool file_present;
static uint32_t writes;
static uint32_t fills;
static root_wiring wiring;

static void keep_path(char *into, const char *path) {
    size_t len = strlen(path);
    if (len >= PATH_ROOM) len = PATH_ROOM - 1u;
    memcpy(into, path, len);
    into[len] = 0;
}

static int64_t fake_mkdir(void *ctx, const char *path, unsigned mode) {
    (void)ctx;
    (void)mode;
    if (made_count < MADE_MAX) keep_path(made[made_count], path);
    made_count++;
    return 0;
}

static int64_t fake_open_dir(void *ctx, const char *path) {
    (void)ctx;
    keep_path(opened, path);
    return OPENED_FD;
}

static int64_t fake_close(void *ctx, int descriptor) {
    (void)ctx;
    (void)descriptor;
    closed_count++;
    return 0;
}

static const posix_fs_sys_t fake_fs = {.open_dir = fake_open_dir, .mkdir = fake_mkdir, .close = fake_close};

static ports_kfs_err_t fake_read_all(void *ctx, core_str_t name, void *buf, size_t cap, size_t *got) {
    (void)ctx;
    (void)name;
    *got = 0;
    if (!file_present) return PORTS_KFS_E_NOT_FOUND;
    *got = file_len;
    if (file_len > cap) return PORTS_KFS_E_TOO_BIG;
    memcpy(buf, file, file_len);
    return PORTS_KFS_OK;
}

static ports_kfs_err_t fake_replace(void *ctx, core_str_t name, const void *bytes, size_t len, uint16_t mode) {
    (void)ctx;
    (void)mode;
    if (len > sizeof file || !core_str_eq(name, core_str_from_cstr("proc.key"))) return PORTS_KFS_E_ARG;
    memcpy(file, bytes, len);
    file_len = len;
    file_present = true;
    writes++;
    return PORTS_KFS_OK;
}

static ports_random_err_t fake_fill(void *ctx, void *buf, size_t len) {
    unsigned char *bytes = buf;
    (void)ctx;
    for (size_t index = 0; index < len; index++) bytes[index] = (unsigned char)index;
    fills++;
    return PORTS_RANDOM_OK;
}

static const ports_kfs_ops_t fake_kfs_ops = {.read_all = fake_read_all, .replace = fake_replace};
static const ports_random_ops_t fake_random_ops = {.fill = fake_fill};

static void t_the_dirs_port_makes_each_level_and_opens_the_last(ctest_t *test) {
    static factory_dirs dirs = {.sys = &fake_fs, .sys_ctx = NULL, .root = "/w"};
    made_count = 0;
    CHECK_EQ_I64(test, factory_dirs_open(&dirs, "runs/1000", 9u), OPENED_FD);
    CHECK_EQ_U64(test, made_count, 3u);
    CHECK_EQ_STR(test, made[0], "/w");
    CHECK_EQ_STR(test, made[1], "/w/runs");
    CHECK_EQ_STR(test, made[2], "/w/runs/1000");
    CHECK_EQ_STR(test, opened, "/w/runs/1000");
    factory_dirs_close(&dirs, OPENED_FD);
    CHECK_EQ_U64(test, closed_count, 1u);
    made_count = 0;
    CHECK(test, factory_dirs_open(&dirs, "", 0u) < 0);
    CHECK(test, factory_dirs_open(&dirs, "/etc", 4u) < 0);
    CHECK_EQ_U64(test, made_count, 0u);
}

static void t_the_key_is_made_once_and_kept(ctest_t *test) {
    ports_kfs_t data = {.ops = &fake_kfs_ops, .ctx = NULL};
    ports_random_t chance = {.ops = &fake_random_ops, .ctx = NULL};
    char key[KEY_ROOM];
    file_present = false;
    writes = 0;
    fills = 0;
    CHECK(test, factory_procs_key(key, data, chance));
    CHECK_EQ_STR(test, key, "ABCDEFGHIJKLMNOP");
    CHECK_EQ_U64(test, writes, 1u);
    memset(key, 0, sizeof key);
    CHECK(test, factory_procs_key(key, data, chance));
    CHECK_EQ_STR(test, key, "ABCDEFGHIJKLMNOP");
    CHECK_EQ_U64(test, writes, 1u);
    CHECK_EQ_U64(test, fills, 1u);
    file[BAD_AT] = '-';
    CHECK(test, !factory_procs_key(key, data, chance));
    file_len = LONG_KEY;
    CHECK(test, !factory_procs_key(key, data, chance));
    CHECK_EQ_U64(test, writes, 1u);
}

static void t_the_wire_binds_both_outlets_and_one_blob_row(ctest_t *test) {
    const root_driver_spec row = factory_procs_row();
    root_wish start = {.system = FACTORY_TASK, .kind = RUN_PROC_START_WANTED, .slot = FACTORY_PROCS_SLOT};
    root_wish kill = {.system = FACTORY_TASK, .kind = RUN_PROC_KILL_WANTED, .slot = FACTORY_PROCS_SLOT};
    root_wish tick = {.system = FACTORY_TASK, .kind = RUN_CLOCK_TICK, .slot = FACTORY_PROCS_SLOT};
    memset(&wiring, 0, sizeof wiring);
    CHECK_EQ_U64(test, row.driver_id, FACTORY_PROCS_DRIVER);
    CHECK_EQ_U64(test, row.slot, FACTORY_PROCS_SLOT);
    CHECK(test, row.start != NULL && row.port != NULL && row.inlet != NULL);
    CHECK(test, row.wire(&wiring, NULL, &start));
    CHECK(test, row.wire(&wiring, NULL, &kill));
    CHECK(test, row.wire(&wiring, NULL, &start));
    CHECK(test, !row.wire(&wiring, NULL, &tick));
    CHECK_EQ_U64(test, wiring.binding_count, 3u);
    CHECK_EQ_U64(test, wiring.bindings[1].kind, RUN_PROC_KILL_WANTED);
    CHECK_EQ_U64(test, wiring.bindings[1].driver, FACTORY_PROCS_SLOT);
    CHECK_EQ_U64(test, wiring.store_count, 1u);
    CHECK_EQ_U64(test, wiring.stores[0].stored_kind, RUN_IO_BLOB_STORED);
    CHECK(test, wiring.stores[0].stored_only);
}

CTEST_SUITE("factory_procs",
            {"the_dirs_port_makes_each_level_and_opens_the_last", t_the_dirs_port_makes_each_level_and_opens_the_last},
            {"the_key_is_made_once_and_kept", t_the_key_is_made_once_and_kept},
            {"the_wire_binds_both_outlets_and_one_blob_row", t_the_wire_binds_both_outlets_and_one_blob_row})
