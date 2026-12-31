#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/bookcopy/tests/bookcopy_kit.h"
#include "lib/fmt/sha256/sha256.h"

enum { SMALL_BYTES = 5000, SHORT_WAIT_MS = 2000, RECORD_BYTES = 136 };

typedef struct raw_record {
    char magic[8];
    bookcopy_book now;
    bookcopy_book before;
    uint8_t digest[BOOKCOPY_DIGEST_BYTES];
} raw_record;

static bookcopy_kit kit;
static unsigned char bytes_one[SMALL_BYTES];
static unsigned char bytes_two[SMALL_BYTES];
static unsigned char large_bytes[BOOKCOPY_BOOK_BYTES + 1u];
static unsigned char strange_bytes[16] = {'s', 't', 'r', 'a', 'n', 'g', 'e', '-', 'b', 'o', 'o', 'k', '-', '1', '2', '3'};

static bool write_file(const char *name, const void *bytes, size_t count) {
    ports_kfs_t files = simfs_port(&kit.disks[1]);
    return files.ops->replace(files.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes, count}, 0600) == PORTS_KFS_OK;
}

static bool write_record(const bookcopy_book *now, const bookcopy_book *before, bool corrupt) {
    raw_record record = {.magic = {'b', 'o', 'o', 'k', 'c', 'o', 'p', 'y'}};
    record.now = *now;
    if (before != NULL) record.before = *before;
    if (!sha256_of(&record, offsetof(raw_record, digest), record.digest)) return false;
    if (corrupt) record.digest[0] ^= 1u;
    return write_file("keybook.number", &record, sizeof record);
}

static bool run_until_done(uint32_t limit_ms) {
    for (uint32_t step = 0; step < limit_ms; step++) {
        bookcopy_kit_step(&kit);
        if (bookcopy_sender_waiting(&kit.sender) == 0u && kit.event_count >= kit.receiver_count) return true;
    }
    return false;
}

static void check_record_cases(ctest_t *test, const bookcopy_book *one, const bookcopy_book *two) {
    CHECK(test, bookcopy_kit_init(&kit, 1, 1));
    CHECK(test, bookcopy_kit_open_receiver(&kit, 0));
    CHECK_EQ_U64(test, kit.receivers[0].held.number, 0);
    CHECK(test, write_file("keybook", bytes_one, SMALL_BYTES));
    CHECK(test, write_record(one, NULL, false));
    CHECK(test, bookcopy_kit_open_receiver(&kit, 0));
    CHECK_EQ_U64(test, kit.receivers[0].held.number, 1);
    CHECK(test, write_record(two, one, false));
    CHECK(test, bookcopy_kit_open_receiver(&kit, 0));
    CHECK_EQ_U64(test, kit.receivers[0].held.number, 1);
    CHECK(test, write_file("keybook", bytes_two, SMALL_BYTES));
    CHECK(test, bookcopy_kit_open_receiver(&kit, 0));
    CHECK_EQ_U64(test, kit.receivers[0].held.number, 2);
}

static void check_strange_and_dead(ctest_t *test, const bookcopy_book *one) {
    CHECK(test, bookcopy_kit_init(&kit, 1, 2));
    CHECK(test, write_file("keybook", strange_bytes, sizeof strange_bytes));
    CHECK(test, bookcopy_kit_open_receiver(&kit, 0));
    CHECK_EQ_U64(test, kit.receivers[0].held.number, 0);
    CHECK(test, kit.receivers[0].has_file);
    CHECK(test, bookcopy_kit_init(&kit, 1, 3));
    CHECK(test, write_record(one, NULL, false));
    CHECK(test, bookcopy_kit_open_receiver(&kit, 0));
    CHECK_EQ_U64(test, kit.receivers[0].held.number, 0);
    CHECK(test, simfs_fault(&kit.disks[1], &(simfs_fault_t){SIMFS_FAULT_DIE, 1}));
    CHECK_EQ_I64(test, simfs_remove(&kit.disks[1], core_str_from_cstr("keybook.number")), PORTS_KFS_E_IO);
    CHECK(test, !bookcopy_kit_open_receiver(&kit, 0));
}

