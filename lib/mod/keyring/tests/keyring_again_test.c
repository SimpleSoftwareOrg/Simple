#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/keyring/tests/keyring_bench.h"

enum { MODEL = 1, MAIL = 2, OTHER = 3, LAST = 4, FAILED = 99, ROOM = KEYRING_VALUES_MOST };

static uint32_t stale_of(uint16_t key) {
    return keyring_bench_key(key)->stale;
}

static uint32_t stale_after(uint32_t version, uint8_t action) {
    return keyring_bench_change(MODEL, version, action) ? stale_of(MODEL) : FAILED;
}

static uint32_t stale_after_value(uint16_t key, uint32_t version, uint8_t action, uint32_t value) {
    keyring_key_changed event = keyring_bench_changing(key, value, action);
    event.version = version;
    return keyring_bench_change_with(&event) ? stale_of(key) : FAILED;
}

static bool open_with_values(uint32_t values) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, 9, 0);
    bool good = keyring_bench_open_ready() && keyring_bench_let_in(&wish, 9) == ACTS_DONE;
    for (uint32_t version = 1; good && version <= values; version++) good = keyring_bench_change(MODEL, version, KEYRING_SET);
    return good;
}

static bool open_after_a_theft(uint32_t values) {
    return open_with_values(values) && keyring_bench_take_out(1, KEYRING_STOLEN) == ACTS_DONE && stale_of(MODEL) == KEYRING_STOLEN;
}

static void t_a_stolen_value_that_comes_back_is_stale(ctest_t *test) {
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 5, KEYRING_BACK, 1), KEYRING_STOLEN);
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->version, 5);
    CHECK_EQ_U64(test, stale_after(6, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 7, KEYRING_SET, 1), KEYRING_STOLEN);
    CHECK(test, evtest_kit_refold(keyring_bench_kit()) == EVTEST_OK);
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
}

static void t_an_old_copy_of_the_book_that_is_put_back_is_stale(ctest_t *test) {
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(0, KEYRING_MISSING_AT_START), 0);
    CHECK_EQ_U64(test, stale_after(1, KEYRING_FOUND_AT_START), KEYRING_STOLEN);
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->version, 1);
}

static void t_a_value_from_before_the_stolen_one_is_stale(ctest_t *test) {
    CHECK(test, open_after_a_theft(2));
    CHECK_EQ_U64(test, stale_after(3, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 4, KEYRING_BACK, 1), KEYRING_STOLEN);
}

static void t_a_second_theft_marks_the_value_that_is_not_in_use(ctest_t *test) {
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 5, KEYRING_BACK, 1), KEYRING_STOLEN);
    CHECK_EQ_U64(test, keyring_bench_take_out(3, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, keyring_bench_count(KEYRING_BENCH_KEY_STALE), 1);
    CHECK_EQ_U64(test, stale_after(6, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 7, KEYRING_BACK, 4), KEYRING_STOLEN);
}

static void t_a_value_that_came_while_the_key_was_stale_stays_marked(ctest_t *test) {
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after(2, KEYRING_RENEWED), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_after(3, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 4, KEYRING_BACK, 2), KEYRING_STOLEN);
}

static void t_what_the_server_renews_is_as_fresh_as_before(ctest_t *test) {
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after(2, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(5, KEYRING_RENEWED), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 6, KEYRING_BACK, 2), 0);
    CHECK_EQ_U64(test, stale_after(0, KEYRING_MISSING_AT_START), 0);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_RENEWED), KEYRING_STOLEN);
    CHECK(test, keyring_bench_change(MAIL, 7, KEYRING_RENEWED));
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_STOLEN);
}

