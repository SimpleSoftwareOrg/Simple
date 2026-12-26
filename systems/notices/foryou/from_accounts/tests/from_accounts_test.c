#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/noticerule/noticerule.h"
#include "systems/notices/foryou/from_accounts/tests/from_accounts_kit.h"

static from_accounts_out out_buf;
static from_accounts_out out_two;
static from_accounts_fact fact_one;
static from_accounts_fact fact_two;
static notice_raise raise_one;
static notice_raise raise_two;
static notice_texts texts_one;
static notice_texts texts_two;

static void expect_stays_at(ctest_t *test, const notice_raise *raise, uint32_t now_s) {
    noticerule_entry entry = {
        .until = raise->until_s, .facts = raise->facts, .choices = raise->choices,
        .proposal = raise->proposal, .can_undo = raise->can_undo != 0,
    };
    CHECK_EQ_I64(test, noticerule_silence(&entry, now_s), NOTICERULE_STAY);
}

static void expect_over_kind(ctest_t *test, uint16_t want_kind, uint32_t window, uint32_t group) {
    uint8_t expected[NOTICE_SUBJECT_BYTES];
    notice_over over;
    from_accounts_subject(FROM_ACCOUNTS_KIT_ACCOUNT, window, group, expected);
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_over(&out_buf, &over));
    CHECK(test, memcmp(over.subject, expected, NOTICE_SUBJECT_BYTES) == 0);
    CHECK_EQ_U64(test, over.kind, want_kind);
    CHECK_EQ_U64(test, over.how, NOTICE_HOW_OVER);
    CHECK_EQ_U64(test, over.person, 0);
}

static void expect_raise_words(ctest_t *test, uint8_t want_facts, const char *want_words) {
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_buf, &raise_one, &texts_one));
    CHECK_EQ_U64(test, raise_one.facts, want_facts);
    CHECK(test, from_accounts_kit_text_is(texts_one.words, want_words));
}

static void t_used_up_says_when_it_comes_back(ctest_t *test) {
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_USED_UP);
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_buf, &raise_one, &texts_one));
    CHECK_EQ_U64(test, raise_one.kind, NOTICE_KIND_LIMIT_USED_UP);
    CHECK_EQ_U64(test, raise_one.until_s, FROM_ACCOUNTS_KIT_TIME);
    CHECK_EQ_U64(test, raise_one.facts, 0);
    CHECK_EQ_U64(test, raise_one.choices, 0);
    CHECK_EQ_U64(test, raise_one.proposal, 0);
    CHECK_EQ_U64(test, raise_one.can_undo, 0);
    CHECK_EQ_U64(test, raise_one.opens, NOTICE_KINDS_OPEN_ACCOUNT);
    CHECK_EQ_U64(test, raise_one.opens_number, FROM_ACCOUNTS_KIT_ACCOUNT);
    CHECK(test, from_accounts_kit_text_is(texts_one.title, "Account 2"));
    CHECK(test, from_accounts_kit_text_is(texts_one.words,
                 "Account 2 is used up (week). Group 1. Comes back at the end time shown. "
                 "Closed only when the account answers again. 4 pieces of work wait."));
}

static void t_an_unknown_time_is_said_to_be_unknown(ctest_t *test) {
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_USED_UP);
    fact_one.until_known = false;
    fact_one.until_s = 0;
    fact_one.holds_up_known = false;
    fact_one.holds_up = 0;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_buf, &raise_one, &texts_one));
    CHECK_EQ_U64(test, raise_one.until_s, 0);
    CHECK_EQ_U64(test, raise_one.holds_up, 0);
    CHECK_EQ_U64(test, raise_one.facts, NOTICE_FACT_UNTIL_NOT_KNOWN | NOTICE_FACT_HOLDS_UP_NOT_KNOWN);
    CHECK(test, from_accounts_kit_text_is(texts_one.words,
                 "Account 2 is used up (week). Group 1. When it comes back is not known. "
                 "Closed only when the account answers again. How many pieces of work wait is not known."));
}

