#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/outbook/tests/outbook_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { ROWS = 16, SEED = 1135, LATEST_S = 1 << 30 };

static outbook g_book;
static outbook g_book_before;
static outbook_row g_rows_before[ROWS];
static uint32_t g_queues_before[OUTBOOK_QUEUES][ROWS];

static void begin(void) {
    outbook_kit_begin(&g_book, ROWS, 150, 1000);
    (void)outbook_kit_put(&g_book, outbook_kit_output(1, OUTBOOK_MEMORY, 0, 1));
    (void)outbook_kit_put(&g_book, outbook_kit_output(2, OUTBOOK_MEMORY, 0, 2));
}

static void remember(void) {
    memcpy(&g_book_before, &g_book, sizeof g_book);
    memcpy(g_rows_before, g_book.memory.rows, sizeof g_rows_before);
    for (uint32_t queue = 0; queue < OUTBOOK_QUEUES; queue++) {
        memcpy(g_queues_before[queue], g_book.memory.queues[queue], sizeof g_queues_before[queue]);
    }
}

static bool is_as_before(void) {
    ctest_raw(&g_book_before, sizeof g_book_before);
    ctest_raw(&g_book, sizeof g_book);
    bool same = memcmp(&g_book_before, &g_book, sizeof g_book) == 0;
    same = same && memcmp(g_rows_before, g_book.memory.rows, sizeof g_rows_before) == 0;
    for (uint32_t queue = 0; queue < OUTBOOK_QUEUES; queue++) {
        same = same && memcmp(g_queues_before[queue], g_book.memory.queues[queue], sizeof g_queues_before[queue]) == 0;
    }
    return same;
}

static void expect_held(ctest_t *test, uint64_t memory, uint64_t disk) {
    CHECK_EQ_U64(test, g_book.held[OUTBOOK_MEMORY], memory);
    CHECK_EQ_U64(test, g_book.held[OUTBOOK_DISK], disk);
}

static void t_an_order_that_failed_changes_nothing(ctest_t *test) {
    begin();
    remember();
    for (uint32_t round = 0; round < 2; round++) {
        outbook_order order;
        CHECK(test, outbook_next(&g_book, 5, &order));
        CHECK_EQ_U64(test, order.kind, OUTBOOK_MOVE);
        CHECK_EQ_U64(test, order.from, OUTBOOK_MEMORY);
        CHECK_EQ_U64(test, order.size, 100);
        CHECK_EQ_U64(test, outbook_kit_number(&order.digest), 1);
        CHECK(test, is_as_before());
    }
    expect_held(test, 200, 0);
}

static void t_an_order_counts_once(ctest_t *test) {
    outbook_order order;
    outbook_order unknown = {.kind = OUTBOOK_DROP, .from = OUTBOOK_MEMORY, .digest = outbook_kit_digest(9)};
    begin();
    (void)outbook_next(&g_book, 5, &order);
    CHECK(test, outbook_carried(&g_book, &order));
    expect_held(test, 100, 100);
    CHECK(test, !outbook_carried(&g_book, &order));
    CHECK(test, !outbook_carried(&g_book, &unknown));
    expect_held(test, 100, 100);
}

static void t_an_order_that_nobody_gave_changes_nothing(ctest_t *test) {
    outbook_order nothing = {.kind = OUTBOOK_NOTHING, .from = OUTBOOK_MEMORY, .digest = outbook_kit_digest(1)};
    outbook_order from_disk = {.kind = OUTBOOK_MOVE, .from = OUTBOOK_DISK, .digest = outbook_kit_digest(3)};
    begin();
    (void)outbook_kit_put(&g_book, outbook_kit_output(3, OUTBOOK_DISK, 0, 3));
    remember();
    CHECK(test, !outbook_carried(&g_book, &nothing));
    CHECK(test, !outbook_carried(&g_book, &from_disk));
    CHECK(test, is_as_before());
}

