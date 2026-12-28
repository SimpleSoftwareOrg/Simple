#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_keys/tests/chan_keys_bench.h"
#include "systems/posting/shared/posting_keys/posting_keys.h"

static chan_keys_bench fold_bench;

static void chan_keys_fold_push(ctest_t *test, uint8_t key, uint8_t action, uint32_t change) {
    channels_key_changed event = chan_keys_bench_change(key, action, change);
    CHECK_EQ_I64(test, chan_keys_bench_push(&fold_bench, &event), EVTEST_OK);
}

static void t_chan_keys_fold_keeps_the_last_change_of_each_key(ctest_t *test) {
    const chan_keys_row *row;
    CHECK(test, chan_keys_bench_open(&fold_bench));
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_SET, 1u);
    chan_keys_fold_push(test, 2u, CHANNELS_KEY_SET, 2u);
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_SET, 3u);
    row = chan_keys_row_of(chan_keys_bench_state(), 1u);
    CHECK_EQ_U64(test, row->change, 3);
    CHECK_EQ_U64(test, row->person, 1);
    CHECK_EQ_I64(test, row->at_utc, 1800000180);
    CHECK_EQ_U64(test, row->is_set, 1);
    CHECK_EQ_U64(test, row->has_previous, 1);
    CHECK_EQ_U64(test, row->fingerprint[0], 0x1A);
    CHECK_EQ_U64(test, chan_keys_change_of(chan_keys_bench_state(), 2u), 2);
}

static void t_chan_keys_fold_ignores_an_older_change(ctest_t *test) {
    CHECK(test, chan_keys_bench_open(&fold_bench));
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_REMOVED, 5u);
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_SET, 4u);
    CHECK_EQ_U64(test, chan_keys_change_of(chan_keys_bench_state(), 1u), 5);
    CHECK_EQ_U64(test, chan_keys_row_of(chan_keys_bench_state(), 1u)->is_set, 0);
    CHECK_EQ_U64(test, chan_keys_unapplied_count(chan_keys_bench_state()), 0);
}

static void t_chan_keys_fold_takes_a_new_book_that_counts_from_one(ctest_t *test) {
    channels_key_changed later = chan_keys_bench_change(1u, CHANNELS_KEY_SET, 1u);
    CHECK(test, chan_keys_bench_open(&fold_bench));
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_SET, 40u);
    later.at_utc = CHAN_KEYS_BENCH_DAY + 86400;
    later.person = 3u;
    CHECK_EQ_I64(test, chan_keys_bench_push(&fold_bench, &later), EVTEST_OK);
    CHECK_EQ_U64(test, chan_keys_change_of(chan_keys_bench_state(), 1u), 1);
    CHECK_EQ_U64(test, chan_keys_row_of(chan_keys_bench_state(), 1u)->person, 3);
}

static void t_chan_keys_fold_missing_resets_the_number_so_any_change_follows(ctest_t *test) {
    channels_key_changed found = chan_keys_bench_change(1u, CHANNELS_KEY_FOUND_AT_START, 7u);
    CHECK(test, chan_keys_bench_open(&fold_bench));
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_SET, 40u);
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_MISSING_AT_START, 50u);
    CHECK_EQ_U64(test, chan_keys_change_of(chan_keys_bench_state(), 1u), 0);
    CHECK_EQ_I64(test, chan_keys_bench_push(&fold_bench, &found), EVTEST_OK);
    CHECK_EQ_U64(test, chan_keys_change_of(chan_keys_bench_state(), 1u), 7);
    CHECK_EQ_U64(test, chan_keys_row_of(chan_keys_bench_state(), 1u)->missing, 0);
    CHECK_EQ_U64(test, chan_keys_row_of(chan_keys_bench_state(), 1u)->is_set, 1);
}

static void t_chan_keys_fold_missing_twice_keeps_the_first_time(ctest_t *test) {
    const chan_keys_row *row;
    CHECK(test, chan_keys_bench_open(&fold_bench));
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_SET, 1u);
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_MISSING_AT_START, 10u);
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_MISSING_AT_START, 20u);
    row = chan_keys_row_of(chan_keys_bench_state(), 1u);
    CHECK_EQ_I64(test, row->missing_utc, 1800000600);
    CHECK_EQ_I64(test, row->at_utc, 1800000060);
    CHECK_EQ_U64(test, row->fingerprint[0], 0);
}