static void check_words_around_the_return(ctest_t *test) {
    static const char passed_words[] = "Account 2 is used up (week). Group 1. The end time shown has passed. "
                                       "Closed only when the account answers again. 4 pieces of work wait.";
    static const char ahead_words[] = "Account 2 is used up (week). Group 1. Comes back at the end time shown. "
                                      "Closed only when the account answers again. 4 pieces of work wait.";
    fact_one.now_s = FROM_ACCOUNTS_KIT_LATER;
    expect_raise_words(test, 0, passed_words);
    fact_one.now_s = FROM_ACCOUNTS_KIT_TIME;
    expect_raise_words(test, 0, passed_words);
    fact_one.now_s = FROM_ACCOUNTS_KIT_TIME - 1;
    expect_raise_words(test, 0, ahead_words);
}

static void t_the_time_passed_but_the_account_is_still_empty(ctest_t *test) {
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_BACK);
    fact_one.until_known = true;
    fact_one.until_s = FROM_ACCOUNTS_KIT_TIME;
    fact_one.now_s = FROM_ACCOUNTS_KIT_LATER;
    fact_one.account_answered = false;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_STILL_WAITING);
    CHECK_EQ_I64(test, out_buf.event, FROM_ACCOUNTS_EVENT_NONE);
    CHECK_EQ_U64(test, out_buf.bytes_len, 0);

    fact_one.state = FROM_ACCOUNTS_USED_UP;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_buf, &raise_one, &texts_one));
    expect_stays_at(test, &raise_one, FROM_ACCOUNTS_KIT_LATER);
    CHECK_EQ_U64(test, raise_one.until_s, FROM_ACCOUNTS_KIT_TIME);
    check_words_around_the_return(test);

    fact_one.state = FROM_ACCOUNTS_BACK;
    fact_one.account_answered = true;
    expect_over_kind(test, NOTICE_KIND_LIMIT_USED_UP, FROM_ACCOUNTS_WINDOW_WEEK, 1);
}

static void check_pace_pair(ctest_t *test, const uint8_t expected[NOTICE_SUBJECT_BYTES]) {
    CHECK(test, memcmp(raise_one.subject, expected, NOTICE_SUBJECT_BYTES) == 0);
    CHECK(test, memcmp(raise_one.subject, raise_two.subject, NOTICE_SUBJECT_BYTES) == 0);
    CHECK_EQ_U64(test, raise_one.kind, NOTICE_KIND_LIMIT_USED_TOO_FAST);
    CHECK_EQ_U64(test, raise_one.proposal, 1);
    CHECK_EQ_U64(test, raise_one.can_undo, 1);
    CHECK(test, from_accounts_kit_text_is(texts_one.choices[0], "slow down"));
    CHECK(test, from_accounts_kit_text_is(texts_one.choices[1], "let it run"));
    CHECK_EQ_U64(test, raise_two.kind, NOTICE_KIND_LIMIT_USED_TOO_SLOWLY);
    CHECK_EQ_U64(test, raise_two.proposal, 0);
    CHECK(test, from_accounts_kit_text_is(texts_two.choices[0], "give work"));
    CHECK(test, from_accounts_kit_text_is(texts_two.choices[1], "leave it"));
    expect_stays_at(test, &raise_two, FROM_ACCOUNTS_KIT_TIME);
}

static void check_pace_unknown_and_close(ctest_t *test) {
    fact_one.until_known = false;
    fact_one.until_s = 0;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_buf, &raise_one, &texts_one));
    CHECK_EQ_U64(test, raise_one.proposal, 0);
    CHECK_EQ_U64(test, raise_one.facts, NOTICE_FACT_UNTIL_NOT_KNOWN);

    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_PACE_OK);
    fact_one.over_kind = NOTICE_KIND_LIMIT_USED_TOO_FAST;
    expect_over_kind(test, NOTICE_KIND_LIMIT_USED_TOO_FAST, FROM_ACCOUNTS_WINDOW_NONE, 1);
    fact_one.over_kind = NOTICE_KIND_LIMIT_USED_TOO_SLOWLY;
    expect_over_kind(test, NOTICE_KIND_LIMIT_USED_TOO_SLOWLY, FROM_ACCOUNTS_WINDOW_NONE, 1);
}