static void t_a_value_the_log_does_not_know_is_stale_after_a_theft(ctest_t *test) {
    CHECK(test, open_with_values(1));
    CHECK_EQ_U64(test, stale_after(2, KEYRING_BACK), 0);
    CHECK_EQ_U64(test, stale_after(3, KEYRING_FOUND_AT_START), 0);
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_GONE), ACTS_DONE);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(5, KEYRING_BACK), KEYRING_GONE);
    CHECK_EQ_U64(test, stale_after(6, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(7, KEYRING_FOUND_AT_START), KEYRING_GONE);
    CHECK_EQ_U64(test, stale_after(8, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(0, KEYRING_SET), KEYRING_GONE);
    CHECK(test, keyring_bench_change(MAIL, 3, KEYRING_FOUND_AT_START));
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_GONE);
    CHECK(test, keyring_bench_change(OTHER, 30, KEYRING_SET));
    CHECK_EQ_U64(test, stale_of(OTHER), 0);
}

static void t_a_replaced_paper_marks_no_value(ctest_t *test) {
    keyring_opener_asked other = keyring_bench_asking(KEYRING_PAPER, 0, 2);
    keyring_opener_removed forged = {.act = 1, .opener = 1, .why = KEYRING_STOLEN};
    CHECK(test, open_with_values(1));
    CHECK_EQ_U64(test, keyring_bench_let_in(&other, 20), ACTS_DONE);
    CHECK(test, keyring_bench_step(KEYRING_BENCH_OPENER_REMOVED, &forged, sizeof forged));
    CHECK_EQ_U64(test, stale_after(2, KEYRING_FOUND_AT_START), 0);
}

static void t_a_value_without_a_fingerprint_is_never_trusted(ctest_t *test) {
    keyring_key_changed event = keyring_bench_changing(MODEL, 3, KEYRING_SET);
    keyring_key_changed other = keyring_bench_changing(MAIL, 6, KEYRING_SET);
    memset(event.fingerprint, 0, sizeof event.fingerprint);
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after(2, KEYRING_SET), 0);
    CHECK(test, keyring_bench_change_with(&event));
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
    CHECK(test, keyring_bench_change(MAIL, 5, KEYRING_REMOVED));
    event.version = 4;
    CHECK(test, keyring_bench_change_with(&event));
    CHECK(test, keyring_bench_change_named(&other, "other"));
    CHECK_EQ_U64(test, stale_of(MAIL), 0);
    event.version = 3;
    CHECK(test, open_with_values(1));
    CHECK(test, keyring_bench_change_with(&event));
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), KEYRING_STOLEN);
}

static void t_a_stolen_value_under_another_key_is_stale(ctest_t *test) {
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after_value(MAIL, 1, KEYRING_SET, 1), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_after_value(MAIL, 2, KEYRING_SET, 2), 0);
}

static void t_a_key_with_more_values_than_places_stays_stale(ctest_t *test) {
    CHECK(test, open_after_a_theft(ROOM));
    CHECK_EQ_U64(test, stale_after(ROOM + 1, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(ROOM + 2, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, ROOM + 3, KEYRING_BACK, 1), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_after(ROOM + 4, KEYRING_SET), 0);
    CHECK(test, open_after_a_theft(ROOM + 1));
    CHECK_EQ_U64(test, stale_after(ROOM + 2, KEYRING_SET), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_after(ROOM + 3, KEYRING_RENEWED), KEYRING_STOLEN);
    CHECK(test, open_after_a_theft(ROOM));
    CHECK_EQ_U64(test, stale_after(ROOM + 1, KEYRING_RENEWED), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_after(ROOM + 2, KEYRING_SET), KEYRING_STOLEN);
}

static uint32_t stale_under_name(uint32_t version, uint32_t value, const char *name) {
    keyring_key_changed event = keyring_bench_changing(OTHER, value, KEYRING_SET);
    event.version = version;
    event.name_bytes = strlen(name) & UINT16_MAX;
    return keyring_bench_change_named(&event, name) ? stale_of(OTHER) : FAILED;
}

static void t_a_forgotten_value_is_stale_under_a_new_number(ctest_t *test) {
    CHECK(test, open_after_a_theft(ROOM + 1));
    CHECK_EQ_U64(test, stale_under_name(1, 1, "model"), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_under_name(2, ROOM + 2, "model"), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_under_name(3, ROOM + 3, "other"), 0);
    CHECK_EQ_U64(test, stale_under_name(4, ROOM + 4, "mode"), 0);
    CHECK_EQ_U64(test, stale_under_name(5, ROOM + 5, "model"), KEYRING_STOLEN);
    CHECK(test, open_after_a_theft(ROOM));
    CHECK_EQ_U64(test, stale_under_name(1, ROOM + 1, "model"), 0);
}

static void t_a_new_name_does_not_make_a_forgotten_value_fresh(ctest_t *test) {
    keyring_key_changed event = keyring_bench_changing(MODEL, ROOM + 2, KEYRING_SET);
    CHECK(test, open_after_a_theft(ROOM + 1));
    CHECK(test, keyring_bench_change_named(&event, "other"));
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->version, ROOM + 2);
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
}

