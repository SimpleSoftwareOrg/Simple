#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keybook/tests/keybook_bench.h"

enum { ROW_ONE = 56, ROW_TWO = 2236, SLOT_NOW = 68, SUM_AT = 69816, TORN_STEP = 977 };

static const uint8_t salt[32] = {2};
static uint8_t older[KEYBOOK_FILE_BYTES];
static uint8_t newer[KEYBOOK_FILE_BYTES];
static uint8_t torn[KEYBOOK_FILE_BYTES];

static void open_saved(ctest_t *test) {
    CHECK_EQ_I64(test, keybook_new(keybook_bench_book(), salt), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-one"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-two"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_set("OTHER_TOKEN", "invented-other"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_save(), KEYBOOK_OK);
}

static keybook_rc read_file(size_t len) { return keybook_read(keybook_bench_other(), keybook_bench_file(), len); }

static keybook_rc read_resealed(void) {
    keybook_bench_reseal(keybook_bench_file());
    return read_file(KEYBOOK_FILE_BYTES);
}

static keybook_rc read_damaged(ctest_t *test, size_t offset, uint8_t byte) {
    open_saved(test);
    keybook_bench_file()[offset] = byte;
    return read_resealed();
}

static void t_a_written_book_is_read_back_equal(ctest_t *test) {
    open_saved(test);
    CHECK_EQ_I64(test, read_file(KEYBOOK_FILE_BYTES), KEYBOOK_OK);
    CHECK(test, memcmp(keybook_bench_other(), keybook_bench_book(), sizeof(keybook)) == 0);
}

static void t_the_same_book_gives_the_same_bytes_in_a_fixed_layout(ctest_t *test) {
    open_saved(test);
    memcpy(older, keybook_bench_file(), sizeof older);
    CHECK_EQ_I64(test, keybook_bench_save(), KEYBOOK_OK);
    CHECK(test, memcmp(older, keybook_bench_file(), sizeof older) == 0);
    CHECK_EQ_U64(test, KEYBOOK_FILE_BYTES, 69848);
    CHECK_EQ_MEM(test, older, 16, "SKEYBOOK\1\0\0\0\2\0\0\0", 16);
    CHECK_EQ_U64(test, older[16], 3);
    CHECK_EQ_U64(test, older[24], 2);
    CHECK_EQ_U64(test, older[ROW_ONE], 10);
    CHECK_EQ_MEM(test, older + ROW_ONE + 4, 10, "DEMO_TOKEN", 10);
    CHECK_EQ_U64(test, older[ROW_ONE + SLOT_NOW], 7);
    CHECK_EQ_MEM(test, older + ROW_ONE + SLOT_NOW + 32, 12, "invented-two", 12);
}

static void t_write_refuses_a_small_buffer_and_a_damaged_book(ctest_t *test) {
    size_t len = 5;
    open_saved(test);
    memset(keybook_bench_file(), 0, KEYBOOK_FILE_BYTES);
    CHECK_EQ_I64(test, keybook_write(keybook_bench_book(), keybook_bench_file(), 69847, &len), KEYBOOK_SHORT);
    CHECK_EQ_U64(test, len, 0);
    CHECK_EQ_U64(test, keybook_bench_file()[0], 0);
    keybook_bench_book()->rows[0].current.stamp.len = 1025;
    CHECK_EQ_I64(test, keybook_bench_save(), KEYBOOK_BAD_BOOK);
    keybook_bench_book()->count = 33;
    CHECK_EQ_I64(test, keybook_bench_save(), KEYBOOK_BAD_BOOK);
    CHECK_EQ_I64(test, keybook_write(NULL, keybook_bench_file(), KEYBOOK_FILE_BYTES, &len), KEYBOOK_BAD_ARG);
}

static void t_a_short_or_long_read_is_refused(ctest_t *test) {
    static const size_t lengths[] = {0, 1, 8, 55, 56, 2236, 69815, 69816, 69847, 69849};
    open_saved(test);
    for (size_t index = 0; index < sizeof lengths / sizeof lengths[0]; index++) {
        CHECK_EQ_I64(test, read_file(lengths[index]), KEYBOOK_BAD_SIZE);
    }
    CHECK(test, keybook_bench_blank(keybook_bench_other()));
    CHECK_EQ_I64(test, keybook_read(NULL, keybook_bench_file(), 1), KEYBOOK_BAD_ARG);
}

static void t_magic_version_and_sum_are_checked(ctest_t *test) {
    CHECK_EQ_I64(test, read_damaged(test, 0, 'X'), KEYBOOK_BAD_MAGIC);
    CHECK_EQ_I64(test, read_damaged(test, 8, 2), KEYBOOK_BAD_VERSION);
    open_saved(test);
    keybook_bench_file()[SUM_AT] ^= 1u;
    CHECK_EQ_I64(test, read_file(KEYBOOK_FILE_BYTES), KEYBOOK_BAD_SUM);
    open_saved(test);
    keybook_bench_file()[ROW_ONE + SLOT_NOW + 32] ^= 1u;
    CHECK_EQ_I64(test, read_file(KEYBOOK_FILE_BYTES), KEYBOOK_BAD_SUM);
    CHECK(test, keybook_bench_blank(keybook_bench_other()));
}

static void t_a_length_above_its_maximum_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, read_damaged(test, 12, 33), KEYBOOK_BAD_ROW);
    CHECK_EQ_I64(test, read_damaged(test, ROW_ONE, 65), KEYBOOK_BAD_ROW);
    CHECK_EQ_I64(test, read_damaged(test, ROW_ONE + SLOT_NOW + 29, 5), KEYBOOK_BAD_ROW);
    CHECK_EQ_I64(test, read_damaged(test, ROW_ONE + SLOT_NOW + 31, 0xFF), KEYBOOK_BAD_ROW);
    CHECK(test, keybook_bench_blank(keybook_bench_other()));
}

