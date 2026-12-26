#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"

enum { MANY = 10000, TEXTS = 6, DAY_PLACE = 6, LONG_AFTER = 1000 };

static const uint64_t today = PERSONKEYS_KIT_NOW;
static const uint64_t day = PERSONKEYS_KIT_DAY;
static const uint64_t limit = PERSONKEYS_KIT_NOW + (uint64_t)PERSONKEYS_KEPT_DAYS * PERSONKEYS_KIT_DAY;
static const char ada_name[] = "Ada Example";

static personkeys_kit_image before_all;
static personkeys_kit_image copy;
static personkeys_kit_image newest;
static personkeys_kit_image found;
static personkeys_kit_text texts[TEXTS];

static personkeys_rc make_waiting(uint32_t number, uint64_t now) {
    return personkeys_make(personkeys_kit_store(), personkeys_kit_waiting(number), now);
}

static personkeys_rc destroy_waiting(uint32_t number, uint64_t now) {
    return personkeys_destroy(personkeys_kit_store(), personkeys_kit_waiting(number), now);
}

static void time_passes(ctest_t *test, uint32_t person, uint64_t now) {
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(person), now), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_change(personkeys_kit_store(), personkeys_kit_person(person)), PERSONKEYS_OK);
}

static size_t rows_listed(void) {
    (void)personkeys_kit_look(&found);
    return (found.list_bytes - PERSONKEYS_KIT_HEAD_BYTES) / sizeof(personkeys_gone);
}

static size_t rows_stored(void) {
    (void)personkeys_kit_look(&found);
    return (found.book_bytes - PERSONKEYS_KIT_FIRST_ROW) / PERSONKEYS_KIT_ROW_BYTES;
}

static void check_erased(ctest_t *test, personkeys_owner owner) {
    static personkeys_kit_text text;
    personkeys *store = personkeys_kit_store();
    CHECK_EQ_I64(test, personkeys_make(store, owner, limit), PERSONKEYS_ERASED);
    CHECK_EQ_I64(test, personkeys_change(store, owner), PERSONKEYS_ERASED);
    CHECK_EQ_I64(test, personkeys_kit_seal(owner, PERSONSEAL_NAME, ada_name, &text), PERSONKEYS_ERASED);
    CHECK_EQ_U64(test, text.length, 0);
}

static void t_ten_thousand(ctest_t *test) {
    CHECK(test, personkeys_kit_fresh());
    uint32_t made = 0;
    for (uint32_t number = 1; number <= MANY; number++) {
        uint64_t now = today + number * day;
        if (make_waiting(number, now) != PERSONKEYS_OK || destroy_waiting(number, now) != PERSONKEYS_OK) break;
        if (personkeys_kit_store()->count > PERSONKEYS_KEPT_DAYS + 1u) break;
        made++;
    }
    CHECK_EQ_U64(test, made, MANY);
    CHECK_EQ_U64(test, rows_listed(), PERSONKEYS_KEPT_DAYS);
    CHECK_EQ_U64(test, rows_stored(), PERSONKEYS_KEPT_DAYS + 1);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, personkeys_erasures(personkeys_kit_store()), MANY);
    check_erased(test, personkeys_kit_waiting(1));
    check_erased(test, personkeys_kit_waiting(MANY));
    CHECK_EQ_I64(test, make_waiting(MANY + 1, today + (uint64_t)MANY * day), PERSONKEYS_OK);
}

static void destroyed_at(ctest_t *test, uint64_t now) {
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, make_waiting(1, today), PERSONKEYS_OK);
    CHECK_EQ_I64(test, destroy_waiting(1, now), PERSONKEYS_OK);
}

static void check_kept_until(ctest_t *test, uint64_t end) {
    time_passes(test, 1, end - 1u);
    CHECK_EQ_U64(test, rows_listed(), 1);
    CHECK_EQ_U64(test, rows_stored(), 3);
    time_passes(test, 2, end);
    CHECK_EQ_U64(test, rows_listed(), 0);
    CHECK_EQ_U64(test, rows_stored(), 3);
}

