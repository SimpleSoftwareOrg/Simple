#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/consentbook/tests/consentbook_bench.h"

enum { FIRST = CONSENTBOOK_BENCH_FIRST_TEXT, BOTH = CONSENTBOOK_USE_AND_TAPS };

static const consentbook_person *const waiter = &consentbook_bench_waiter;
static const consentbook_person *const visitor = &consentbook_bench_visitor;

static void expect_guests_off(ctest_t *test, const consentbook_settings *settings) {
    CHECK(test, consentbook_bench_restart(settings));
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_OFF);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_TAPS), CONSENTBOOK_OFF);
    CHECK_EQ_U64(test, consentbook_bench_book()->switched[1].word, CONSENTBOOK_OFF);
    CHECK_EQ_U64(test, consentbook_bench_say(visitor, BOTH, CONSENTBOOK_YES, FIRST), CONSENTBOOK_SWITCH_OFF);
    CHECK_EQ_U64(test, consentbook_bench_word(waiter, CONSENTBOOK_USE), settings->staff.word);
}

static void t_guests_need_the_legal_check(ctest_t *test) {
    for (uint8_t word = CONSENTBOOK_ASK; word <= CONSENTBOOK_ON; word++) {
        const consentbook_settings good = consentbook_bench_settings(word, FIRST);
        consentbook_settings changed = good;
        CHECK(test, consentbook_bench_open(&good));
        CHECK_EQ_U64(test, consentbook_bench_say(visitor, BOTH, CONSENTBOOK_YES, FIRST), CONSENTBOOK_TAKEN);
        CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ON);
        changed.guest.checked_day = 0;
        expect_guests_off(test, &changed);
        changed.guest.checked_day = CONSENTBOOK_DAY_LAST + 1;
        expect_guests_off(test, &changed);
        changed = good;
        memset(changed.guest.reference, 0, sizeof changed.guest.reference);
        expect_guests_off(test, &changed);
        changed.guest.checked_day = 0;
        expect_guests_off(test, &changed);
        changed.guest.checked_day = CONSENTBOOK_DAY_LAST;
        changed.guest.reference[CONSENTBOOK_DIGEST_BYTES - 1] = 1;
        CHECK(test, consentbook_bench_restart(&changed));
        CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_ON);
    }
}

static void t_an_unknown_number_is_off(ctest_t *test) {
    static const uint8_t unknown[] = {3, 128, 255};
    for (uint32_t index = 0; index < sizeof unknown; index++) {
        const consentbook_settings settings = consentbook_bench_settings(unknown[index], FIRST);
        CHECK(test, consentbook_bench_open(&settings));
        CHECK_EQ_U64(test, consentbook_bench_word(waiter, CONSENTBOOK_USE), CONSENTBOOK_OFF);
        CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_OFF);
        CHECK_EQ_U64(test, consentbook_bench_book()->switched[1].word, CONSENTBOOK_OFF);
    }
}

static void t_settings_that_say_nothing_are_off_and_add_no_event(ctest_t *test) {
    const consentbook_settings nothing = {.persons_most = 1};
    CHECK(test, consentbook_bench_open(&nothing));
    CHECK_EQ_U64(test, evtest_output_count(&consentbook_bench_kit()->bench), 0);
    CHECK_EQ_U64(test, consentbook_bench_word(waiter, CONSENTBOOK_USE), CONSENTBOOK_OFF);
    CHECK_EQ_U64(test, consentbook_bench_word(visitor, CONSENTBOOK_USE), CONSENTBOOK_OFF);
}

static void t_the_same_switch_twice_adds_no_event(ctest_t *test) {
    const consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    CHECK(test, consentbook_bench_open(&settings));
    CHECK_EQ_U64(test, consentbook_bench_switched(), 2);
    CHECK(test, consentbook_bench_restart(&settings));
    CHECK_EQ_U64(test, evtest_output_count(&consentbook_bench_kit()->bench), 0);
    CHECK(test, consentbook_bench_restart(&settings));
    CHECK_EQ_U64(test, evtest_output_count(&consentbook_bench_kit()->bench), 0);
}

static void expect_one_change(ctest_t *test, const consentbook_settings *settings, uint8_t person_class) {
    ev_head head = {0};
    const unsigned char *payload = NULL;
    const consentbook_switched expected = consentbook_switch_of(settings, person_class);
    CHECK(test, consentbook_bench_restart(settings));
    CHECK_EQ_U64(test, evtest_output_count(&consentbook_bench_kit()->bench), 1);
    CHECK(test, evtest_output(&consentbook_bench_kit()->bench, 0, &head, &payload));
    if (payload == NULL) return;
    CHECK_EQ_U64(test, head.kind, CONSENTBOOK_BENCH_SWITCHED);
    CHECK_EQ_U64(test, expected.person_class, person_class);
    CHECK_EQ_MEM(test, payload, head.len, &expected, sizeof expected);
    CHECK_EQ_MEM(test, &consentbook_bench_book()->switched[person_class - 1], sizeof expected, &expected, sizeof expected);
}

static void t_each_change_of_a_switch_adds_one_event(ctest_t *test) {
    consentbook_settings settings = consentbook_bench_settings(CONSENTBOOK_ASK, FIRST);
    CHECK(test, consentbook_bench_open(&settings));
    settings.staff.word = CONSENTBOOK_ON;
    expect_one_change(test, &settings, CONSENTBOOK_STAFF);
    settings.guest.word = CONSENTBOOK_OFF;
    expect_one_change(test, &settings, CONSENTBOOK_GUEST);
    settings.guest.checked_day++;
    expect_one_change(test, &settings, CONSENTBOOK_GUEST);
    settings.guest.reference[CONSENTBOOK_DIGEST_BYTES - 1]++;
    expect_one_change(test, &settings, CONSENTBOOK_GUEST);
    settings.staff.word = CONSENTBOOK_OFF;
    expect_one_change(test, &settings, CONSENTBOOK_STAFF);
}

CTEST_SUITE("consentbook_switch",
            {"guests_need_the_legal_check", t_guests_need_the_legal_check},
            {"an_unknown_number_is_off", t_an_unknown_number_is_off},
            {"settings_that_say_nothing_are_off_and_add_no_event", t_settings_that_say_nothing_are_off_and_add_no_event},
            {"the_same_switch_twice_adds_no_event", t_the_same_switch_twice_adds_no_event},
            {"each_change_of_a_switch_adds_one_event", t_each_change_of_a_switch_adds_one_event})