static void t_bytes_after_a_value_or_name_or_row_must_be_zero(ctest_t *test) {
    CHECK_EQ_I64(test, read_damaged(test, ROW_ONE + SLOT_NOW + 32 + 12, 'x'), KEYBOOK_BAD_ROW);
    CHECK_EQ_I64(test, read_damaged(test, ROW_ONE + SLOT_NOW + 32 + 1023, 'x'), KEYBOOK_BAD_ROW);
    CHECK_EQ_I64(test, read_damaged(test, ROW_ONE + 4 + 10, 'X'), KEYBOOK_BAD_ROW);
    CHECK_EQ_I64(test, read_damaged(test, ROW_TWO + 2180 + 4, 'X'), KEYBOOK_BAD_ROW);
    CHECK_EQ_I64(test, read_damaged(test, SUM_AT - 1, 1), KEYBOOK_BAD_ROW);
}

static void t_an_impossible_stamp_or_name_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, read_damaged(test, ROW_ONE + SLOT_NOW + 24, 3), KEYBOOK_BAD_ROW);
    CHECK_EQ_I64(test, read_damaged(test, ROW_ONE + SLOT_NOW + 24, 0), KEYBOOK_BAD_ROW);
    CHECK_EQ_I64(test, read_damaged(test, ROW_ONE + SLOT_NOW + 16, 4), KEYBOOK_BAD_ROW);
    CHECK_EQ_I64(test, read_damaged(test, ROW_ONE + 4, 'd'), KEYBOOK_BAD_ROW);
}

static void t_a_repeated_name_is_refused(ctest_t *test) {
    open_saved(test);
    memcpy(keybook_bench_file() + ROW_TWO, keybook_bench_file() + ROW_ONE, ROW_TWO - ROW_ONE);
    CHECK_EQ_I64(test, read_resealed(), KEYBOOK_NAME_TWICE);
    CHECK(test, keybook_bench_blank(keybook_bench_other()));
}

static void t_a_torn_write_reads_as_old_new_or_refused(ctest_t *test) {
    open_saved(test);
    memcpy(older, keybook_bench_file(), sizeof older);
    CHECK_EQ_I64(test, keybook_bench_set("DEMO_TOKEN", "invented-three"), KEYBOOK_OK);
    CHECK_EQ_I64(test, keybook_bench_save(), KEYBOOK_OK);
    memcpy(newer, keybook_bench_file(), sizeof newer);
    for (size_t cut = 0; cut < KEYBOOK_FILE_BYTES; cut += TORN_STEP) {
        memcpy(torn, older, sizeof torn);
        memcpy(torn, newer, cut);
        bool whole = memcmp(torn, older, sizeof torn) == 0 || memcmp(torn, newer, sizeof torn) == 0;
        keybook_rc found = keybook_read(keybook_bench_other(), torn, sizeof torn);
        CHECK_EQ_I64(test, found, whole ? KEYBOOK_OK : KEYBOOK_BAD_SUM);
    }
}

CTEST_SUITE("keybook_file",
    {"a_written_book_is_read_back_equal", t_a_written_book_is_read_back_equal},
    {"the_same_book_gives_the_same_bytes_in_a_fixed_layout", t_the_same_book_gives_the_same_bytes_in_a_fixed_layout},
    {"write_refuses_a_small_buffer_and_a_damaged_book", t_write_refuses_a_small_buffer_and_a_damaged_book},
    {"a_short_or_long_read_is_refused", t_a_short_or_long_read_is_refused},
    {"magic_version_and_sum_are_checked", t_magic_version_and_sum_are_checked},
    {"a_length_above_its_maximum_is_refused", t_a_length_above_its_maximum_is_refused},
    {"bytes_after_a_value_or_name_or_row_must_be_zero", t_bytes_after_a_value_or_name_or_row_must_be_zero},
    {"an_impossible_stamp_or_name_is_refused", t_an_impossible_stamp_or_name_is_refused},
    {"a_repeated_name_is_refused", t_a_repeated_name_is_refused},
    {"a_torn_write_reads_as_old_new_or_refused", t_a_torn_write_reads_as_old_new_or_refused})
