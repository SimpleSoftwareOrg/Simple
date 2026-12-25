#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/usekey/tests/usekey_kit.h"

static const char ticket_day_one[] = "01010201030000004b510000c63fec07456cf33c29000000a41c04b3b62314860a8c4345575a3449";
static const char ticket_day_two[] = "01010201030000004c5100006b9e032bba8b0a97290000005aa1255c400be4d1c7251b35a9d97392";
static const char ticket_taps[] = "01010202030000004b510000000000000000000029000000dc38d5b1d6ce6d5d58e6db234ed7ec5e";
static const char ticket_second[] = "01010201030000004b510000fc240108f7752bf7290000009d56a241210cfa84cc6f6f506161cd4d";
static const char ticket_two_back[] = "010102010300000049510000eb9a84df710e2fca290000005a1c67f84987bd2689b1c16b5209edc5";

static usekey_kit day_kit;
static char day_text[USEMARK_TICKET_SIGNS + 1];

static void t_midnight_changes_the_key(ctest_t *test) {
    usekey_kit_open(&day_kit);
    for (int64_t sec = USEKEY_DAY_S - 10; sec <= USEKEY_DAY_S + 1; sec++) {
        usekey_kit_turn(&day_kit, (int64_t)USEKEY_KIT_MIDNIGHT + sec);
        CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
        if (sec == USEKEY_DAY_S - 1) CHECK_EQ_STR(test, day_text, ticket_day_one);
        if (sec >= USEKEY_DAY_S) CHECK_EQ_STR(test, day_text, ticket_day_two);
    }
    CHECK_EQ_U64(test, day_kit.filled, 2);
    CHECK(test, usekey_kit_day_hex(&day_kit, USEKEY_KIT_DAY) != NULL);
    CHECK(test, usekey_kit_day_hex(&day_kit, USEKEY_KIT_DAY + 1u) != NULL);
}

static void check_old_key_step(ctest_t *test, int64_t sec, int64_t die_at, bool expects_old) {
    int64_t now_s = (int64_t)USEKEY_KIT_MIDNIGHT + USEKEY_DAY_S + sec;
    if (sec == die_at + 1) {
        CHECK(test, usekey_kit_day_hex(&day_kit, USEKEY_KIT_DAY + 1u) != NULL);
        CHECK(test, (usekey_kit_day_hex(&day_kit, USEKEY_KIT_DAY) != NULL) == expects_old);
    }
    if (sec == USEKEY_OLD_S - 1) {
        CHECK(test, usekey_kit_has_key_bytes(&day_kit, 1));
        CHECK(test, usekey_kit_gate_opens(&day_kit, ticket_day_one, now_s));
    }
    if (sec == USEKEY_OLD_S) {
        CHECK(test, !usekey_kit_has_key_bytes(&day_kit, 1));
        CHECK(test, !usekey_kit_gate_opens(&day_kit, ticket_day_one, now_s));
    }
}

static void check_old_key_run(ctest_t *test, int64_t die_at, bool expects_old) {
    usekey_kit_open(&day_kit);
    usekey_kit_turn(&day_kit, (int64_t)USEKEY_KIT_MIDNIGHT + USEKEY_DAY_S - 1);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
    CHECK_EQ_STR(test, day_text, ticket_day_one);
    for (int64_t sec = 0; sec <= USEKEY_OLD_S; sec++) {
        if (sec == die_at) usekey_kit_gate_dies(&day_kit);
        usekey_kit_turn(&day_kit, (int64_t)USEKEY_KIT_MIDNIGHT + USEKEY_DAY_S + sec);
        check_old_key_step(test, sec, die_at, expects_old);
    }
    if (!expects_old) CHECK(test, usekey_kit_day_hex(&day_kit, USEKEY_KIT_DAY) == NULL);
}