static void t_chan_keys_fold_a_removed_key_does_not_go_missing(ctest_t *test) {
    CHECK(test, chan_keys_bench_open(&fold_bench));
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_SET, 1u);
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_REMOVED, 2u);
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_MISSING_AT_START, 3u);
    CHECK_EQ_U64(test, chan_keys_row_of(chan_keys_bench_state(), 1u)->missing, 0);
    CHECK_EQ_U64(test, chan_keys_row_of(chan_keys_bench_state(), 1u)->action, 3);
    CHECK_EQ_U64(test, chan_keys_change_of(chan_keys_bench_state(), 1u), 0);
}

static void t_chan_keys_fold_ignores_a_key_that_is_not_in_the_table(ctest_t *test) {
    static const chan_keys_state empty;
    CHECK(test, chan_keys_bench_open(&fold_bench));
    chan_keys_fold_push(test, POSTING_KEYS_ROWS + 1u, CHANNELS_KEY_SET, 1u);
    chan_keys_fold_push(test, 32u, CHANNELS_KEY_SET, 2u);
    CHECK_EQ_MEM(test, chan_keys_bench_state(), sizeof empty, &empty, sizeof empty);
}

static void t_chan_keys_fold_counts_values_that_do_not_fit_together(ctest_t *test) {
    channels_key_changed event = chan_keys_bench_change(1u, CHANNELS_KEY_REMOVED, 9u);
    CHECK(test, chan_keys_bench_open(&fold_bench));
    chan_keys_fold_push(test, 1u, CHANNELS_KEY_SET, 1u);
    event.is_set = 1u;
    CHECK_EQ_I64(test, chan_keys_bench_push(&fold_bench, &event), EVTEST_OK);
    CHECK_EQ_U64(test, chan_keys_change_of(chan_keys_bench_state(), 1u), 1);
    CHECK_EQ_U64(test, chan_keys_row_of(chan_keys_bench_state(), 1u)->is_set, 1);
    CHECK_EQ_U64(test, chan_keys_unapplied_count(chan_keys_bench_state()), 1);
}

static void t_chan_keys_fold_reads_a_number_outside_the_rows_as_nothing(ctest_t *test) {
    CHECK(test, chan_keys_bench_open(&fold_bench));
    CHECK(test, chan_keys_row_of(chan_keys_bench_state(), 0u) == NULL);
    CHECK(test, chan_keys_row_of(chan_keys_bench_state(), 33u) == NULL);
    CHECK(test, chan_keys_row_of(NULL, 1u) == NULL);
    CHECK_EQ_U64(test, chan_keys_change_of(chan_keys_bench_state(), 33u), 0);
}

static void t_chan_keys_fold_page_replaces_clears_and_refuses(ctest_t *test) {
    core_str_t page;
    CHECK(test, chan_keys_bench_open(&fold_bench));
    CHECK_EQ_U64(test, chan_keys_page_of(chan_keys_bench_state()).len, 0);
    CHECK_EQ_I64(test, chan_keys_bench_page(&fold_bench, "https://keys.club.example/keys"), EVTEST_OK);
    CHECK_EQ_I64(test, chan_keys_bench_page(&fold_bench, "https://k.example/keys"), EVTEST_OK);
    page = chan_keys_page_of(chan_keys_bench_state());
    CHECK_EQ_MEM(test, page.ptr, page.len, "https://k.example/keys", 22);
    CHECK_EQ_I64(test, chan_keys_bench_page(&fold_bench, "https://k.example/ keys"), EVTEST_OK);
    CHECK_EQ_U64(test, chan_keys_page_of(chan_keys_bench_state()).len, 22);
    CHECK_EQ_U64(test, chan_keys_unapplied_count(chan_keys_bench_state()), 1);
    CHECK_EQ_I64(test, chan_keys_bench_page(&fold_bench, ""), EVTEST_OK);
    CHECK_EQ_U64(test, chan_keys_page_of(chan_keys_bench_state()).len, 0);
}

