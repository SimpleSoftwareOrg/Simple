#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/outbook/tests/outbook_kit.h"

enum { ROWS = 16, NOW = 100, MUCH_LATER = 1000000 };

static const outbook_place in_memory = OUTBOOK_MEMORY;
static const outbook_place on_disk = OUTBOOK_DISK;
static outbook g_book;

static void put(uint32_t number, outbook_place place, uint64_t used_s) {
    (void)outbook_kit_put(&g_book, outbook_kit_output(number, place, 0, used_s));
}

static outbook_rc put_sized(uint32_t number, outbook_place place, uint64_t used_s, uint64_t size) {
    outbook_output output = outbook_kit_output(number, place, 0, used_s);
    output.size = size;
    return outbook_put(&g_book, &output);
}

static void pin(uint32_t number) {
    outbook_digest digest = outbook_kit_digest(number);
    (void)outbook_pin(&g_book, &digest);
}

static void unpin(uint32_t number) {
    outbook_digest digest = outbook_kit_digest(number);
    (void)outbook_unpin(&g_book, &digest);
}

static void expect(ctest_t *test, const char *orders, uint64_t memory, uint64_t disk) {
    CHECK_EQ_STR(test, outbook_kit_settle(&g_book, NOW), orders);
    CHECK_EQ_U64(test, g_book.held[OUTBOOK_MEMORY], memory);
    CHECK_EQ_U64(test, g_book.held[OUTBOOK_DISK], disk);
}

static void t_the_longest_unused_goes_to_disk(ctest_t *test) {
    outbook_kit_begin(&g_book, ROWS, 250, 1000);
    put(1, in_memory, 30);
    put(2, in_memory, 10);
    put(3, in_memory, 20);
    expect(test, "M2", 200, 100);
    put(4, in_memory, 40);
    put(5, in_memory, 50);
    expect(test, "M3 M1", 200, 300);
}

static void t_the_longest_unused_leaves_the_disk(ctest_t *test) {
    outbook_kit_begin(&g_book, ROWS, 1000, 250);
    put(1, on_disk, 30);
    put(2, on_disk, 10);
    put(3, on_disk, 20);
    expect(test, "D2d", 0, 200);
}

static void t_at_the_limit_nothing_happens(ctest_t *test) {
    outbook_kit_begin(&g_book, ROWS, 300, 300);
    for (uint32_t number = 1; number <= 3; number++) put(number, in_memory, number);
    expect(test, "", 300, 0);
    put_sized(4, in_memory, 9, 1);
    expect(test, "M1", 201, 100);
    outbook_kit_begin(&g_book, ROWS, 300, 300);
    for (uint32_t number = 1; number <= 3; number++) put(number, on_disk, number);
    expect(test, "", 0, 300);
}

static void t_what_just_fits_on_the_disk_goes_there(ctest_t *test) {
    outbook_kit_begin(&g_book, ROWS, 0, 200);
    put(1, in_memory, 1);
    put(2, in_memory, 2);
    expect(test, "M1 M2", 0, 200);
    outbook_kit_begin(&g_book, ROWS, 0, 100);
    put(1, in_memory, 1);
    expect(test, "M1", 0, 100);
}

static void t_a_full_disk_gives_room_first(ctest_t *test) {
    outbook_kit_begin(&g_book, ROWS, 150, 250);
    put(1, on_disk, 10);
    put(2, on_disk, 20);
    put(3, in_memory, 30);
    put(4, in_memory, 40);
    expect(test, "D1d M3", 100, 200);
}

static void t_the_oldest_of_both_goes(ctest_t *test) {
    outbook_kit_begin(&g_book, ROWS, 150, 250);
    put(1, on_disk, 50);
    put(2, on_disk, 60);
    put(3, in_memory, 30);
    put(4, in_memory, 40);
    expect(test, "D3m", 100, 200);
}

static void t_what_fits_on_no_disk_goes(ctest_t *test) {
    outbook_kit_begin(&g_book, ROWS, 150, 250);
    put_sized(1, in_memory, 10, 300);
    put(2, in_memory, 20);
    expect(test, "D1m", 100, 0);
    outbook_kit_begin(&g_book, ROWS, 150, 250);
    put(1, on_disk, 1);
    put_sized(2, in_memory, 10, 300);
    expect(test, "D2m", 0, 100);
}

static void t_a_pinned_output_never_goes(ctest_t *test) {
    outbook_kit_begin(&g_book, ROWS, 0, 0);
    put(1, on_disk, 1);
    put(2, in_memory, 2);
    put(3, on_disk, 3);
    for (uint32_t number = 1; number <= 3; number++) pin(number);
    CHECK_EQ_STR(test, outbook_kit_settle(&g_book, MUCH_LATER), "");
    expect(test, "", 100, 200);
    unpin(2);
    expect(test, "D2m", 0, 200);
    unpin(1);
    pin(1);
    pin(1);
    unpin(1);
    expect(test, "", 0, 200);
}