static void t_a_value_forgotten_elsewhere_is_stale_where_it_is_known(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, 9, 0);
    CHECK(test, keyring_bench_open_ready());
    CHECK_EQ_U64(test, stale_after_value(OTHER, 1, KEYRING_SET, 1), 0);
    CHECK(test, keyring_bench_change(OTHER, 2, KEYRING_REMOVED));
    CHECK_EQ_U64(test, keyring_bench_let_in(&wish, 9), ACTS_DONE);
    for (uint32_t version = 1; version <= ROOM + 1; version++) CHECK_EQ_U64(test, stale_after(version, KEYRING_SET), 0);
    CHECK_EQ_U64(test, keyring_bench_take_out(4, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, stale_of(OTHER), 0);
    CHECK_EQ_U64(test, stale_after_value(OTHER, 3, KEYRING_BACK, 1), KEYRING_STOLEN);
}

static void t_later_values_push_out_no_stolen_one(ctest_t *test) {
    CHECK(test, open_after_a_theft(1));
    for (uint32_t version = 2; version < 3 * ROOM; version++) CHECK_EQ_U64(test, stale_after(version, KEYRING_SET), 0);
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->value_count, ROOM);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 3 * ROOM, KEYRING_SET, 1), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_after(3 * ROOM + 1, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 3 * ROOM + 2, KEYRING_BACK, 3 * ROOM - 1), 0);
    CHECK_EQ_U64(test, keyring_bench_take_out(3, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, stale_after(3 * ROOM + 3, KEYRING_SET), KEYRING_STOLEN);
}

static void t_a_value_that_is_told_late_is_marked_by_a_theft(ctest_t *test) {
    CHECK(test, open_with_values(1));
    CHECK_EQ_U64(test, stale_after_value(MODEL, 5, KEYRING_BACK, 1), 0);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->version, 5);
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 6, KEYRING_SET, 4), KEYRING_STOLEN);
    CHECK(test, open_with_values(1));
    CHECK_EQ_U64(test, stale_after(5, KEYRING_REMOVED), 0);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, keyring_bench_take_out(1, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 6, KEYRING_SET, 4), KEYRING_STOLEN);
}

static void t_a_value_that_is_told_late_after_a_theft_is_stale(ctest_t *test) {
    static keyring_key now;
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after(5, KEYRING_SET), 0);
    now = *keyring_bench_key(MODEL);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->value_count, 3);
    CHECK(test, memcmp(&now, keyring_bench_key(MODEL), offsetof(keyring_key, value_count)) == 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 7, KEYRING_SET, 4), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_after(8, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 9, KEYRING_BACK, 5), 0);
}