static void t_fast_then_slow_is_one_entry(ctest_t *test) {
    uint8_t expected_subject[NOTICE_SUBJECT_BYTES];
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_TOO_FAST);
    fact_two = from_accounts_kit_fact(FROM_ACCOUNTS_TOO_SLOWLY);
    fact_one.window = FROM_ACCOUNTS_WINDOW_WEEK;
    fact_two.window = FROM_ACCOUNTS_WINDOW_FIVE_HOURS;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_buf, &raise_one, &texts_one));
    CHECK_EQ_I64(test, from_accounts_make(&fact_two, &out_two), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_two, &raise_two, &texts_two));
    from_accounts_subject(FROM_ACCOUNTS_KIT_ACCOUNT, FROM_ACCOUNTS_WINDOW_NONE, 1, expected_subject);
    check_pace_pair(test, expected_subject);
    check_pace_unknown_and_close(test);
}

static void check_owner_for_state(ctest_t *test, from_accounts_state state, uint16_t want_kind) {
    fact_one = from_accounts_kit_fact(state);
    if (state == FROM_ACCOUNTS_EMPTY_EARLY) {
        fact_one.empty = (emptyrule_answer){
            .verdict = EMPTYRULE_WILL_BE_EMPTY,
            .fits_ppm = 400000,
            .needed_ppm = 600000,
            .reset = {true, (int64_t)FROM_ACCOUNTS_KIT_TIME * 1000},
        };
    }
    if (state == FROM_ACCOUNTS_RESET_UNUSED) fact_one.now_s = FROM_ACCOUNTS_KIT_TIME - 3600;
    if (state == FROM_ACCOUNTS_MONEY_LIMIT) {
        fact_one.until_known = false;
        fact_one.until_s = 0;
    }
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_buf, &raise_one, &texts_one));
    CHECK_EQ_U64(test, raise_one.kind, want_kind);
    CHECK_EQ_U64(test, raise_one.person, FROM_ACCOUNTS_KIT_OWNER);
    fact_one.owner = 0;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_NO_OWNER);
    CHECK_EQ_I64(test, out_buf.event, FROM_ACCOUNTS_EVENT_NONE);
}

static void t_only_the_owner_of_the_account_hears_it(ctest_t *test) {
    check_owner_for_state(test, FROM_ACCOUNTS_TOO_FAST, NOTICE_KIND_LIMIT_USED_TOO_FAST);
    check_owner_for_state(test, FROM_ACCOUNTS_TOO_SLOWLY, NOTICE_KIND_LIMIT_USED_TOO_SLOWLY);
    check_owner_for_state(test, FROM_ACCOUNTS_USED_UP, NOTICE_KIND_LIMIT_USED_UP);
    check_owner_for_state(test, FROM_ACCOUNTS_EMPTY_EARLY, NOTICE_KIND_LIMIT_EMPTY_EARLY);
    check_owner_for_state(test, FROM_ACCOUNTS_RESET_UNUSED, NOTICE_KIND_RESET_UNUSED);
    check_owner_for_state(test, FROM_ACCOUNTS_MONEY_LIMIT, NOTICE_KIND_MONEY_LIMIT_REACHED);
}

static void check_empty_overflow(ctest_t *test) {
    fact_one.empty.verdict = EMPTYRULE_WILL_BE_EMPTY;
    fact_one.empty.guessed = 0;
    fact_one.empty.needed_ppm = UINT64_MAX;
    fact_one.empty.reset = (emptyrule_time){false, 0};
    expect_raise_words(test, NOTICE_FACT_UNTIL_NOT_KNOWN,
                       "Account 2 will be empty before the work is done (week). Group 1. "
                       "Fits 300000 ppm; needed sum overflows. Reset time is not known. 4 pieces of work wait.");
}

