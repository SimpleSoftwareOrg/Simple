#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/notices/foryou/from_accounts/tests/from_accounts_kit.h"

static from_accounts_out out_buf;
static from_accounts_fact fact_one;
static from_accounts_fact fact_two;
static notice_raise raise_one;
static notice_raise raise_two;
static notice_texts texts_one;
static notice_texts texts_two;

static void make_raise(ctest_t *test, const from_accounts_fact *fact, notice_raise *raise, notice_texts *texts) {
    CHECK_EQ_I64(test, from_accounts_make(fact, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_buf, raise, texts));
}

static void t_each_window_is_its_own_used_up_cause(ctest_t *test) {
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_USED_UP);
    fact_two = from_accounts_kit_fact(FROM_ACCOUNTS_USED_UP);
    fact_one.window = FROM_ACCOUNTS_WINDOW_FIVE_HOURS;
    fact_two.window = FROM_ACCOUNTS_WINDOW_WEEK;
    make_raise(test, &fact_one, &raise_one, &texts_one);
    make_raise(test, &fact_two, &raise_two, &texts_two);
    CHECK(test, memcmp(raise_one.subject, raise_two.subject, NOTICE_SUBJECT_BYTES) != 0);
    fact_two.group = 2;
    make_raise(test, &fact_two, &raise_one, &texts_one);
    CHECK(test, memcmp(raise_two.subject, raise_one.subject, NOTICE_SUBJECT_BYTES) != 0);
}

static void check_pace_words_name_the_group(ctest_t *test, from_accounts_state state, const char *first, const char *second) {
    fact_one = from_accounts_kit_fact(state);
    fact_one.group = 0;
    make_raise(test, &fact_one, &raise_one, &texts_one);
    CHECK(test, from_accounts_kit_text_is(texts_one.words, first));
    fact_one.group = 2;
    make_raise(test, &fact_one, &raise_one, &texts_one);
    CHECK(test, from_accounts_kit_text_is(texts_one.words, second));
}

static void t_two_weekly_limits_of_one_account_have_their_own_pace_words(ctest_t *test) {
    check_pace_words_name_the_group(test, FROM_ACCOUNTS_TOO_FAST,
                                    "Account 2 is used too fast. Forecast at reset: 1200 per mille. Goal: 900 per mille. "
                                    "Slow down is proposed at the end time shown. 4 pieces of work wait.",
                                    "Account 2 is used too fast. Group 2. Forecast at reset: 1200 per mille. Goal: 900 per mille. "
                                    "Slow down is proposed at the end time shown. 4 pieces of work wait.");
    check_pace_words_name_the_group(test, FROM_ACCOUNTS_TOO_SLOWLY,
                                    "Account 2 is used too slowly. Forecast at reset: 1200 per mille. Goal: 900 per mille. "
                                    "Wait end is in the field. 4 pieces of work wait.",
                                    "Account 2 is used too slowly. Group 2. Forecast at reset: 1200 per mille. Goal: 900 per mille. "
                                    "Wait end is in the field. 4 pieces of work wait.");
}

static void check_cause_and_its_end(ctest_t *test, from_accounts_state raised, from_accounts_state ended, uint16_t kind) {
    static const uint8_t week_cause[NOTICE_SUBJECT_BYTES] = {2, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 1, 0, 0, 0};
    notice_over over;
    fact_one = from_accounts_kit_fact(raised);
    fact_one.empty = (emptyrule_answer){.verdict = EMPTYRULE_WILL_BE_EMPTY, .fits_ppm = 400000, .needed_ppm = 600000};
    make_raise(test, &fact_one, &raise_one, &texts_one);
    CHECK_EQ_U64(test, raise_one.kind, kind);
    CHECK(test, memcmp(raise_one.subject, week_cause, NOTICE_SUBJECT_BYTES) == 0);
    fact_one.state = ended;
    fact_one.account_answered = true;
    fact_one.empty = (emptyrule_answer){.verdict = EMPTYRULE_ENOUGH};
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_over(&out_buf, &over));
    CHECK_EQ_U64(test, over.kind, kind);
    CHECK(test, memcmp(over.subject, raise_one.subject, NOTICE_SUBJECT_BYTES) == 0);
}

static void t_what_ends_an_entry_has_the_cause_of_its_raise(ctest_t *test) {
    check_cause_and_its_end(test, FROM_ACCOUNTS_USED_UP, FROM_ACCOUNTS_BACK, NOTICE_KIND_LIMIT_USED_UP);
    check_cause_and_its_end(test, FROM_ACCOUNTS_EMPTY_EARLY, FROM_ACCOUNTS_EMPTY_EARLY, NOTICE_KIND_LIMIT_EMPTY_EARLY);
    check_cause_and_its_end(test, FROM_ACCOUNTS_RESET_UNUSED, FROM_ACCOUNTS_RESET_GONE, NOTICE_KIND_RESET_UNUSED);
}

static void check_plain_number_title(ctest_t *test, from_accounts_state state) {
    fact_one = from_accounts_kit_fact(state);
    fact_one.account = UINT64_MAX;
    fact_one.window = UINT32_MAX;
    fact_one.group = UINT32_MAX;
    fact_one.forecast_permille = UINT32_MAX;
    fact_one.goal_permille = UINT32_MAX;
    fact_one.holds_up = UINT32_MAX;
    fact_one.until_known = false;
    fact_one.until_s = 0;
    fact_one.empty = (emptyrule_answer){.verdict = EMPTYRULE_WILL_BE_EMPTY, .guessed = UINT32_MAX,
                                        .fits_ppm = UINT64_MAX, .needed_ppm = UINT64_MAX - 1u};
    make_raise(test, &fact_one, &raise_one, &texts_one);
    CHECK(test, from_accounts_kit_text_is(texts_one.title, "Account 18446744073709551615"));
    CHECK_EQ_U64(test, raise_one.text_person, 0);
    CHECK_EQ_U64(test, raise_one.text_seal, 0);
    CHECK_EQ_U64(test, raise_one.words_seal, 0);
}

static void t_the_title_is_the_number_and_the_largest_numbers_fit(ctest_t *test) {
    check_plain_number_title(test, FROM_ACCOUNTS_TOO_FAST);
    check_plain_number_title(test, FROM_ACCOUNTS_TOO_SLOWLY);
    check_plain_number_title(test, FROM_ACCOUNTS_USED_UP);
    check_plain_number_title(test, FROM_ACCOUNTS_EMPTY_EARLY);
    check_plain_number_title(test, FROM_ACCOUNTS_RESET_UNUSED);
    check_plain_number_title(test, FROM_ACCOUNTS_MONEY_LIMIT);
}

CTEST_SUITE("from_accounts_cause",
            {"each_window_is_its_own_used_up_cause", t_each_window_is_its_own_used_up_cause},
            {"two_weekly_limits_of_one_account_have_their_own_pace_words", t_two_weekly_limits_of_one_account_have_their_own_pace_words},
            {"what_ends_an_entry_has_the_cause_of_its_raise", t_what_ends_an_entry_has_the_cause_of_its_raise},
            {"the_title_is_the_number_and_the_largest_numbers_fit", t_the_title_is_the_number_and_the_largest_numbers_fit})