static void t_what_a_start_finds(ctest_t *test) {
    bookcopy_book one = {0};
    bookcopy_book two = {0};
    CHECK(test, bookcopy_kit_make(&one, bytes_one, SMALL_BYTES, 1));
    one.number = 1;
    CHECK(test, bookcopy_kit_make(&two, bytes_two, SMALL_BYTES, 2));
    two.number = 2;
    check_record_cases(test, &one, &two);
    CHECK(test, write_record(&two, &one, true));
    CHECK(test, bookcopy_kit_open_receiver(&kit, 0));
    CHECK_EQ_U64(test, kit.receivers[0].held.number, 0);
    check_strange_and_dead(test, &one);
}

static void t_a_strange_book_is_kept(ctest_t *test) {
    size_t count = 0;
    CHECK(test, bookcopy_kit_init(&kit, 1, 1));
    CHECK(test, write_file("keybook", strange_bytes, sizeof strange_bytes));
    CHECK(test, bookcopy_kit_open_receiver(&kit, 0));
    CHECK(test, bookcopy_kit_offer(&kit, SMALL_BYTES, 2, 2));
    CHECK(test, run_until_done(SHORT_WAIT_MS));
    CHECK_EQ_I64(test, bookcopy_kit_read(&kit, 1, "keybook", &count), PORTS_KFS_OK);
    CHECK(test, count == SMALL_BYTES && bookcopy_kit_same_bytes(kit.check_buf, SMALL_BYTES, 2));
    CHECK_EQ_I64(test, bookcopy_kit_read(&kit, 1, "keybook.before", &count), PORTS_KFS_OK);
    CHECK(test, count == sizeof strange_bytes && memcmp(kit.check_buf, strange_bytes, sizeof strange_bytes) == 0);
}

static void t_a_record_that_is_too_long_counts_as_none(ctest_t *test) {
    bookcopy_book one = {0};
    size_t count = 0;
    CHECK(test, bookcopy_kit_make(&one, bytes_one, SMALL_BYTES, 1));
    one.number = 1;
    CHECK(test, bookcopy_kit_init(&kit, 1, 1));
    CHECK(test, write_file("keybook", bytes_one, SMALL_BYTES));
    CHECK(test, write_record(&one, NULL, false));
    CHECK_EQ_I64(test, bookcopy_kit_read(&kit, 1, "keybook.number", &count), PORTS_KFS_OK);
    CHECK_EQ_U64(test, count, RECORD_BYTES);
    kit.check_buf[RECORD_BYTES] = 0;
    CHECK(test, write_file("keybook.number", kit.check_buf, RECORD_BYTES + 1u));
    CHECK(test, bookcopy_kit_open_receiver(&kit, 0));
    CHECK_EQ_U64(test, kit.receivers[0].held.number, 0);
    CHECK(test, kit.receivers[0].has_file);
}

static void t_a_file_larger_than_a_book_stops_the_start(ctest_t *test) {
    size_t count = 0;
    CHECK(test, bookcopy_kit_init(&kit, 1, 1));
    CHECK(test, write_file("keybook", large_bytes, sizeof large_bytes));
    CHECK(test, !bookcopy_kit_open_receiver(&kit, 0));
    CHECK(test, !kit.receivers[0].ready);
    CHECK_EQ_I64(test, bookcopy_kit_read(&kit, 1, "keybook", &count), PORTS_KFS_E_TOO_BIG);
    CHECK(test, write_file("keybook", large_bytes, sizeof large_bytes - 1u));
    CHECK(test, bookcopy_kit_open_receiver(&kit, 0));
    CHECK_EQ_U64(test, kit.receivers[0].held.number, 0);
    CHECK(test, kit.receivers[0].has_file);
}

CTEST_SUITE("bookcopy_open",
            {"what_a_start_finds", t_what_a_start_finds},
            {"a_strange_book_is_kept", t_a_strange_book_is_kept},
            {"a_record_that_is_too_long_counts_as_none", t_a_record_that_is_too_long_counts_as_none},
            {"a_file_larger_than_a_book_stops_the_start", t_a_file_larger_than_a_book_stops_the_start})
