#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobcopy/tests/blobcopy_kit.h"

static unsigned char death_digest[LISTFRAME_DIGEST_BYTES];

static void check_good_name_whole(ctest_t *test) {
    char hex[65];
    size_t size = 0;
    ports_kfs_t docs = simfs_port(&blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].disks[BLOBCOPY_KIT_DOCS]);
    ports_kfs_err_t said;
    blobcopy_kit_hex(hex, death_digest);
    said = docs.ops->read_all(docs.ctx, core_str_from_cstr(hex), (ports_room_t){NULL, 0u}, &size);
    CHECK(test, said == PORTS_KFS_E_NOT_FOUND || (said == PORTS_KFS_E_TOO_BIG && size == 100000u));
}

static void run_one_death(ctest_t *test, uint32_t disk_id, uint64_t step, uint64_t expected_parts) {
    simfs_t *disk = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].disks[disk_id];
    simfs_fault_t die = {SIMFS_FAULT_DIE, step};
    blobcopy *copy = &blobcopy_kit_world.sides[BLOBCOPY_KIT_COPY].copy;
    blobcopy_kit_reset();
    CHECK(test, blobcopy_kit_file(BLOBCOPY_KIT_LEAD, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){100000u, 2u}, death_digest));
    (void)blobcopy_kit_add_blob(BLOBCOPY_KIT_LIST_ONE, death_digest, 100000u, IO_STORED_OK);
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    CHECK(test, simfs_fault(disk, &die));
    blobcopy_kit_rounds(30u);
    CHECK(test, simfs_revive(disk));
    check_good_name_whole(test);
    CHECK(test, blobcopy_kit_restart(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_ROOM_BYTES));
    (void)blobcopy_source(copy, BLOBCOPY_KIT_LIST_ONE, 1u);
    blobcopy_kit_clear_stats();
    blobcopy_kit_walk(BLOBCOPY_KIT_COPY);
    blobcopy_kit_rounds(30u);
    CHECK_EQ_U64(test, blobcopy_kit_world.parts_sent, expected_parts);
    CHECK(test, blobcopy_kit_equal(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_DOCS, (blobcopy_kit_spec){100000u, 2u}, death_digest));
    CHECK(test, blobcopy_kit_empty_disk(BLOBCOPY_KIT_COPY, BLOBCOPY_KIT_PARTS));
}

static void t_a_death_at_every_file_step_leaves_no_half_file_under_a_good_name(ctest_t *test) {
    const uint64_t parts_expected[7] = {26u, 26u, 11u, 11u, 1u, 0u, 0u};
    const uint64_t docs_expected[4] = {1u, 1u, 1u, 0u};
    for (uint32_t step = 0; step < 7u; step++) {
        run_one_death(test, BLOBCOPY_KIT_PARTS, step + 1u, parts_expected[step]);
    }
    for (uint32_t step = 0; step < 4u; step++) {
        run_one_death(test, BLOBCOPY_KIT_DOCS, step + 1u, docs_expected[step]);
    }
}

CTEST_SUITE("blobcopy_death",
            {"a_death_at_every_file_step_leaves_no_half_file_under_a_good_name", t_a_death_at_every_file_step_leaves_no_half_file_under_a_good_name})
