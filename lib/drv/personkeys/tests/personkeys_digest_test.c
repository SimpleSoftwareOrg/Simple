#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"

enum { DIGEST_PLACE = 48, DIGEST_KEY_PLACE = 8, MANY_CHANGES = 4, COPIED_NUMBER = 3, LOWEST_ALLOWED = 7 };

static const char ada_address[] = "ada@club.example";

static personkeys_kit_image image;

static personkeys_marks marks_of(const char *address) {
    personkeys_marks marks;
    if (personkeys_digests(personkeys_kit_store(), core_str_from_cstr(address), &marks) != PERSONKEYS_OK) marks.count = 0;
    return marks;
}

static bool same_mark(const personkeys_mark *left, const personkeys_mark *right) {
    return left->number == right->number && memcmp(left->digest, right->digest, sizeof left->digest) == 0;
}

static void t_one_address(ctest_t *test) {
    static const char *const others[] = {"Ada@Club.Example", " ada@club.example", "ADA@CLUB.EXAMPLE\t"};
    CHECK(test, personkeys_kit_fresh());
    personkeys_marks first = marks_of(ada_address);
    CHECK(test, first.count == 1u && first.mark[0].number == 1u);
    for (size_t index = 0; index < sizeof others / sizeof others[0]; index++) {
        personkeys_marks other = marks_of(others[index]);
        CHECK(test, other.count == 1u && same_mark(&first.mark[0], &other.mark[0]));
    }
    personkeys_marks another = marks_of("ada@club.exampl");
    CHECK(test, another.count == 1u && !same_mark(&first.mark[0], &another.mark[0]));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    another = marks_of(ada_address);
    CHECK(test, same_mark(&first.mark[0], &another.mark[0]));
    CHECK_EQ_I64(test, personkeys_digests(personkeys_kit_store(), core_str_from_cstr(" "), &another), PERSONKEYS_E_ARG);
    CHECK_EQ_U64(test, another.count, 0);
}

static void check_two(ctest_t *test, const personkeys_marks *expected) {
    personkeys_marks marks = marks_of(ada_address);
    CHECK_EQ_U64(test, marks.count, 2);
    CHECK(test, same_mark(&marks.mark[0], &expected->mark[0]) && same_mark(&marks.mark[1], &expected->mark[1]));
}

static void t_two_keys(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    CHECK(test, personkeys_kit_fresh());
    personkeys_marks before = marks_of(ada_address);
    CHECK_EQ_I64(test, personkeys_digest_begin(store, 0), PERSONKEYS_OK);
    personkeys_marks both = marks_of(ada_address);
    CHECK(test, both.count == 2u && both.mark[0].number == 2u && same_mark(&both.mark[1], &before.mark[0]));
    CHECK(test, memcmp(both.mark[0].digest, both.mark[1].digest, PERSONSEAL_DIGEST_BYTES) != 0);
    CHECK_EQ_I64(test, personkeys_digest_begin(store, 0), PERSONKEYS_HELD);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_digest_begin(store, 0), PERSONKEYS_HELD);
    check_two(test, &both);
    CHECK_EQ_I64(test, personkeys_digest_end(store), PERSONKEYS_OK);
    personkeys_marks again = marks_of(ada_address);
    CHECK(test, again.count == 1u && same_mark(&again.mark[0], &both.mark[0]));
}

static void t_old_key_is_gone(ctest_t *test) {
    uint8_t old_key[PERSONSEAL_KEY_BYTES];
    core_str_t view = {(const char *)old_key, sizeof old_key};
    CHECK(test, personkeys_kit_fresh() && personkeys_kit_look(&image));
    memcpy(old_key, image.book + DIGEST_PLACE + DIGEST_KEY_PLACE, sizeof old_key);
    CHECK_EQ_I64(test, personkeys_digest_begin(personkeys_kit_store(), 0), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&image) && personkeys_kit_holds(image.book, sizeof image.book, view));
    CHECK_EQ_I64(test, personkeys_digest_end(personkeys_kit_store()), PERSONKEYS_OK);
    CHECK(test, personkeys_kit_look(&image) && !personkeys_kit_holds(image.book, sizeof image.book, view));
    CHECK(test, !personkeys_kit_holds(personkeys_kit_store(), sizeof(personkeys), view));
}