static void t_a_removed_key_that_is_told_a_value_late_was_there(ctest_t *test) {
    keyring_opener_asked wish = keyring_bench_asking(KEYRING_MACHINE, 9, 0);
    CHECK(test, keyring_bench_open_ready());
    CHECK(test, keyring_bench_change(MODEL, 5, KEYRING_REMOVED));
    CHECK(test, keyring_bench_change(MAIL, 5, KEYRING_REMOVED));
    CHECK_EQ_U64(test, keyring_bench_let_in(&wish, 9), ACTS_DONE);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, keyring_bench_take_out(4, KEYRING_STOLEN), ACTS_DONE);
    CHECK_EQ_U64(test, stale_of(MAIL), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 6, KEYRING_SET, 4), KEYRING_STOLEN);
}

static void t_what_was_renewed_from_a_stolen_value_told_late_is_stale(ctest_t *test) {
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after(2, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(5, KEYRING_RENEWED), 0);
    CHECK_EQ_U64(test, stale_after(2, KEYRING_SET), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_after(6, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 7, KEYRING_BACK, 5), KEYRING_STOLEN);
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after(2, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(5, KEYRING_RENEWED), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 4, KEYRING_BACK, 1), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_after(6, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 7, KEYRING_BACK, 5), KEYRING_STOLEN);
    CHECK(test, keyring_bench_change(MAIL, 15, KEYRING_REMOVED));
    CHECK(test, keyring_bench_change(MAIL, 14, KEYRING_SET));
    CHECK(test, keyring_bench_change(MAIL, 16, KEYRING_RENEWED));
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_STOLEN);
}

static bool renewed_after_a_theft(void) {
    return open_after_a_theft(1) && stale_after(5, KEYRING_SET) == 0u && stale_after(6, KEYRING_RENEWED) == 0u;
}

static void t_what_was_renewed_and_found_again_is_stale_too(ctest_t *test) {
    CHECK(test, renewed_after_a_theft());
    CHECK_EQ_U64(test, stale_after(0, KEYRING_MISSING_AT_START), 0);
    CHECK_EQ_U64(test, stale_after(6, KEYRING_FOUND_AT_START), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 4, KEYRING_SET, 5), KEYRING_STOLEN);
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->version, 6);
    CHECK_EQ_U64(test, stale_after(7, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 8, KEYRING_BACK, 6), KEYRING_STOLEN);
}

static void t_what_was_renewed_and_brought_back_is_stale_too(ctest_t *test) {
    CHECK(test, renewed_after_a_theft());
    CHECK_EQ_U64(test, stale_after(7, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 8, KEYRING_BACK, 6), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 4, KEYRING_SET, 5), KEYRING_STOLEN);
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after(5, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(6, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 7, KEYRING_BACK, 5), 0);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), KEYRING_STOLEN);
}

static bool missing_under_another_key(void) {
    if (!open_after_a_theft(1) || stale_after(5, KEYRING_SET) != 0u) return false;
    if (stale_after_value(MAIL, 6, KEYRING_SET, 4) != 0u || stale_after_value(MAIL, 7, KEYRING_RENEWED, 7) != 0u) return false;
    return keyring_bench_change(MAIL, 0, KEYRING_MISSING_AT_START);
}

static void t_what_was_found_again_is_stale_under_another_key(ctest_t *test) {
    CHECK(test, missing_under_another_key());
    CHECK_EQ_U64(test, stale_after_value(MAIL, 7, KEYRING_FOUND_AT_START, 7), 0);
    CHECK_EQ_U64(test, stale_after_value(OTHER, 8, KEYRING_SET, 8), 0);
    CHECK_EQ_U64(test, stale_after_value(OTHER, 9, KEYRING_RENEWED, 9), 0);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(OTHER), 0);
}

static void t_a_missing_key_takes_the_mark_until_a_new_value_is_set(ctest_t *test) {
    CHECK(test, missing_under_another_key());
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MAIL, 7, KEYRING_FOUND_AT_START, 7), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_after_value(MAIL, 8, KEYRING_SET, 8), 0);
    CHECK(test, missing_under_another_key());
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MAIL, 8, KEYRING_SET, 8), 0);
}

