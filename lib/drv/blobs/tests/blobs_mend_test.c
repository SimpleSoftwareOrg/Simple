#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/drv/blobs/tests/fixture.h"

enum { PART = FIXTURE_PART_BYTES, STREAM = 9, SEED = 21, PARTS = FIXTURE_WRITE_PARTS, TOTAL = PARTS * PART, NAME_TEXT = 2 * IO_HASH_BYTES };

static unsigned char content[TOTAL];
static char name[NAME_TEXT + 1];

static blobs_wanted wanted_of(uint64_t stream, uint32_t bytes) {
    blobs_wanted wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.stream = stream;
    wanted.bytes = bytes;
    wanted.system = INK;
    fx_stream_hash(SEED, TOTAL, wanted.hash);
    return wanted;
}

static bool stored_once(void) {
    blobs_wanted wanted = wanted_of(STREAM, TOTAL);
    fx_reset();
    fx_content(SEED, 0, TOTAL, content);
    memset(name, 0, sizeof name);
    fx_name_of(wanted.hash, name);
    if (!fx_start() || !fx_push_write(INK, STREAM, SEED, PARTS)) return false;
    if (evhost_run(&fx_host, NULL) != EVHOST_OK) return false;
    return fx_file_is(wanted.hash, content, TOTAL);
}

static bool removed(void) {
    ports_kfs_t files = fx_blob_port();
    return files.ops->remove(files.ctx, core_str_from_cstr(name)) == PORTS_KFS_OK && !fx_file_exists(name);
}

static void t_a_held_blob_is_left_alone(ctest_t *test) {
    blobs_wanted wanted = wanted_of(STREAM, TOTAL);
    CHECK(test, stored_once());
    CHECK(test, fx_restart());
    CHECK_EQ_U64(test, blobs_mend(&fx_store, &wanted), BLOBS_HELD);
    CHECK_EQ_U64(test, fx_count_files().finals, 1);
    CHECK(test, fx_file_is(wanted.hash, content, TOTAL));
}

static void t_a_missing_blob_is_rebuilt_from_its_parts(ctest_t *test) {
    blobs_wanted wanted = wanted_of(STREAM, TOTAL);
    CHECK(test, stored_once());
    CHECK(test, removed());
    CHECK(test, fx_restart());
    CHECK_EQ_U64(test, blobs_mend(&fx_store, &wanted), BLOBS_MENDED);
    CHECK(test, fx_file_is(wanted.hash, content, TOTAL));
    CHECK(test, fx_reads_right(wanted.hash, content, TOTAL));
    CHECK_EQ_U64(test, blobs_mend(&fx_store, &wanted), BLOBS_HELD);
}

static void t_a_damaged_blob_is_rebuilt_from_its_parts(ctest_t *test) {
    blobs_wanted wanted = wanted_of(STREAM, TOTAL);
    unsigned char damaged[TOTAL];
    CHECK(test, stored_once());
    memcpy(damaged, content, sizeof damaged);
    damaged[TOTAL / 2] ^= 0x40u;
    CHECK(test, fx_write_file(name, damaged, TOTAL));
    CHECK(test, fx_restart());
    CHECK_EQ_U64(test, blobs_mend(&fx_store, &wanted), BLOBS_MENDED);
    CHECK(test, fx_file_is(wanted.hash, content, TOTAL));
}

static void t_a_blob_whose_parts_are_not_in_the_file_is_lost(ctest_t *test) {
    blobs_wanted other_stream = wanted_of(STREAM + 1u, TOTAL);
    blobs_wanted other_size = wanted_of(STREAM, TOTAL - 1u);
    blobs_wanted other_system = wanted_of(STREAM, TOTAL);
    other_system.system = PAD;
    CHECK(test, stored_once());
    CHECK(test, removed());
    CHECK(test, fx_restart());
    CHECK_EQ_U64(test, blobs_mend(&fx_store, &other_stream), BLOBS_LOST);
    CHECK_EQ_U64(test, blobs_mend(&fx_store, &other_size), BLOBS_LOST);
    CHECK_EQ_U64(test, blobs_mend(&fx_store, &other_system), BLOBS_LOST);
    CHECK(test, !fx_file_exists(name));
}

static void t_a_mend_refuses_what_no_blob_can_be(ctest_t *test) {
    blobs_wanted empty = wanted_of(STREAM, 0);
    blobs_wanted huge = wanted_of(STREAM, BLOBS_BYTES_MAX + 1u);
    CHECK(test, stored_once());
    CHECK_EQ_U64(test, blobs_mend(&fx_store, &empty), BLOBS_LOST);
    CHECK_EQ_U64(test, blobs_mend(&fx_store, &huge), BLOBS_LOST);
    CHECK_EQ_U64(test, blobs_mend(&fx_store, NULL), BLOBS_LOST);
    CHECK_EQ_U64(test, blobs_mend(NULL, &empty), BLOBS_LOST);
}

CTEST_SUITE("blobs_mend",
            {"a_held_blob_is_left_alone", t_a_held_blob_is_left_alone},
            {"a_missing_blob_is_rebuilt_from_its_parts", t_a_missing_blob_is_rebuilt_from_its_parts},
            {"a_damaged_blob_is_rebuilt_from_its_parts", t_a_damaged_blob_is_rebuilt_from_its_parts},
            {"a_blob_whose_parts_are_not_in_the_file_is_lost", t_a_blob_whose_parts_are_not_in_the_file_is_lost},
            {"a_mend_refuses_what_no_blob_can_be", t_a_mend_refuses_what_no_blob_can_be})