static void t_the_old_key_lives_for_ten_minutes(ctest_t *test) {
    check_old_key_run(test, USEKEY_OLD_S - 10, true);
    check_old_key_run(test, USEKEY_OLD_S, false);
}

static void t_a_ticket_for_taps_has_no_mark(ctest_t *test) {
    usekey_person person = {7, USEMARK_STAFF, 2, USEMARK_TAPS, USEMARK_ON};
    usekey_kit_open(&day_kit);
    usekey_kit_turn(&day_kit, USEKEY_KIT_MIDNIGHT);
    memset(day_text, 0, sizeof day_text);
    CHECK_EQ_U64(test, usekey_ticket(&day_kit.key, &person, day_text), USEMARK_ON);
    CHECK_EQ_STR(test, day_text, ticket_taps);
}

static void t_a_second_key_for_one_day(ctest_t *test) {
    const char *hex = NULL;
    usekey_kit_open(&day_kit);
    usekey_kit_turn(&day_kit, USEKEY_KIT_MIDNIGHT);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
    usekey_kit_turn(&day_kit, -1);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_OFF);
    usekey_kit_turn(&day_kit, (int64_t)USEKEY_KIT_MIDNIGHT + 2);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
    CHECK_EQ_STR(test, day_text, ticket_second);
    CHECK_EQ_U64(test, day_kit.filled, 2);
    CHECK_EQ_U64(test, day_kit.tries, 1);
    CHECK_EQ_U64(test, day_kit.told, 2);
    CHECK_EQ_U64(test, day_kit.key_count, 1);
    hex = usekey_kit_day_hex(&day_kit, USEKEY_KIT_DAY);
    CHECK(test, hex != NULL && hex[0] == '2' && hex[63] == '2');
    CHECK(test, usekey_kit_gate_opens(&day_kit, day_text, (int64_t)USEKEY_KIT_MIDNIGHT + 2));
    CHECK_EQ_U64(test, day_kit.lines_said, 1);
}

static void t_no_time_no_key(ctest_t *test) {
    usekey_kit_open(&day_kit);
    usekey_kit_turn(&day_kit, -1);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_OFF);
    CHECK_EQ_U64(test, usekey_why_of(&day_kit.key), USEKEY_NO_TIME);
    usekey_kit_turn(&day_kit, (int64_t)(USEMARK_DAY_LAST + 1u) * USEKEY_DAY_S);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_OFF);
    CHECK_EQ_U64(test, day_kit.lines_said, 1);
    CHECK_EQ_U64(test, day_kit.filled, 0);
    CHECK_EQ_U64(test, day_kit.tries, 0);
    usekey_kit_turn(&day_kit, USEKEY_KIT_MIDNIGHT);
    CHECK_EQ_U64(test, day_kit.filled, 1);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
}

static void t_the_last_day(ctest_t *test) {
    usekey_kit_open(&day_kit);
    usekey_kit_turn(&day_kit, (int64_t)USEMARK_DAY_LAST * USEKEY_DAY_S);
    CHECK_EQ_U64(test, day_kit.filled, 1);
    CHECK(test, usekey_kit_day_hex(&day_kit, USEMARK_DAY_LAST) != NULL);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
}

static void t_the_clock_goes_back_over_midnight(ctest_t *test) {
    int64_t base = (int64_t)USEKEY_KIT_MIDNIGHT;
    usekey_kit_open(&day_kit);
    usekey_kit_turn(&day_kit, base + USEKEY_DAY_S - 1);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
    CHECK_EQ_STR(test, day_text, ticket_day_one);
    usekey_kit_turn(&day_kit, base + USEKEY_DAY_S);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
    CHECK_EQ_STR(test, day_text, ticket_day_two);
    usekey_kit_turn(&day_kit, base + USEKEY_DAY_S - 1);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
    CHECK_EQ_STR(test, day_text, ticket_day_one);
    usekey_kit_turn(&day_kit, base + USEKEY_DAY_S);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
    CHECK_EQ_STR(test, day_text, ticket_day_two);
    CHECK_EQ_U64(test, day_kit.filled, 2);
}