static void t_thirty_days(ctest_t *test) {
    destroyed_at(test, today);
    check_kept_until(test, limit);
    destroyed_at(test, today + 1u);
    CHECK_EQ_I64(test, destroy_waiting(1, today + day * 2u), PERSONKEYS_OK);
    check_kept_until(test, limit + day);
    destroyed_at(test, today + day - 1u);
    check_kept_until(test, limit + day);
}

static void four_waiting(ctest_t *test) {
    CHECK(test, personkeys_kit_fresh() && personkeys_kit_look(&before_all));
    for (uint32_t number = 1; number <= 3u; number++) {
        CHECK_EQ_I64(test, make_waiting(number, today), PERSONKEYS_OK);
        CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_waiting(number), PERSONSEAL_NAME, ada_name, &texts[number]), PERSONKEYS_OK);
    }
    CHECK(test, personkeys_kit_look(&copy));
    CHECK_EQ_I64(test, destroy_waiting(1, today), PERSONKEYS_OK);
    CHECK_EQ_I64(test, destroy_waiting(3, today), PERSONKEYS_OK);
    CHECK_EQ_I64(test, make_waiting(4, limit), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_waiting(4), PERSONSEAL_NAME, ada_name, &texts[4]), PERSONKEYS_OK);
    CHECK_EQ_U64(test, rows_listed(), 2);
    CHECK_EQ_U64(test, rows_stored(), 3);
    CHECK(test, personkeys_kit_look(&newest));
}

static void check_forgotten(ctest_t *test) {
    CHECK_EQ_I64(test, personkeys_kit_open(&texts[1]), PERSONKEYS_ERASED);
    CHECK_EQ_I64(test, personkeys_kit_open(&texts[3]), PERSONKEYS_ERASED);
    check_erased(test, personkeys_kit_waiting(1));
    check_erased(test, personkeys_kit_waiting(3));
    CHECK_EQ_I64(test, destroy_waiting(1, limit), PERSONKEYS_OK);
}

static core_str_t key_in_copy(size_t place) {
    const uint8_t *row = copy.book + PERSONKEYS_KIT_FIRST_ROW + place * PERSONKEYS_KIT_ROW_BYTES;
    return (core_str_t){(const char *)row + PERSONKEYS_KIT_KEYS_PLACE, PERSONSEAL_KEY_BYTES};
}

static void t_forgotten_is_erased(ctest_t *test) {
    four_waiting(test);
    check_forgotten(test);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_forgotten(test);
    CHECK(test, personkeys_kit_reads(&texts[2], ada_name) && personkeys_kit_reads(&texts[4], ada_name));
    CHECK(test, personkeys_kit_look(&found) && personkeys_kit_same(&found, &newest));
}

static void t_older_copy(ctest_t *test) {
    four_waiting(test);
    CHECK(test, personkeys_kit_put_book(copy.book, copy.book_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&found) && personkeys_kit_holds(found.book, sizeof found.book, key_in_copy(2)));
    CHECK(test, !personkeys_kit_holds(found.book, sizeof found.book, key_in_copy(1)));
    CHECK(test, !personkeys_kit_holds(found.book, sizeof found.book, key_in_copy(3)));
    check_forgotten(test);
    CHECK(test, personkeys_kit_reads(&texts[2], ada_name));
    CHECK_EQ_I64(test, personkeys_kit_open(&texts[4]), PERSONKEYS_ERASED);
    check_erased(test, personkeys_kit_waiting(4));
    CHECK_EQ_I64(test, make_waiting(5, limit), PERSONKEYS_OK);
}