static bool set_again_before_it_is_told(void) {
    if (!open_with_values(1) || stale_after_value(MODEL, 5, KEYRING_BACK, 1) != 0u) return false;
    if (keyring_bench_take_out(1, KEYRING_STOLEN) != ACTS_DONE) return false;
    return stale_after_value(MODEL, 6, KEYRING_SET, 4) == 0u;
}

static void t_a_value_set_again_before_it_is_told_late_is_stale(ctest_t *test) {
    CHECK(test, set_again_before_it_is_told());
    CHECK_EQ_U64(test, stale_after_value(MODEL, 6, KEYRING_SET, 4), 0);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), KEYRING_STOLEN);
    CHECK_EQ_U64(test, keyring_bench_key(MODEL)->version, 6);
    CHECK_EQ_U64(test, stale_after(7, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 8, KEYRING_BACK, 4), KEYRING_STOLEN);
    CHECK(test, set_again_before_it_is_told());
    CHECK_EQ_U64(test, stale_after(7, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 8, KEYRING_BACK, 4), KEYRING_STOLEN);
}

static void t_a_value_set_again_is_stale_when_an_old_copy_has_it(ctest_t *test) {
    CHECK(test, set_again_before_it_is_told());
    CHECK_EQ_U64(test, stale_after(0, KEYRING_MISSING_AT_START), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 6, KEYRING_FOUND_AT_START, 4), 0);
    CHECK_EQ_U64(test, stale_after(0, KEYRING_MISSING_AT_START), 0);
    CHECK_EQ_U64(test, stale_after_value(MODEL, 0, KEYRING_FOUND_AT_START, 4), 0);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_FOUND_AT_START), KEYRING_STOLEN);
}

static void t_a_value_told_late_is_stale_under_every_key(ctest_t *test) {
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after(5, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MAIL, 6, KEYRING_SET, 4), 0);
    CHECK_EQ_U64(test, stale_after_value(OTHER, 6, KEYRING_SET, 4), 0);
    CHECK_EQ_U64(test, stale_after_value(OTHER, 7, KEYRING_SET, 7), 0);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(OTHER), 0);
    CHECK(test, evtest_kit_refold(keyring_bench_kit()) == EVTEST_OK);
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_STOLEN);
}