static void t_a_pinned_disk_makes_no_room(ctest_t *test) {
    outbook_kit_begin(&g_book, ROWS, 150, 250);
    put(1, on_disk, 10);
    put(2, on_disk, 20);
    pin(1);
    pin(2);
    put(3, in_memory, 30);
    put(4, in_memory, 40);
    expect(test, "D3m", 100, 200);
}

static void t_equal_times_go_by_digest(ctest_t *test) {
    outbook_kit_begin(&g_book, ROWS, 0, 10);
    put_sized(3, in_memory, 5, 1);
    put_sized(1, in_memory, 5, 1);
    put_sized(2, in_memory, 5, 1);
    expect(test, "M1 M2 M3", 0, 3);
}

static void t_a_full_table_gives_a_row(ctest_t *test) {
    outbook_kit_begin(&g_book, 3, 1000, 1000);
    put(1, on_disk, 9);
    put(2, in_memory, 8);
    put(3, on_disk, 7);
    CHECK_EQ_U64(test, put_sized(4, in_memory, 20, 100), OUTBOOK_FULL);
    CHECK_EQ_U64(test, put_sized(3, on_disk, 7, 100), OUTBOOK_KNOWN);
    expect(test, "D3d", 100, 100);
    CHECK_EQ_U64(test, put_sized(4, in_memory, 20, 100), OUTBOOK_ADDED);
}

static outbook_kind carry_one(void) {
    outbook_order order;
    if (outbook_next(&g_book, NOW, &order) && !outbook_carried(&g_book, &order)) return OUTBOOK_NOTHING;
    return order.kind;
}

static void t_a_full_table_gives_a_row_only_after_the_moves(ctest_t *test) {
    outbook_kit_begin(&g_book, 3, 150, 1000);
    for (uint32_t number = 1; number <= 3; number++) put(number, in_memory, number);
    CHECK_EQ_U64(test, put_sized(4, in_memory, 20, 100), OUTBOOK_FULL);
    for (uint32_t round = 0; round < 2; round++) {
        CHECK_EQ_U64(test, carry_one(), OUTBOOK_MOVE);
        CHECK_EQ_U64(test, put_sized(4, in_memory, 20, 100), OUTBOOK_FULL);
    }
    CHECK_EQ_U64(test, carry_one(), OUTBOOK_DROP);
    CHECK_EQ_U64(test, put_sized(4, in_memory, 20, 100), OUTBOOK_ADDED);
}

static void t_the_size_has_a_limit(ctest_t *test) {
    outbook_kit_begin(&g_book, ROWS, UINT64_MAX, UINT64_MAX);
    CHECK_EQ_U64(test, put_sized(1, in_memory, 1, UINT64_C(1) << 40), OUTBOOK_ADDED);
    CHECK_EQ_U64(test, put_sized(2, in_memory, 1, (UINT64_C(1) << 40) + 1), OUTBOOK_TOO_LARGE);
    CHECK_EQ_U64(test, g_book.count, 1);
}

static void t_no_table_at_all(ctest_t *test) {
    outbook_memory nothing = {0};
    outbook_digest digest = outbook_kit_digest(1);
    outbook_order order;
    outbook_init(&g_book, &nothing, (uint64_t[OUTBOOK_PLACES]){0, 0});
    CHECK_EQ_U64(test, put_sized(1, in_memory, 1, 100), OUTBOOK_FULL);
    CHECK(test, !outbook_use(&g_book, &digest, 1, 1));
    CHECK(test, !outbook_next(&g_book, NOW, &order));
    CHECK_EQ_U64(test, order.kind, OUTBOOK_NOTHING);
    CHECK_EQ_U64(test, outbook_done(&g_book, 1, &digest, 1), 0);
}

CTEST_SUITE("outbook_limits",
            {"the_longest_unused_goes_to_disk", t_the_longest_unused_goes_to_disk},
            {"the_longest_unused_leaves_the_disk", t_the_longest_unused_leaves_the_disk},
            {"at_the_limit_nothing_happens", t_at_the_limit_nothing_happens},
            {"what_just_fits_on_the_disk_goes_there", t_what_just_fits_on_the_disk_goes_there},
            {"a_full_disk_gives_room_first", t_a_full_disk_gives_room_first},
            {"the_oldest_of_both_goes", t_the_oldest_of_both_goes},
            {"what_fits_on_no_disk_goes", t_what_fits_on_no_disk_goes},
            {"a_pinned_output_never_goes", t_a_pinned_output_never_goes},
            {"a_pinned_disk_makes_no_room", t_a_pinned_disk_makes_no_room},
            {"equal_times_go_by_digest", t_equal_times_go_by_digest},
            {"a_full_table_gives_a_row", t_a_full_table_gives_a_row},
            {"a_full_table_gives_a_row_only_after_the_moves", t_a_full_table_gives_a_row_only_after_the_moves},
            {"the_size_has_a_limit", t_the_size_has_a_limit},
            {"no_table_at_all", t_no_table_at_all})