static void t_copy_from_before_all(ctest_t *test) {
    four_waiting(test);
    CHECK(test, personkeys_kit_put_book(before_all.book, before_all.book_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    for (uint32_t number = 1; number <= 4u; number++) check_erased(test, personkeys_kit_waiting(number));
    CHECK_EQ_U64(test, personkeys_erasures(personkeys_kit_store()), 4);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_erased(test, personkeys_kit_waiting(4));
    CHECK_EQ_I64(test, make_waiting(5, limit), PERSONKEYS_OK);
}

static void t_never_destroyed(ctest_t *test) {
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, make_waiting(1, today), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&copy));
    CHECK_EQ_I64(test, make_waiting(2, today), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_put_book(copy.book, copy.book_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, make_waiting(1, today), PERSONKEYS_HELD);
    check_erased(test, personkeys_kit_waiting(2));
}

static void t_older_list(ctest_t *test) {
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, make_waiting(1, today), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&copy));
    CHECK_EQ_I64(test, destroy_waiting(1, today), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&newest) && personkeys_kit_put_list(copy.list, copy.list_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&found) && personkeys_kit_same(&found, &newest));
    CHECK_EQ_I64(test, make_waiting(2, limit), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_put_list(newest.list, newest.list_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, rows_listed(), 1);
    CHECK_EQ_I64(test, make_waiting(2, limit), PERSONKEYS_HELD);
}

static void t_same_highest_number(ctest_t *test) {
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, make_waiting(1, today), PERSONKEYS_OK);
    CHECK_EQ_I64(test, make_waiting(2, today), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&copy));
    CHECK_EQ_I64(test, destroy_waiting(1, today), PERSONKEYS_OK);
    time_passes(test, 7, limit);
    CHECK(test, personkeys_kit_put_book(copy.book, copy.book_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&found) && personkeys_kit_holds(found.book, sizeof found.book, key_in_copy(2)));
    CHECK(test, !personkeys_kit_holds(found.book, sizeof found.book, key_in_copy(1)));
}

static void t_list_learns_highest(ctest_t *test) {
    destroyed_at(test, today);
    time_passes(test, 7, limit);
    CHECK(test, personkeys_kit_look(&copy));
    CHECK_EQ_I64(test, make_waiting(2, limit), PERSONKEYS_OK);
    CHECK_EQ_I64(test, destroy_waiting(2, limit), PERSONKEYS_OK);
    time_passes(test, 8, limit + (uint64_t)PERSONKEYS_KEPT_DAYS * day);
    CHECK(test, personkeys_kit_look(&newest) && personkeys_kit_put_list(copy.list, copy.list_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&found) && personkeys_kit_same(&found, &newest));
    CHECK(test, personkeys_kit_put_book(copy.book, copy.book_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    check_erased(test, personkeys_kit_waiting(2));
}

static void check_two_kept(ctest_t *test) {
    CHECK_EQ_U64(test, rows_listed(), 2);
    check_erased(test, personkeys_kit_person(7));
    check_erased(test, personkeys_kit_invitation(7));
}

static void t_people(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(7), today), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_invitation(7), today), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(7), today), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_invitation(7), today), PERSONKEYS_OK);
    time_passes(test, 8, limit);
    check_two_kept(test);
    time_passes(test, 9, limit + LONG_AFTER * day);
    check_two_kept(test);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_person(6), limit), PERSONKEYS_OK);
}

static void t_clock_goes_back(ctest_t *test) {
    static const uint64_t earlier[] = {0, 1, PERSONKEYS_KIT_NOW - LONG_AFTER * PERSONKEYS_KIT_DAY, PERSONKEYS_KIT_NOW - 1};
    destroyed_at(test, today);
    for (uint32_t index = 0; index < sizeof earlier / sizeof earlier[0]; index++) {
        time_passes(test, index + 1u, earlier[index]);
        CHECK_EQ_U64(test, rows_listed(), 1);
    }
}

static void t_wrong_clock(ctest_t *test) {
    static const uint64_t wrong[] = {0, (UINT16_MAX + 2u) * (uint64_t)PERSONKEYS_KIT_DAY, UINT64_MAX};
    for (size_t index = 0; index < sizeof wrong / sizeof wrong[0]; index++) {
        destroyed_at(test, wrong[index]);
        time_passes(test, 1, today);
        CHECK_EQ_U64(test, rows_listed(), index > 0u ? 1u : 0u);
        CHECK_EQ_I64(test, make_waiting(2, today), PERSONKEYS_OK);
        check_erased(test, personkeys_kit_waiting(1));
    }
}