static void check_empty_ignores_fact_time(ctest_t *test) {
    fact_one.empty = (emptyrule_answer){.verdict = EMPTYRULE_MAY_BE_EMPTY, .fits_ppm = 300000,
                                        .needed_ppm = 700000, .reset = {true, (int64_t)FROM_ACCOUNTS_KIT_TIME * 1000}};
    fact_one.until_known = true;
    fact_one.until_s = 0;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_buf, &raise_one, &texts_one));
    CHECK_EQ_U64(test, raise_one.until_s, FROM_ACCOUNTS_KIT_TIME);
    fact_one.until_known = false;
    fact_one.until_s = FROM_ACCOUNTS_KIT_TIME;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_buf, &raise_one, &texts_one));
    CHECK_EQ_U64(test, raise_one.until_s, FROM_ACCOUNTS_KIT_TIME);
}

static void t_empty_early_reports_fit_and_overflow(ctest_t *test) {
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_EMPTY_EARLY);
    fact_one.empty = (emptyrule_answer){.verdict = EMPTYRULE_CANNOT_TELL};
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_CANNOT_TELL);
    fact_one.empty = (emptyrule_answer){.verdict = EMPTYRULE_ENOUGH};
    expect_over_kind(test, NOTICE_KIND_LIMIT_EMPTY_EARLY, FROM_ACCOUNTS_WINDOW_WEEK, 1);
    fact_one.empty = (emptyrule_answer){.verdict = EMPTYRULE_MAY_BE_EMPTY, .guessed = 2,
                                        .fits_ppm = 300000, .needed_ppm = 700000, .reset = {true, (int64_t)FROM_ACCOUNTS_KIT_TIME * 1000}};
    expect_raise_words(test, 0,
                       "Account 2 may be empty before the work is done (week). Group 1. "
                       "Fits 300000 of 700000 ppm. 2 pieces guessed. Reset is at the end time shown. 4 pieces of work wait.");
    CHECK_EQ_U64(test, raise_one.until_s, FROM_ACCOUNTS_KIT_TIME);
    check_empty_overflow(test);
    check_empty_ignores_fact_time(test);
}

static void t_reset_unused_checks_forty_eight_hours(ctest_t *test) {
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_RESET_UNUSED);
    fact_one.now_s = FROM_ACCOUNTS_KIT_TIME - FROM_ACCOUNTS_RESET_WARN_S - 1u;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_TOO_EARLY);

    fact_one.now_s = FROM_ACCOUNTS_KIT_TIME - FROM_ACCOUNTS_RESET_WARN_S;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_buf, &raise_one, &texts_one));
    CHECK_EQ_U64(test, raise_one.kind, NOTICE_KIND_RESET_UNUSED);
    CHECK_EQ_U64(test, raise_one.can_undo, 0);
    CHECK_EQ_U64(test, raise_one.proposal, 0);
    CHECK(test, from_accounts_kit_text_is(texts_one.choices[0], "use it"));
    CHECK(test, from_accounts_kit_text_is(texts_one.choices[1], "let it end"));
    expect_stays_at(test, &raise_one, FROM_ACCOUNTS_KIT_TIME);
    fact_one.now_s = FROM_ACCOUNTS_KIT_TIME;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_ALREADY_ENDED);
    fact_one.state = FROM_ACCOUNTS_RESET_GONE;
    expect_over_kind(test, NOTICE_KIND_RESET_UNUSED, FROM_ACCOUNTS_WINDOW_WEEK, 1);
}

static void check_money_without_group(ctest_t *test) {
    fact_one.group = 0;
    fact_one.holds_up = 1;
    expect_raise_words(test, 0, "Money limit of account 2 is reached. Spending stays stopped. 1 piece of work waits.");
    fact_one.state = FROM_ACCOUNTS_MONEY_OPEN;
    expect_over_kind(test, NOTICE_KIND_MONEY_LIMIT_REACHED, FROM_ACCOUNTS_WINDOW_NONE, 0);
}