static void t_ending_twice(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    CHECK(test, personkeys_kit_fresh());
    uint64_t steps = simfs_steps(personkeys_kit_disk());
    CHECK_EQ_I64(test, personkeys_digest_end(store), PERSONKEYS_OK);
    CHECK_EQ_U64(test, simfs_steps(personkeys_kit_disk()), steps);
    CHECK_EQ_U64(test, marks_of(ada_address).mark[0].number, 1);
    for (uint32_t change = 0; change < MANY_CHANGES; change++) {
        CHECK_EQ_I64(test, personkeys_digest_begin(store, 0), PERSONKEYS_OK);
        CHECK_EQ_I64(test, personkeys_digest_end(store), PERSONKEYS_OK);
        CHECK_EQ_I64(test, personkeys_digest_end(store), PERSONKEYS_OK);
        CHECK_EQ_U64(test, marks_of(ada_address).mark[0].number, change + 2u);
    }
    CHECK_EQ_U64(test, personkeys_erasures(store), 0);
}

static void t_the_last_number(ctest_t *test) {
    CHECK(test, personkeys_kit_fresh() && personkeys_kit_look(&image));
    image.book[DIGEST_PLACE] = UINT8_MAX;
    image.book[DIGEST_PLACE + 1] = UINT8_MAX - 1;
    personkeys_kit_sum(image.book, image.book_bytes);
    CHECK(test, personkeys_kit_put_book(image.book, image.book_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_digest_begin(personkeys_kit_store(), 0), PERSONKEYS_OK);
    CHECK_EQ_U64(test, marks_of(ada_address).mark[0].number, UINT16_MAX);
    CHECK_EQ_I64(test, personkeys_digest_end(personkeys_kit_store()), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_digest_begin(personkeys_kit_store(), 0), PERSONKEYS_E_FULL);
    CHECK_EQ_U64(test, marks_of(ada_address).count, 1);
}

static void three_changes(ctest_t *test) {
    CHECK(test, personkeys_kit_fresh());
    for (uint32_t number = 2; number <= COPIED_NUMBER; number++) {
        CHECK_EQ_I64(test, personkeys_digest_begin(personkeys_kit_store(), number), PERSONKEYS_OK);
        CHECK_EQ_I64(test, personkeys_digest_end(personkeys_kit_store()), PERSONKEYS_OK);
    }
    CHECK(test, personkeys_kit_look(&image));
}

static void t_above_the_events(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    three_changes(test);
    for (uint32_t number = COPIED_NUMBER + 1; number < LOWEST_ALLOWED; number++) {
        CHECK_EQ_I64(test, personkeys_digest_begin(store, 0), PERSONKEYS_OK);
        CHECK_EQ_I64(test, personkeys_digest_end(store), PERSONKEYS_OK);
        CHECK_EQ_U64(test, marks_of(ada_address).mark[0].number, number);
    }
    CHECK(test, personkeys_kit_put_book(image.book, image.book_bytes));
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, marks_of(ada_address).mark[0].number, COPIED_NUMBER);
    CHECK_EQ_I64(test, personkeys_digest_begin(store, LOWEST_ALLOWED), PERSONKEYS_OK);
    CHECK_EQ_U64(test, marks_of(ada_address).mark[0].number, LOWEST_ALLOWED);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, marks_of(ada_address).mark[0].number, LOWEST_ALLOWED);
    CHECK_EQ_U64(test, marks_of(ada_address).mark[1].number, COPIED_NUMBER);
}

static void t_lowest_allowed(ctest_t *test) {
    static const uint32_t lowest[] = {0, COPIED_NUMBER, COPIED_NUMBER + 1, COPIED_NUMBER + 2, UINT16_MAX};
    for (size_t index = 0; index < sizeof lowest / sizeof lowest[0]; index++) {
        uint32_t expected = lowest[index] > COPIED_NUMBER ? lowest[index] : COPIED_NUMBER + 1;
        three_changes(test);
        CHECK_EQ_I64(test, personkeys_digest_begin(personkeys_kit_store(), lowest[index]), PERSONKEYS_OK);
        CHECK_EQ_U64(test, marks_of(ada_address).mark[0].number, expected);
    }
    three_changes(test);
    CHECK_EQ_I64(test, personkeys_digest_begin(personkeys_kit_store(), UINT16_MAX + 1), PERSONKEYS_E_FULL);
    CHECK_EQ_I64(test, personkeys_digest_begin(personkeys_kit_store(), UINT32_MAX), PERSONKEYS_E_FULL);
    CHECK_EQ_U64(test, marks_of(ada_address).count, 1);
}

CTEST_SUITE("personkeys_digest", {"one_address_has_one_digest", t_one_address},
            {"while_the_key_is_changed_there_are_two_digests", t_two_keys},
            {"the_old_key_of_the_digests_is_gone", t_old_key_is_gone},
            {"ending_a_change_twice_changes_nothing", t_ending_twice},
            {"after_the_last_number_the_key_stays", t_the_last_number},
            {"a_new_digest_key_is_above_the_events", t_above_the_events},
            {"the_larger_of_both_numbers_is_taken", t_lowest_allowed})