static void t_chan_keys_fold_the_last_picture_of_the_store_replaces_the_one_before(ctest_t *test) {
    channels_store_seen seen = {.at_utc = CHAN_KEYS_BENCH_DAY, .state = CHANNELS_STORE_OPEN, .held = {1u, 2u, 4u}, .version = {7u}};
    CHECK(test, chan_keys_bench_open(&fold_bench));
    CHECK_EQ_U64(test, chan_keys_store_of(chan_keys_bench_state()), CHANNELS_STORE_NONE);
    CHECK_EQ_I64(test, chan_keys_bench_store(&fold_bench, &seen), EVTEST_OK);
    CHECK_EQ_U64(test, chan_keys_store_of(chan_keys_bench_state()), CHANNELS_STORE_OPEN);
    CHECK_EQ_U64(test, chan_keys_held_of(chan_keys_bench_state(), 2u), CHANNELS_STORE_KEY_MISSING);
    CHECK_EQ_U64(test, chan_keys_held_of(chan_keys_bench_state(), 3u), CHANNELS_STORE_KEY_REFUSED);
    seen = (channels_store_seen){.at_utc = CHAN_KEYS_BENCH_DAY + 5, .state = CHANNELS_STORE_LOCKED};
    CHECK_EQ_I64(test, chan_keys_bench_store(&fold_bench, &seen), EVTEST_OK);
    CHECK_EQ_U64(test, chan_keys_store_of(chan_keys_bench_state()), CHANNELS_STORE_LOCKED);
    CHECK_EQ_U64(test, chan_keys_held_of(chan_keys_bench_state(), 2u), CHANNELS_STORE_KEY_NOT_KNOWN);
}

static void t_chan_keys_fold_counts_a_picture_that_does_not_fit_together(ctest_t *test) {
    const channels_store_seen seen = {.at_utc = CHAN_KEYS_BENCH_DAY, .state = CHANNELS_STORE_LOCKED, .held = {2u}};
    CHECK(test, chan_keys_bench_open(&fold_bench));
    CHECK_EQ_I64(test, chan_keys_bench_store(&fold_bench, &seen), EVTEST_OK);
    CHECK_EQ_U64(test, chan_keys_unapplied_count(chan_keys_bench_state()), 1);
    CHECK_EQ_U64(test, chan_keys_store_of(chan_keys_bench_state()), CHANNELS_STORE_NONE);
    CHECK_EQ_U64(test, chan_keys_held_of(chan_keys_bench_state(), 0u), CHANNELS_STORE_KEY_NOT_KNOWN);
    CHECK_EQ_U64(test, chan_keys_held_of(NULL, 1u), CHANNELS_STORE_KEY_NOT_KNOWN);
    CHECK_EQ_U64(test, chan_keys_store_of(NULL), CHANNELS_STORE_NONE);
}

CTEST_SUITE("chan_keys_fold",
            {"the_last_picture_of_the_store_replaces_the_one_before",
             t_chan_keys_fold_the_last_picture_of_the_store_replaces_the_one_before},
            {"counts_a_picture_that_does_not_fit_together", t_chan_keys_fold_counts_a_picture_that_does_not_fit_together},
            {"keeps_the_last_change_of_each_key", t_chan_keys_fold_keeps_the_last_change_of_each_key},
            {"ignores_an_older_change", t_chan_keys_fold_ignores_an_older_change},
            {"takes_a_new_book_that_counts_from_one", t_chan_keys_fold_takes_a_new_book_that_counts_from_one},
            {"missing_resets_the_number_so_any_change_follows",
             t_chan_keys_fold_missing_resets_the_number_so_any_change_follows},
            {"missing_twice_keeps_the_first_time", t_chan_keys_fold_missing_twice_keeps_the_first_time},
            {"a_removed_key_does_not_go_missing", t_chan_keys_fold_a_removed_key_does_not_go_missing},
            {"ignores_a_key_that_is_not_in_the_table", t_chan_keys_fold_ignores_a_key_that_is_not_in_the_table},
            {"counts_values_that_do_not_fit_together", t_chan_keys_fold_counts_values_that_do_not_fit_together},
            {"reads_a_number_outside_the_rows_as_nothing", t_chan_keys_fold_reads_a_number_outside_the_rows_as_nothing},
            {"page_replaces_clears_and_refuses", t_chan_keys_fold_page_replaces_clears_and_refuses})
