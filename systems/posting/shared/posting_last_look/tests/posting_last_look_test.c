#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_last_look/posting_last_look.h"

enum { LOOK_CHANNEL = 3, LOOK_DAY = 20000, LOOK_ORDER = 10 };

static const int64_t LOOK_DUE = 1728000000;

static posting_last_look_book look_book;

static posting_stay look_at(int64_t late_s, int32_t today) {
    const posting_last_look_post post = {.order = LOOK_ORDER, .due_utc = LOOK_DUE, .due_day = LOOK_DAY, .today = today, .channel = LOOK_CHANNEL};
    return posting_last_look_why(&look_book, &post, LOOK_DUE + late_s);
}

static posting_stay look_now(void) {
    return look_at(0, LOOK_DAY);
}

static void t_look_nothing_was_set(ctest_t *test) {
    const posting_last_look_post strange = {.due_utc = LOOK_DUE, .channel = 0};
    memset(&look_book, 0, sizeof look_book);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_NOT);
    CHECK_EQ_U64(test, look_at(21600, LOOK_DAY), POSTING_STAY_NOT);
    CHECK_EQ_U64(test, look_at(21601, LOOK_DAY), POSTING_STAY_LATE);
    CHECK_EQ_U64(test, look_at(-LOOK_DUE, LOOK_DAY), POSTING_STAY_NOT);
    CHECK_EQ_U64(test, posting_last_look_why(&look_book, &strange, INT64_MAX), POSTING_STAY_NOT);
}

static void t_look_the_limit_a_person_set(ctest_t *test) {
    memset(&look_book, 0, sizeof look_book);
    posting_last_look_limit(&look_book, 600);
    posting_last_look_limit(&look_book, 59);
    CHECK_EQ_U64(test, look_at(600, LOOK_DAY), POSTING_STAY_NOT);
    CHECK_EQ_U64(test, look_at(601, LOOK_DAY), POSTING_STAY_LATE);
}

static void t_look_the_switch_of_its_own_channel(ctest_t *test) {
    memset(&look_book, 0, sizeof look_book);
    posting_last_look_switch(&look_book, LOOK_CHANNEL + 1u, false);
    posting_last_look_switch(&look_book, 0, false);
    posting_last_look_switch(&look_book, POSTING_LAST_LOOK_CHANNELS + 1u, false);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_NOT);
    posting_last_look_switch(&look_book, LOOK_CHANNEL, false);
    CHECK_EQ_U64(test, look_at(99999, LOOK_DAY), POSTING_STAY_OFF);
    posting_last_look_switch(&look_book, LOOK_CHANNEL, true);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_NOT);
}

static void t_look_a_disabled_channel(ctest_t *test) {
    memset(&look_book, 0, sizeof look_book);
    posting_last_look_enabled(&look_book, 0, false);
    posting_last_look_enabled(&look_book, LOOK_CHANNEL, false);
    posting_last_look_switch(&look_book, LOOK_CHANNEL, true);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_OFF);
    posting_last_look_enabled(&look_book, LOOK_CHANNEL, true);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_NOT);
}

static void t_look_a_date_counts_when_it_became_quiet_later(ctest_t *test) {
    memset(&look_book, 0, sizeof look_book);
    posting_last_look_date_quiet(&look_book, LOOK_DAY, LOOK_ORDER - 1);
    posting_last_look_date_quiet(&look_book, LOOK_DAY, LOOK_ORDER + 1);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_NOT);
    posting_last_look_date_open(&look_book, LOOK_DAY);
    posting_last_look_date_quiet(&look_book, LOOK_DAY, LOOK_ORDER + 1);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_QUIET);
    posting_last_look_date_open(&look_book, LOOK_DAY);
    posting_last_look_date_open(&look_book, LOOK_DAY);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_NOT);
}

static void t_look_today_counts_as_well(ctest_t *test) {
    memset(&look_book, 0, sizeof look_book);
    posting_last_look_date_quiet(&look_book, LOOK_DAY + 1, LOOK_ORDER + 1);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_NOT);
    CHECK_EQ_U64(test, look_at(60, LOOK_DAY + 1), POSTING_STAY_QUIET);
    CHECK_EQ_U64(test, look_at(60, -1), POSTING_STAY_NOT);
}

static void t_look_a_weekday_counts_when_it_became_quiet_later(ctest_t *test) {
    memset(&look_book, 0, sizeof look_book);
    posting_last_look_weekdays(&look_book, LOOK_CHANNEL, 0x7f, LOOK_ORDER - 1);
    posting_last_look_weekdays(&look_book, LOOK_CHANNEL, 0x7f, LOOK_ORDER + 1);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_NOT);
    posting_last_look_weekdays(&look_book, LOOK_CHANNEL, 0, LOOK_ORDER + 2);
    posting_last_look_weekdays(&look_book, LOOK_CHANNEL + 1u, 0x7f, LOOK_ORDER + 2);
    posting_last_look_weekdays(&look_book, 0, 0x7f, LOOK_ORDER + 2);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_NOT);
    posting_last_look_weekdays(&look_book, LOOK_CHANNEL, 0x7f, LOOK_ORDER + 3);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_QUIET);
}

static void t_look_a_full_book_takes_no_more_dates(ctest_t *test) {
    memset(&look_book, 0, sizeof look_book);
    posting_last_look_date_quiet(&look_book, -1, LOOK_ORDER + 1);
    for (int32_t extra = 1; extra <= POSTING_LAST_LOOK_DATES; extra++) posting_last_look_date_quiet(&look_book, LOOK_DAY + extra, LOOK_ORDER + 1);
    posting_last_look_date_quiet(&look_book, LOOK_DAY, LOOK_ORDER + 1);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_NOT);
    posting_last_look_date_open(&look_book, LOOK_DAY + 1);
    posting_last_look_date_quiet(&look_book, LOOK_DAY, LOOK_ORDER + 1);
    CHECK_EQ_U64(test, look_now(), POSTING_STAY_QUIET);
}

CTEST_SUITE("posting_last_look",
            {"nothing_was_set", t_look_nothing_was_set},
            {"the_limit_a_person_set", t_look_the_limit_a_person_set},
            {"the_switch_of_its_own_channel", t_look_the_switch_of_its_own_channel},
            {"a_disabled_channel", t_look_a_disabled_channel},
            {"a_date_counts_when_it_became_quiet_later", t_look_a_date_counts_when_it_became_quiet_later},
            {"today_counts_as_well", t_look_today_counts_as_well},
            {"a_weekday_counts_when_it_became_quiet_later", t_look_a_weekday_counts_when_it_became_quiet_later},
            {"a_full_book_takes_no_more_dates", t_look_a_full_book_takes_no_more_dates})