static void t_a_pin_after_the_order_holds(ctest_t *test) {
    outbook_digest digest = outbook_kit_digest(1);
    outbook_order order = {.kind = OUTBOOK_DROP, .from = OUTBOOK_DISK, .digest = digest, .size = 100};
    begin();
    (void)outbook_kit_settle(&g_book, 5);
    CHECK(test, outbook_pin(&g_book, &digest));
    CHECK(test, !outbook_carried(&g_book, &order));
    expect_held(test, 100, 100);
    CHECK(test, outbook_lose(&g_book, &digest));
    expect_held(test, 100, 0);
    CHECK(test, !outbook_lose(&g_book, &digest));
}

static void t_the_number_of_pins_has_an_end(ctest_t *test) {
    outbook_digest digest = outbook_kit_digest(1);
    begin();
    CHECK(test, outbook_pin(&g_book, &digest));
    g_book.memory.rows[0].pins = UINT32_MAX;
    CHECK(test, !outbook_pin(&g_book, &digest));
    CHECK_EQ_U64(test, outbook_find(&g_book, &digest)->pins, UINT32_MAX);
}

static void t_another_size_is_refused(ctest_t *test) {
    outbook_digest digest = outbook_kit_digest(1);
    outbook_output larger = outbook_kit_output(1, OUTBOOK_DISK, 8, 9);
    larger.size = 101;
    outbook_kit_begin(&g_book, ROWS, 150, 1000);
    (void)outbook_kit_put(&g_book, outbook_kit_output(1, OUTBOOK_MEMORY, 7, 1));
    CHECK_EQ_U64(test, outbook_put(&g_book, &larger), OUTBOOK_OTHER_SIZE);
    CHECK_EQ_U64(test, outbook_find(&g_book, &digest)->workspace, 7);
    CHECK_EQ_U64(test, outbook_find(&g_book, &digest)->used_s, 1);
    CHECK_EQ_U64(test, outbook_kit_put(&g_book, outbook_kit_output(1, OUTBOOK_DISK, 7, 9)), OUTBOOK_KNOWN);
    CHECK_EQ_U64(test, outbook_find(&g_book, &digest)->place, OUTBOOK_MEMORY);
    expect_held(test, 100, 0);
}

static void put_four_thousand(ctest_t *test) {
    static simrng_t random;
    uint32_t added = 0;
    simrng_seed(&random, SEED);
    outbook_kit_begin(&g_book, OUTBOOK_KIT_ROWS, 0, 0);
    for (uint32_t number = 0; number < OUTBOOK_KIT_ROWS; number++) {
        outbook_output output = outbook_kit_output(number, OUTBOOK_MEMORY, 0, simrng_below(&random, LATEST_S));
        output.size = 1;
        if (outbook_put(&g_book, &output) == OUTBOOK_ADDED) added++;
    }
    CHECK_EQ_U64(test, added, OUTBOOK_KIT_ROWS);
}

static void t_four_thousand_go_in_order(ctest_t *test) {
    outbook_order order;
    uint64_t before_s = 0;
    uint32_t dropped = 0;
    uint32_t wrong = 0;
    put_four_thousand(test);
    while (dropped < OUTBOOK_KIT_ROWS && outbook_next(&g_book, 0, &order)) {
        uint64_t used_s = outbook_find(&g_book, &order.digest)->used_s;
        if (used_s < before_s || order.kind != OUTBOOK_DROP) wrong++;
        before_s = used_s;
        if (!outbook_carried(&g_book, &order)) break;
        dropped++;
    }
    CHECK_EQ_U64(test, dropped, OUTBOOK_KIT_ROWS);
    CHECK_EQ_U64(test, wrong, 0);
    CHECK_EQ_U64(test, g_book.count, 0);
}

CTEST_SUITE("outbook_order",
            {"an_order_that_failed_changes_nothing", t_an_order_that_failed_changes_nothing},
            {"an_order_counts_once", t_an_order_counts_once},
            {"an_order_that_nobody_gave_changes_nothing", t_an_order_that_nobody_gave_changes_nothing},
            {"a_pin_after_the_order_holds", t_a_pin_after_the_order_holds},
            {"the_number_of_pins_has_an_end", t_the_number_of_pins_has_an_end},
            {"another_size_is_refused", t_another_size_is_refused},
            {"four_thousand_go_in_order", t_four_thousand_go_in_order})