static void t_the_clock_goes_back_two_days(ctest_t *test) {
    usekey_kit_open(&day_kit);
    usekey_kit_turn(&day_kit, USEKEY_KIT_MIDNIGHT);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
    usekey_kit_turn(&day_kit, (int64_t)USEKEY_KIT_MIDNIGHT - 2 * USEKEY_DAY_S);
    CHECK_EQ_U64(test, day_kit.filled, 2);
    CHECK(test, !usekey_kit_has_key_bytes(&day_kit, 1));
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
    CHECK_EQ_STR(test, day_text, ticket_two_back);
}

static void t_no_random_no_key(ctest_t *test) {
    usekey_kit_open(&day_kit);
    day_kit.random_fails = true;
    for (uint32_t turn = 0; turn < 3; turn++) {
        usekey_kit_turn(&day_kit, (int64_t)USEKEY_KIT_MIDNIGHT + turn);
        CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_OFF);
        CHECK_EQ_U64(test, usekey_why_of(&day_kit.key), USEKEY_NO_RANDOM);
        CHECK(test, usekey_kit_is_zero(day_kit.key.slots[USEKEY_KIT_DAY % USEKEY_SLOTS].key, USEMARK_KEY_BYTES));
    }
    CHECK_EQ_U64(test, day_kit.lines_said, 1);
    day_kit.random_fails = false;
    usekey_kit_turn(&day_kit, (int64_t)USEKEY_KIT_MIDNIGHT + 3);
    CHECK_EQ_U64(test, day_kit.filled, 1);
    CHECK_EQ_U64(test, usekey_kit_ticket(&day_kit, USEMARK_ON, day_text), USEMARK_ON);
}

static void check_word(ctest_t *test, const usekey_person *person, uint8_t wanted) {
    memset(day_text, 'x', USEMARK_TICKET_SIGNS);
    CHECK_EQ_U64(test, usekey_ticket(&day_kit.key, person, day_text), wanted);
    if (wanted != USEMARK_ON) CHECK(test, usekey_kit_is_zero(day_text, USEMARK_TICKET_SIGNS));
}

static void t_the_words(ctest_t *test) {
    usekey_person person = {7, USEMARK_STAFF, 2, USEMARK_USE, USEMARK_OFF};
    usekey_kit_open(&day_kit);
    usekey_kit_turn(&day_kit, USEKEY_KIT_MIDNIGHT);
    check_word(test, &person, USEMARK_OFF);
    person.word = USEMARK_ASK;
    check_word(test, &person, USEMARK_ASK);
    person.word = USEMARK_ON;
    check_word(test, &person, USEMARK_ON);
    person.word = 3;
    check_word(test, &person, USEMARK_OFF);
    person = (usekey_person){0, USEMARK_STAFF, 2, USEMARK_USE, USEMARK_ON};
    check_word(test, &person, USEMARK_OFF);
    person = (usekey_person){7, 3, 2, USEMARK_USE, USEMARK_ON};
    check_word(test, &person, USEMARK_OFF);
}

CTEST_SUITE("usekey_day",
            {"midnight_changes_the_key", t_midnight_changes_the_key},
            {"the_old_key_lives_for_ten_minutes", t_the_old_key_lives_for_ten_minutes},
            {"a_ticket_for_taps_has_no_mark", t_a_ticket_for_taps_has_no_mark},
            {"a_second_key_for_one_day", t_a_second_key_for_one_day},
            {"no_time_no_key", t_no_time_no_key},
            {"the_last_day", t_the_last_day},
            {"the_clock_goes_back_over_midnight", t_the_clock_goes_back_over_midnight},
            {"the_clock_goes_back_two_days", t_the_clock_goes_back_two_days},
            {"no_random_no_key", t_no_random_no_key},
            {"the_words", t_the_words})
