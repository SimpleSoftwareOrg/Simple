#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/editorial_rules/rules.h"

enum { QUIET_CHANNEL = 3, QUIET_OTHER = 4, QUIET_MONDAY = 20003, QUIET_TUESDAY = 20004, QUIET_ON_MONDAY = 1, QUIET_ON_TUESDAY = 2 };

static rules_state quiet_state;

static void quiet_days(ctest_t *test, uint8_t days, uint64_t seq) {
    const editorial_rule_cadence_set rhythm = {.max_per_day = 1, .channel = QUIET_CHANNEL, .quiet_weekdays = days};
    const ev_head head = {.len = sizeof rhythm, .kind = EDITORIAL_RULE_CADENCE_SET, .seq = seq};
    CHECK(test, rules_fold(&quiet_state, &head, &rhythm));
}

static void quiet_date(ctest_t *test, bool is_on, int32_t day, uint64_t seq) {
    const editorial_rule_quiet_date date = {.local_day = day};
    const uint16_t kind = is_on ? EDITORIAL_RULE_QUIET_DATE_SET : EDITORIAL_RULE_QUIET_DATE_REMOVED;
    const ev_head head = {.len = sizeof date, .kind = kind, .seq = seq};
    CHECK(test, rules_fold(&quiet_state, &head, &date));
}

static uint64_t quiet_at(int32_t day) {
    return rules_quiet_at(&quiet_state, QUIET_CHANNEL, day);
}

static void t_a_weekday_keeps_when_it_became_quiet(ctest_t *test) {
    rules_state_init(&quiet_state);
    CHECK_EQ_U64(test, rules_weekday(QUIET_MONDAY), 0);
    quiet_days(test, QUIET_ON_MONDAY, 5);
    quiet_days(test, QUIET_ON_MONDAY | QUIET_ON_TUESDAY, 9);
    CHECK_EQ_U64(test, quiet_at(QUIET_MONDAY), 5);
    CHECK_EQ_U64(test, quiet_at(QUIET_TUESDAY), 9);
    CHECK_EQ_U64(test, quiet_at(QUIET_TUESDAY + 1), 0);
    CHECK_EQ_U64(test, rules_quiet_at(&quiet_state, QUIET_OTHER, QUIET_MONDAY), 0);
    quiet_days(test, QUIET_ON_TUESDAY, 11);
    CHECK_EQ_U64(test, quiet_at(QUIET_MONDAY), 0);
    quiet_days(test, QUIET_ON_MONDAY | QUIET_ON_TUESDAY, 13);
    CHECK_EQ_U64(test, quiet_at(QUIET_MONDAY), 13);
    CHECK_EQ_U64(test, quiet_at(QUIET_TUESDAY), 9);
}

static void t_a_date_keeps_its_own_when_another_goes(ctest_t *test) {
    rules_state_init(&quiet_state);
    quiet_date(test, true, QUIET_MONDAY, 5);
    quiet_date(test, true, QUIET_TUESDAY, 7);
    quiet_date(test, true, QUIET_MONDAY, 8);
    CHECK_EQ_U64(test, quiet_at(QUIET_MONDAY), 5);
    CHECK_EQ_U64(test, rules_quiet_at(&quiet_state, QUIET_OTHER, QUIET_MONDAY), 5);
    quiet_date(test, false, QUIET_MONDAY, 9);
    CHECK_EQ_U64(test, quiet_at(QUIET_MONDAY), 0);
    CHECK_EQ_U64(test, quiet_at(QUIET_TUESDAY), 7);
    quiet_date(test, true, QUIET_MONDAY, 10);
    CHECK_EQ_U64(test, quiet_at(QUIET_MONDAY), 10);
    CHECK_EQ_U64(test, quiet_at(QUIET_TUESDAY), 7);
}

static void t_the_later_of_the_two_counts(ctest_t *test) {
    rules_state_init(&quiet_state);
    quiet_days(test, QUIET_ON_MONDAY, 5);
    quiet_date(test, true, QUIET_MONDAY, 7);
    CHECK_EQ_U64(test, quiet_at(QUIET_MONDAY), 7);
    quiet_date(test, false, QUIET_MONDAY, 8);
    CHECK_EQ_U64(test, quiet_at(QUIET_MONDAY), 5);
    quiet_date(test, true, QUIET_TUESDAY, 9);
    quiet_days(test, QUIET_ON_TUESDAY, 11);
    CHECK_EQ_U64(test, quiet_at(QUIET_TUESDAY), 11);
}

static void t_what_cannot_be_is_not_quiet(ctest_t *test) {
    rules_state_init(&quiet_state);
    quiet_date(test, true, RULES_LAST_DAY, 5);
    CHECK_EQ_U64(test, quiet_at(RULES_LAST_DAY), 5);
    CHECK_EQ_U64(test, quiet_at(RULES_LAST_DAY + 1), 0);
    CHECK_EQ_U64(test, quiet_at(-1), 0);
    CHECK_EQ_U64(test, rules_quiet_at(NULL, QUIET_CHANNEL, QUIET_MONDAY), 0);
    CHECK_EQ_U64(test, rules_quiet_at(&quiet_state, 0, QUIET_MONDAY), 0);
}

CTEST_SUITE("rules_quiet",
            {"a_weekday_keeps_when_it_became_quiet", t_a_weekday_keeps_when_it_became_quiet},
            {"a_date_keeps_its_own_when_another_goes", t_a_date_keeps_its_own_when_another_goes},
            {"the_later_of_the_two_counts", t_the_later_of_the_two_counts},
            {"what_cannot_be_is_not_quiet", t_what_cannot_be_is_not_quiet})