static void t_money_limit_has_no_end(ctest_t *test) {
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_MONEY_LIMIT);
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_TIME);

    fact_one.until_known = false;
    fact_one.until_s = FROM_ACCOUNTS_KIT_TIME;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_TIME);

    fact_one.until_s = 0;
    fact_one.group = 3;
    uint8_t expected_subject[NOTICE_SUBJECT_BYTES];
    from_accounts_subject(FROM_ACCOUNTS_KIT_ACCOUNT, FROM_ACCOUNTS_WINDOW_NONE, 3, expected_subject);
    expect_raise_words(test, 0, "Money limit 3 of account 2 is reached. Spending stays stopped. 4 pieces of work wait.");
    CHECK(test, memcmp(raise_one.subject, expected_subject, NOTICE_SUBJECT_BYTES) == 0);
    CHECK_EQ_U64(test, raise_one.kind, NOTICE_KIND_MONEY_LIMIT_REACHED);
    CHECK_EQ_U64(test, raise_one.until_s, 0);
    CHECK_EQ_U64(test, raise_one.can_undo, 0);
    CHECK_EQ_U64(test, raise_one.proposal, 0);
    CHECK(test, from_accounts_kit_text_is(texts_one.choices[0], "new limit"));
    CHECK(test, from_accounts_kit_text_is(texts_one.choices[1], "stop"));
    check_money_without_group(test);
}

static void t_pace_refuses_non_longest_window(ctest_t *test) {
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_TOO_FAST);
    fact_one.is_longest_window = false;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_NOT_LONGEST_WINDOW);
    fact_one.state = FROM_ACCOUNTS_TOO_SLOWLY;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_NOT_LONGEST_WINDOW);
    fact_one.state = FROM_ACCOUNTS_PACE_OK;
    fact_one.over_kind = NOTICE_KIND_LIMIT_USED_TOO_FAST;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_NOT_LONGEST_WINDOW);
}

static void check_bad_source_and_time(ctest_t *test) {
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_USED_UP);
    fact_one.source = 0;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_SOURCE);
    fact_one.source = (uint64_t)INT64_MAX + 1u;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_SOURCE);
    fact_one.source = FROM_ACCOUNTS_KIT_SOURCE;
    fact_one.source_system = 0;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_SOURCE);
    fact_one.source_system = NOTICE_SYSTEM_MOST + 1u;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_SOURCE);
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_USED_UP);
    fact_one.until_s = 0;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_TIME);
    fact_one.until_known = false;
    fact_one.until_s = FROM_ACCOUNTS_KIT_TIME;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_TIME);
}

static void t_invalid_inputs_are_refused(ctest_t *test) {
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_USED_UP);
    CHECK_EQ_I64(test, from_accounts_make(NULL, &out_buf), FROM_ACCOUNTS_BAD_ARG);
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, NULL), FROM_ACCOUNTS_BAD_ARG);
    fact_one.account = 0;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_NO_ACCOUNT);
    check_bad_source_and_time(test);
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_PACE_OK);
    fact_one.over_kind = NOTICE_KIND_LIMIT_USED_UP;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_KIND);
    fact_one = from_accounts_kit_fact((from_accounts_state)99);
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_STATE);
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_EMPTY_EARLY);
    fact_one.empty.verdict = (emptyrule_verdict)99;
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_STATE);
    fact_one.empty.verdict = EMPTYRULE_MAY_BE_EMPTY;
    fact_one.empty.reset = (emptyrule_time){true, 999};
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_TIME);
    fact_one.empty.reset = (emptyrule_time){true, (int64_t)UINT32_MAX * 1000};
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_OK);
    CHECK(test, from_accounts_kit_read_raise(&out_buf, &raise_one, &texts_one));
    CHECK_EQ_U64(test, raise_one.until_s, UINT32_MAX);
    fact_one.empty.reset = (emptyrule_time){true, (int64_t)UINT32_MAX * 1000 + 1};
    CHECK_EQ_I64(test, from_accounts_make(&fact_one, &out_buf), FROM_ACCOUNTS_BAD_TIME);
}