static void t_day_is_stored(ctest_t *test) {
    destroyed_at(test, today + 1u);
    CHECK(test, personkeys_kit_look(&found));
    const uint8_t *row = found.book + PERSONKEYS_KIT_FIRST_ROW + PERSONKEYS_KIT_ROW_BYTES;
    const uint8_t *gone = found.list + PERSONKEYS_KIT_HEAD_BYTES;
    uint32_t stored = row[DAY_PLACE] * 256u + row[DAY_PLACE + 1];
    CHECK_EQ_U64(test, stored, today / day + 1u);
    CHECK_EQ_MEM(test, row + DAY_PLACE, 2, gone + DAY_PLACE, 2);
}

static void t_passed_over(ctest_t *test) {
    static personkeys_kit_text text;
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, make_waiting(3, today), PERSONKEYS_OK);
    CHECK_EQ_I64(test, destroy_waiting(5, today), PERSONKEYS_OK);
    check_erased(test, personkeys_kit_waiting(1));
    check_erased(test, personkeys_kit_waiting(4));
    CHECK_EQ_I64(test, make_waiting(3, today), PERSONKEYS_HELD);
    CHECK_EQ_I64(test, personkeys_change(personkeys_kit_store(), personkeys_kit_waiting(3)), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_change(personkeys_kit_store(), personkeys_kit_waiting(6)), PERSONKEYS_WRONG_KEY);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_waiting(6), PERSONSEAL_NAME, ada_name, &text), PERSONKEYS_WRONG_KEY);
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(1), today), PERSONKEYS_OK);
    CHECK_EQ_I64(test, make_waiting(6, today), PERSONKEYS_OK);
}

static void t_erasures_never_fall(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    destroyed_at(test, today);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(7), today), PERSONKEYS_OK);
    CHECK_EQ_U64(test, personkeys_erasures(store), 2);
    CHECK_EQ_I64(test, make_waiting(2, limit), PERSONKEYS_OK);
    CHECK_EQ_U64(test, rows_listed(), 2);
    CHECK_EQ_U64(test, personkeys_erasures(store), 2);
    CHECK_EQ_I64(test, destroy_waiting(2, limit), PERSONKEYS_OK);
    CHECK_EQ_U64(test, personkeys_erasures(store), 3);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, personkeys_erasures(store), 3);
}

static void t_failed_make(ctest_t *test) {
    destroyed_at(test, today);
    personkeys_kit_random_fails(true);
    CHECK_EQ_I64(test, make_waiting(9, limit), PERSONKEYS_E_RANDOM);
    personkeys_kit_random_fails(false);
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_NO_SPACE, 1));
    CHECK_EQ_I64(test, make_waiting(9, limit), PERSONKEYS_E_FILE);
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_NONE, 0));
    CHECK_EQ_I64(test, make_waiting(2, limit), PERSONKEYS_OK);
    CHECK_EQ_I64(test, make_waiting(9, limit), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, make_waiting(2, limit), PERSONKEYS_HELD);
    CHECK_EQ_U64(test, rows_listed(), 2);
}

CTEST_SUITE("personkeys_waiting", {"ten_thousand_waiting_keys_one_after_another", t_ten_thousand},
            {"a_destroyed_number_stays_for_30_days", t_thirty_days},
            {"a_forgotten_number_is_still_erased", t_forgotten_is_erased},
            {"an_older_copy_brings_no_forgotten_key_back", t_older_copy},
            {"a_copy_from_before_all_numbers_gives_none_twice", t_copy_from_before_all},
            {"a_number_that_was_never_destroyed_is_not_given_twice", t_never_destroyed},
            {"a_forgotten_key_leaves_an_older_copy_on_the_disk", t_same_highest_number},
            {"an_older_list_is_made_whole_again", t_older_list},
            {"an_older_list_learns_the_highest_number", t_list_learns_highest},
            {"people_are_never_forgotten", t_people},
            {"a_clock_that_goes_back_forgets_nothing", t_clock_goes_back},
            {"a_wrong_clock_gives_no_number_twice", t_wrong_clock},
            {"the_day_stands_beside_the_number", t_day_is_stored},
            {"a_number_that_was_passed_over_is_erased", t_passed_over},
            {"the_count_of_erasures_never_falls", t_erasures_never_fall},
            {"a_failed_make_uses_no_number_up", t_failed_make})
