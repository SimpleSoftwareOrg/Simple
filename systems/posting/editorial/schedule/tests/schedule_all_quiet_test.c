#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/schedule/schedule_choice.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    ALL_QUIET_CHANNEL = 3,
    ALL_QUIET_DAY_S = 86400,
    ALL_QUIET_FIRST_DAY = 20000,
    ALL_QUIET_NOW_UTC = ALL_QUIET_FIRST_DAY * ALL_QUIET_DAY_S,
    ALL_QUIET_EVERY_WEEKDAY = 0x7F,
    ALL_QUIET_LONG_DAYS = RULES_QUIET_DATES_MAX + 20
};

static rules_state all_quiet_rules;
static posting_content_state all_quiet_content;

static posts_entry all_quiet_entry(int32_t days) {
    memset(&all_quiet_rules, 0, sizeof all_quiet_rules);
    all_quiet_rules.zone_set = 1u;
    all_quiet_rules.channels[ALL_QUIET_CHANNEL - 1].channel = ALL_QUIET_CHANNEL;
    return (posts_entry){.event_id = {0x12, 4}, .channel = ALL_QUIET_CHANNEL,
                         .event_start_utc = ALL_QUIET_NOW_UTC + (int64_t)days * ALL_QUIET_DAY_S};
}

static void all_quiet_weekdays(void) {
    all_quiet_rules.channels[ALL_QUIET_CHANNEL - 1].quiet_weekdays = ALL_QUIET_EVERY_WEEKDAY;
}

static bool all_quiet_says(const posts_entry *entry) {
    return schedule_choice_all_days_quiet(&all_quiet_rules, &all_quiet_content, entry, ALL_QUIET_NOW_UTC);
}

static void t_nothing_is_quiet_without_rules_or_zone(ctest_t *test) {
    const posts_entry entry = all_quiet_entry(2);
    all_quiet_weekdays();
    CHECK(test, all_quiet_says(&entry));
    CHECK(test, !schedule_choice_all_days_quiet(NULL, &all_quiet_content, &entry, ALL_QUIET_NOW_UTC));
    all_quiet_rules.zone_set = 0u;
    CHECK(test, !all_quiet_says(&entry));
}

static void t_an_event_that_never_starts_asks_the_weekdays(ctest_t *test) {
    posts_entry entry = all_quiet_entry(0);
    posting_approval_mark_no_event(entry.event_id);
    CHECK(test, !all_quiet_says(&entry));
    all_quiet_weekdays();
    CHECK(test, all_quiet_says(&entry));
}

static void t_one_open_day_in_the_span_is_enough(ctest_t *test) {
    const posts_entry entry = all_quiet_entry(2);
    all_quiet_rules.quiet_dates[0] = ALL_QUIET_FIRST_DAY;
    all_quiet_rules.quiet_dates[1] = ALL_QUIET_FIRST_DAY + 2;
    all_quiet_rules.quiet_count = 2u;
    CHECK(test, !all_quiet_says(&entry));
    all_quiet_rules.quiet_dates[1] = ALL_QUIET_FIRST_DAY + 1;
    all_quiet_rules.quiet_dates[2] = ALL_QUIET_FIRST_DAY + 2;
    all_quiet_rules.quiet_count = 3u;
    CHECK(test, all_quiet_says(&entry));
}

static void t_a_span_longer_than_the_quiet_dates_asks_the_weekdays(ctest_t *test) {
    const posts_entry entry = all_quiet_entry(ALL_QUIET_LONG_DAYS);
    for (uint32_t index = 0u; index < RULES_QUIET_DATES_MAX; index++) {
        all_quiet_rules.quiet_dates[index] = ALL_QUIET_FIRST_DAY + (int32_t)index;
    }
    all_quiet_rules.quiet_count = RULES_QUIET_DATES_MAX;
    CHECK(test, !all_quiet_says(&entry));
    all_quiet_weekdays();
    CHECK(test, all_quiet_says(&entry));
}

CTEST_SUITE("schedule_all_quiet",
            {"nothing_is_quiet_without_rules_or_zone", t_nothing_is_quiet_without_rules_or_zone},
            {"an_event_that_never_starts_asks_the_weekdays", t_an_event_that_never_starts_asks_the_weekdays},
            {"one_open_day_in_the_span_is_enough", t_one_open_day_in_the_span_is_enough},
            {"a_span_longer_than_the_quiet_dates_asks_the_weekdays", t_a_span_longer_than_the_quiet_dates_asks_the_weekdays})
