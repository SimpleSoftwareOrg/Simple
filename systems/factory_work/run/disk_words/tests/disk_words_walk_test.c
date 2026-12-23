#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/factory_work/run/disk_rules/disk_rules.h"
#include "systems/factory_work/run/disk_words/disk_words_lines.h"

static const uint64_t WALK_ONE_GIB = UINT64_C(1073741824);
static const int64_t WALK_HOUR_US = INT64_C(3600000000);
static const int64_t WALK_EPOCH_US = INT64_C(1700000000000000);

static disk_book walk_book;

static void walk_add(const run_disk_size *event, int64_t when_us) {
    ev_head head = {.time_us = when_us, .len = RUN_DISK_SIZE_BYTES};
    disk_book_take_size(&walk_book, &head, event, (ev_bytes){.bytes = (const unsigned char *)"", .len = 0u});
}

static void walk_fill(bool sized) {
    static const char path[] = "/work/factory";
    run_disk_free place = {.free = WALK_ONE_GIB, .size = 2u * WALK_ONE_GIB, .path_bytes = sizeof path - 1u};
    ev_head head = {.time_us = WALK_EPOCH_US, .len = RUN_DISK_FREE_BYTES + sizeof path - 1u};
    disk_book_init(&walk_book);
    disk_book_take_free(&walk_book, &head, &place, (ev_bytes){.bytes = (const unsigned char *)path, .len = sizeof path - 1u});
    for (uint32_t item = 0u; item < DISK_BOOK_ROWS; item++) {
        run_disk_size row = {.number = 1000u - item, .state = RUN_DISK_STATE_FOUND, .hidden = item % 2u};
        if (sized) {
            row = (run_disk_size){.number = 1000u - item, .bytes = WALK_ONE_GIB, .hidden = item % 2u,
                                  .label = DISK_LABEL_GARBAGE, .reason = DISK_REASON_DISCARDED};
            walk_add(&row, WALK_EPOCH_US - 2 * WALK_HOUR_US);
            row.bytes = 2u * WALK_ONE_GIB;
        }
        walk_add(&row, WALK_EPOCH_US);
    }
}

static void walk_check(ctest_t *test, uint8_t kind) {
    disk_words_cursor prev = {0};
    disk_words_cursor best = {0};
    for (uint32_t step = 0u; step < DISK_BOOK_ROWS; step++) {
        uint32_t half = DISK_BOOK_ROWS / 2u;
        uint32_t want = step < half ? DISK_BOOK_ROWS - 2u - 2u * step : 2u * (step - half) + 1u;
        CHECK(test, disk_words_next_row(&walk_book, kind, &prev, &best));
        CHECK_EQ_U64(test, best.row_idx, want);
        prev = best;
    }
    CHECK(test, !disk_words_next_row(&walk_book, kind, &prev, &best));
}

static void walk_ties_have_one_order(ctest_t *test) {
    walk_fill(true);
    walk_check(test, DISK_WORDS_WALK_LARGEST);
    walk_check(test, DISK_WORDS_WALK_GROWING);
    walk_check(test, DISK_WORDS_WALK_GARBAGE);
    walk_fill(false);
    walk_check(test, DISK_WORDS_WALK_UNREAD);
}

static void walk_read_and_unread_are_apart(ctest_t *test) {
    disk_words_cursor best = {0};
    walk_fill(true);
    CHECK(test, !disk_words_next_row(&walk_book, DISK_WORDS_WALK_UNREAD, NULL, &best));
    walk_fill(false);
    CHECK(test, !disk_words_next_row(&walk_book, DISK_WORDS_WALK_LARGEST, NULL, &best));
    CHECK(test, !disk_words_next_row(&walk_book, DISK_WORDS_WALK_GROWING, NULL, &best));
    CHECK(test, !disk_words_next_row(&walk_book, DISK_WORDS_WALK_GARBAGE, NULL, &best));
}

CTEST_SUITE("disk_words_walk",
            {"ties_have_one_order", walk_ties_have_one_order},
            {"read_and_unread_are_apart", walk_read_and_unread_are_apart})