static void t_a_value_that_comes_back_unknown_is_stale_under_every_key(ctest_t *test) {
    CHECK(test, open_after_a_theft(ROOM));
    CHECK_EQ_U64(test, stale_after(ROOM + 1, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(MAIL, 1, KEYRING_BACK, ROOM + 1), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(MODEL), KEYRING_STOLEN);
}

static void t_what_was_renewed_from_it_is_stale_under_every_key(ctest_t *test) {
    CHECK(test, open_after_a_theft(1));
    CHECK_EQ_U64(test, stale_after(5, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after_value(OTHER, 6, KEYRING_SET, 4), 0);
    CHECK_EQ_U64(test, stale_after_value(OTHER, 7, KEYRING_RENEWED, 7), 0);
    CHECK_EQ_U64(test, stale_after_value(MAIL, 6, KEYRING_SET, 7), 0);
    CHECK_EQ_U64(test, stale_after_value(MAIL, 7, KEYRING_RENEWED, 8), 0);
    CHECK_EQ_U64(test, stale_after_value(LAST, 1, KEYRING_SET, 8), 0);
    CHECK_EQ_U64(test, stale_after(4, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_of(OTHER), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(MAIL), KEYRING_STOLEN);
    CHECK_EQ_U64(test, stale_of(LAST), KEYRING_STOLEN);
}

static void t_what_is_told_twice_or_removed_late_marks_nothing(ctest_t *test) {
    CHECK(test, open_after_a_theft(ROOM));
    CHECK_EQ_U64(test, stale_after(ROOM + 5, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(ROOM + 5, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(ROOM + 4, KEYRING_REMOVED), 0);
    CHECK_EQ_U64(test, stale_after(ROOM + 6, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(ROOM + 3, KEYRING_SET), 0);
    CHECK_EQ_U64(test, stale_after(ROOM + 7, KEYRING_SET), KEYRING_STOLEN);
}

CTEST_SUITE("keyring_again", {"a_stolen_value_that_comes_back_is_stale", t_a_stolen_value_that_comes_back_is_stale},
            {"an_old_copy_of_the_book_that_is_put_back_is_stale", t_an_old_copy_of_the_book_that_is_put_back_is_stale},
            {"a_value_from_before_the_stolen_one_is_stale", t_a_value_from_before_the_stolen_one_is_stale},
            {"a_second_theft_marks_the_value_that_is_not_in_use", t_a_second_theft_marks_the_value_that_is_not_in_use},
            {"a_value_that_came_while_the_key_was_stale_stays_marked", t_a_value_that_came_while_the_key_was_stale_stays_marked},
            {"what_the_server_renews_is_as_fresh_as_before", t_what_the_server_renews_is_as_fresh_as_before},
            {"a_value_the_log_does_not_know_is_stale_after_a_theft", t_a_value_the_log_does_not_know_is_stale_after_a_theft},
            {"a_replaced_paper_marks_no_value", t_a_replaced_paper_marks_no_value},
            {"a_value_without_a_fingerprint_is_never_trusted", t_a_value_without_a_fingerprint_is_never_trusted},
            {"a_stolen_value_under_another_key_is_stale", t_a_stolen_value_under_another_key_is_stale},
            {"a_key_with_more_values_than_places_stays_stale", t_a_key_with_more_values_than_places_stays_stale},
            {"a_forgotten_value_is_stale_under_a_new_number", t_a_forgotten_value_is_stale_under_a_new_number},
            {"a_new_name_does_not_make_a_forgotten_value_fresh", t_a_new_name_does_not_make_a_forgotten_value_fresh},
            {"a_value_forgotten_elsewhere_is_stale_where_it_is_known", t_a_value_forgotten_elsewhere_is_stale_where_it_is_known},
            {"later_values_push_out_no_stolen_one", t_later_values_push_out_no_stolen_one},
            {"a_value_that_is_told_late_is_marked_by_a_theft", t_a_value_that_is_told_late_is_marked_by_a_theft},
            {"a_value_that_is_told_late_after_a_theft_is_stale", t_a_value_that_is_told_late_after_a_theft_is_stale},
            {"a_removed_key_that_is_told_a_value_late_was_there", t_a_removed_key_that_is_told_a_value_late_was_there},
            {"what_was_renewed_from_a_stolen_value_told_late_is_stale", t_what_was_renewed_from_a_stolen_value_told_late_is_stale},
            {"what_was_renewed_and_found_again_is_stale_too", t_what_was_renewed_and_found_again_is_stale_too},
            {"what_was_renewed_and_brought_back_is_stale_too", t_what_was_renewed_and_brought_back_is_stale_too},
            {"what_was_found_again_is_stale_under_another_key", t_what_was_found_again_is_stale_under_another_key},
            {"a_missing_key_takes_the_mark_until_a_new_value_is_set", t_a_missing_key_takes_the_mark_until_a_new_value_is_set},
            {"a_value_set_again_before_it_is_told_late_is_stale", t_a_value_set_again_before_it_is_told_late_is_stale},
            {"a_value_set_again_is_stale_when_an_old_copy_has_it", t_a_value_set_again_is_stale_when_an_old_copy_has_it},
            {"a_value_told_late_is_stale_under_every_key", t_a_value_told_late_is_stale_under_every_key},
            {"a_value_that_comes_back_unknown_is_stale_under_every_key", t_a_value_that_comes_back_unknown_is_stale_under_every_key},
            {"what_was_renewed_from_it_is_stale_under_every_key", t_what_was_renewed_from_it_is_stale_under_every_key},
            {"what_is_told_twice_or_removed_late_marks_nothing", t_what_is_told_twice_or_removed_late_marks_nothing})