static void t_unknown_pace_and_reset_words_stay_unknown(ctest_t *test) {
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_TOO_FAST);
    fact_one.forecast_known = false;
    fact_one.goal_known = false;
    fact_one.until_known = false;
    fact_one.until_s = 0;
    fact_one.holds_up_known = false;
    expect_raise_words(test, NOTICE_FACT_UNTIL_NOT_KNOWN | NOTICE_FACT_HOLDS_UP_NOT_KNOWN,
                       "Account 2 is used too fast. Group 1. Forecast at reset is not known. Goal is not known. "
                       "Wait end is not known; no proposal runs. How many pieces of work wait is not known.");
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_TOO_SLOWLY);
    fact_one.until_known = false;
    fact_one.until_s = 0;
    expect_raise_words(test, NOTICE_FACT_UNTIL_NOT_KNOWN,
                       "Account 2 is used too slowly. Group 1. Forecast at reset: 1200 per mille. Goal: 900 per mille. "
                       "Wait end is not known. 4 pieces of work wait.");
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_RESET_UNUSED);
    fact_one.until_known = false;
    fact_one.until_s = 0;
    expect_raise_words(test, NOTICE_FACT_UNTIL_NOT_KNOWN,
                       "Granted reset of account 2 ends unused (week). Group 1. When it ends is not known. 4 pieces of work wait.");
}

static void t_window_group_and_zero_holds_wording(ctest_t *test) {
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_USED_UP);
    fact_one.window = FROM_ACCOUNTS_WINDOW_FIVE_HOURS;
    fact_one.group = 0;
    fact_one.holds_up = 0;
    expect_raise_words(test, 0,
                       "Account 2 is used up (five hours). Comes back at the end time shown. "
                       "Closed only when the account answers again. No work waits.");
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_EMPTY_EARLY);
    fact_one.group = 0;
    fact_one.empty = (emptyrule_answer){.verdict = EMPTYRULE_MAY_BE_EMPTY, .fits_ppm = 300000,
                                        .needed_ppm = 700000, .reset = {true, (int64_t)FROM_ACCOUNTS_KIT_TIME * 1000}};
    expect_raise_words(test, 0,
                       "Account 2 may be empty before the work is done (week). Fits 300000 of 700000 ppm. "
                       "Reset is at the end time shown. 4 pieces of work wait.");
    fact_one = from_accounts_kit_fact(FROM_ACCOUNTS_RESET_UNUSED);
    fact_one.group = 0;
    fact_one.now_s = 0;
    expect_raise_words(test, 0,
                       "Granted reset of account 2 ends unused (week). Ends at the end time shown. 4 pieces of work wait.");
}

CTEST_SUITE("from_accounts",
            {"used_up_says_when_it_comes_back", t_used_up_says_when_it_comes_back},
            {"an_unknown_time_is_said_to_be_unknown", t_an_unknown_time_is_said_to_be_unknown},
            {"the_time_passed_but_the_account_is_still_empty", t_the_time_passed_but_the_account_is_still_empty},
            {"fast_then_slow_is_one_entry", t_fast_then_slow_is_one_entry},
            {"only_the_owner_of_the_account_hears_it", t_only_the_owner_of_the_account_hears_it},
            {"empty_early_reports_fit_and_overflow", t_empty_early_reports_fit_and_overflow},
            {"reset_unused_checks_forty_eight_hours", t_reset_unused_checks_forty_eight_hours},
            {"money_limit_has_no_end", t_money_limit_has_no_end},
            {"pace_refuses_non_longest_window", t_pace_refuses_non_longest_window},
            {"invalid_inputs_are_refused", t_invalid_inputs_are_refused},
            {"unknown_pace_and_reset_words_stay_unknown", t_unknown_pace_and_reset_words_stay_unknown},
            {"window_group_and_zero_holds_wording", t_window_group_and_zero_holds_wording})
