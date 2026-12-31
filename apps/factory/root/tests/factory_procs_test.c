#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/app/factory_app.h"
#include "apps/factory/root/factory_procs.h"
#include "ctest/ctest.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/factory_work/run/catalog/run_catalog.h"

enum { KEY_ROOM = 17, FS_ROOM = 65536, FS_FILES = 4, FS_DATA = 4096 };

static _Alignas(16) unsigned char fs_room[FS_ROOM];
static simfs_t files;
static uint32_t fills;
static root_wiring wiring;

static ports_random_err_t fake_fill(void *ctx, void *buf, size_t len) {
    unsigned char *bytes = buf;
    (void)ctx;
    for (size_t index = 0; index < len; index++) bytes[index] = (unsigned char)index;
    fills++;
    return PORTS_RANDOM_OK;
}

static const ports_random_ops_t fake_random_ops = {.fill = fake_fill};

static bool key_file_holds(const char *text) {
    ports_kfs_t data = simfs_port(&files);
    core_str_t name = core_str_from_cstr("proc.key");
    core_str_t bytes = core_str_from_cstr(text);
    return data.ops->replace(data.ctx, name, (ports_bytes_t){bytes.ptr, bytes.len}, FACTORY_KEY_MODE) == PORTS_KFS_OK;
}

static void t_the_key_is_made_once_and_kept(ctest_t *test) {
    ports_random_t chance = {.ops = &fake_random_ops, .ctx = NULL};
    char key[KEY_ROOM];
    uint16_t mode = 0;
    uint64_t steps;
    CHECK(test, simfs_init(&files, (simfs_storage){fs_room, sizeof fs_room}, FS_FILES, FS_DATA));
    fills = 0;
    CHECK(test, factory_procs_key(key, simfs_port(&files), chance));
    CHECK_EQ_STR(test, key, "ABCDEFGHIJKLMNOP");
    CHECK(test, simfs_mode(&files, core_str_from_cstr("proc.key"), &mode));
    CHECK_EQ_U64(test, mode, FACTORY_KEY_MODE);
    steps = simfs_steps(&files);
    memset(key, 0, sizeof key);
    CHECK(test, factory_procs_key(key, simfs_port(&files), chance));
    CHECK_EQ_STR(test, key, "ABCDEFGHIJKLMNOP");
    CHECK_EQ_U64(test, simfs_steps(&files), steps);
    CHECK_EQ_U64(test, fills, 1u);
}

static void t_a_damaged_key_is_refused(ctest_t *test) {
    ports_random_t chance = {.ops = &fake_random_ops, .ctx = NULL};
    char key[KEY_ROOM];
    CHECK(test, simfs_init(&files, (simfs_storage){fs_room, sizeof fs_room}, FS_FILES, FS_DATA));
    CHECK(test, key_file_holds("ABC-EFGHIJKLMNOP"));
    CHECK(test, !factory_procs_key(key, simfs_port(&files), chance));
    CHECK(test, key_file_holds("ABCDEFGHIJKLMNOPQR"));
    CHECK(test, !factory_procs_key(key, simfs_port(&files), chance));
    CHECK(test, key_file_holds("ABCDEFGHIJKLMNOP"));
    CHECK(test, factory_procs_key(key, simfs_port(&files), chance));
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
            {"the_key_is_made_once_and_kept", t_the_key_is_made_once_and_kept},
            {"a_damaged_key_is_refused", t_a_damaged_key_is_refused},
            {"the_wire_binds_both_outlets_and_one_blob_row", t_the_wire_binds_both_outlets_and_one_blob_row})
