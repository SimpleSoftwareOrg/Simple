#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/growthrule/tests/growthrule_kit.h"

enum { DAY = 24, MOST_DAYS = 15, FILLER = 0xA5 };

static growthrule_table g_table;
static uint32_t g_days[MOST_DAYS];

static void gives(ctest_t *test, const growthrule_hours *hours, growthrule_ahead wanted) {
    growthrule_ahead ahead;
    memset(&g_table, FILLER, sizeof g_table);
    ahead = growthrule_ahead_of(&g_table, hours);
    CHECK_EQ_U64(test, ahead.verdict, wanted.verdict);
    CHECK_EQ_U64(test, ahead.hours_left, wanted.hours_left);
    CHECK_EQ_U64(test, ahead.level_milli, wanted.level_milli);
}

static growthrule_ahead none(void) {
    return (growthrule_ahead){GROWTHRULE_NEVER, 0, GROWTHRULE_NO_STATEMENT};
}

static growthrule_ahead enough(uint64_t hours_left, uint64_t level_milli) {
    return (growthrule_ahead){hours_left, level_milli, GROWTHRULE_ENOUGH};
}

static growthrule_ahead full_soon(uint64_t hours_left, uint64_t level_milli) {
    return (growthrule_ahead){hours_left, level_milli, GROWTHRULE_FULL_SOON};
}

static growthrule_hours *rising(uint32_t first, uint32_t growth) {
    for (uint32_t index = 0; index < GROWTHRULE_DAYS; index++) g_days[index] = first + growth * index;
    return growthrule_kit_days(g_days, GROWTHRULE_DAYS);
}

static growthrule_hours *falling(uint32_t first) {
    for (uint32_t index = 0; index < GROWTHRULE_DAYS; index++) g_days[index] = first - index;
    return growthrule_kit_days(g_days, GROWTHRULE_DAYS);
}

static growthrule_hours *three(uint32_t first, uint32_t second, uint32_t third) {
    uint32_t days[] = {first, second, third};
    return growthrule_kit_days(days, 3);
}

static growthrule_hours *two(uint32_t first, uint32_t second) {
    uint32_t days[] = {first, second};
    return growthrule_kit_days(days, 2);
}

static void forget(uint32_t first, uint32_t count) {
    for (uint32_t index = first; index < first + count; index++) growthrule_kit_figures()[index] = GROWTHRULE_UNKNOWN;
}

static void t_a_steady_growth_gives_the_hours(ctest_t *test) {
    gives(test, rising(500, 10), enough(888, 630));
    gives(test, two(500, 510), enough(1176, 510));
}

static void t_seven_days_are_the_border(ctest_t *test) {
    gives(test, rising(799, 10), enough(170, 929));
    gives(test, rising(800, 10), enough(168, 930));
    gives(test, rising(801, 10), full_soon(165, 931));
}

static void t_without_growth_it_is_never_full(ctest_t *test) {
    gives(test, rising(700, 0), enough(GROWTHRULE_NEVER, 700));
    gives(test, falling(700), enough(GROWTHRULE_NEVER, 687));
}

static void t_what_is_full_has_no_hours_left(ctest_t *test) {
    gives(test, rising(1000, 0), full_soon(0, 1000));
    gives(test, falling(1100), full_soon(0, 1087));
}

static void t_one_wild_day_does_not_make_an_alarm(ctest_t *test) {
    static const uint32_t places[] = {13, 6, 0, 13, 0};
    static const uint32_t figures[] = {990, 990, 990, 1000, 0};
    for (uint32_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        (void)rising(850, 1);
        g_days[places[index]] = figures[index];
        gives(test, growthrule_kit_days(g_days, GROWTHRULE_DAYS), enough(3288, 863));
    }
}

static void t_47_hours_give_no_statement(ctest_t *test) {
    growthrule_hours empty = {.full_milli = 1000};
    growthrule_hours *hours = two(500, 510);
    hours->booked_milli++;
    hours->count--;
    gives(test, hours, none());
    hours = two(500, 510);
    forget(0, 1);
    gives(test, hours, none());
    gives(test, two(500, 510), enough(1176, 510));
    gives(test, &empty, none());
}

static void t_a_day_counts_with_twelve_hours(ctest_t *test) {
    static const uint32_t same[] = {500, 500, 500, 500, 500, 500, 500, 500, 500, 500, 500, 500};
    growthrule_hours *hours = growthrule_kit_days(same, 4);
    for (uint32_t day = 0; day < 4; day++) forget(day * DAY, 12);
    gives(test, hours, enough(GROWTHRULE_NEVER, 500));
    hours = three(0, 510, 520);
    forget(0, 13);
    gives(test, hours, enough(1152, 520));
    hours = three(0, 510, 520);
    forget(0, 12);
    gives(test, hours, full_soon(44, 520));
    hours = growthrule_kit_days(same, 12);
    for (uint32_t day = 0; day < 12; day++) forget(day * DAY, 20);
    gives(test, hours, none());
}

static void t_a_day_without_figures_keeps_its_place(ctest_t *test) {
    growthrule_hours *hours = three(500, 0, 520);
    forget(DAY, DAY);
    gives(test, hours, enough(1152, 520));
}

static void t_only_fourteen_whole_days_are_read(ctest_t *test) {
    growthrule_hours *hours;
    (void)rising(490, 10);
    g_days[0] = 0;
    g_days[14] = 630;
    hours = growthrule_kit_days(g_days, 15);
    gives(test, hours, enough(888, 630));
    hours->booked_milli++;
    hours->count--;
    gives(test, hours, enough(888, 630));
}

static void t_a_day_is_the_mean_of_its_hours(ctest_t *test) {
    growthrule_hours *hours = two(400, 400);
    for (uint32_t index = 0; index < DAY / 2; index++) {
        growthrule_kit_figures()[2 * index] = 600;
        growthrule_kit_figures()[DAY + 2 * index] = 640;
    }
    gives(test, hours, enough(576, 520));
}

static void t_full_is_given_by_the_caller(ctest_t *test) {
    growthrule_hours *hours = three(560, 580, 600);
    hours->full_milli = 700;
    gives(test, hours, full_soon(120, 600));
    hours = two(0, 0);
    hours->full_milli = 0;
    gives(test, hours, full_soon(0, 0));
}

static void t_the_largest_figures_fit(ctest_t *test) {
    growthrule_hours *hours = two(0, UINT32_MAX - 1);
    gives(test, hours, full_soon(0, 1000000));
    hours->full_milli = UINT32_MAX;
    gives(test, hours, enough(103055, 1000000));
    gives(test, two(UINT32_MAX - 1, 0), enough(GROWTHRULE_NEVER, 0));
}

CTEST_SUITE("growthrule_ahead",
            {"a_steady_growth_gives_the_hours", t_a_steady_growth_gives_the_hours},
            {"seven_days_are_the_border", t_seven_days_are_the_border},
            {"without_growth_it_is_never_full", t_without_growth_it_is_never_full},
            {"what_is_full_has_no_hours_left", t_what_is_full_has_no_hours_left},
            {"one_wild_day_does_not_make_an_alarm", t_one_wild_day_does_not_make_an_alarm},
            {"47_hours_give_no_statement", t_47_hours_give_no_statement},
            {"a_day_counts_with_twelve_hours", t_a_day_counts_with_twelve_hours},
            {"a_day_without_figures_keeps_its_place", t_a_day_without_figures_keeps_its_place},
            {"only_fourteen_whole_days_are_read", t_only_fourteen_whole_days_are_read},
            {"a_day_is_the_mean_of_its_hours", t_a_day_is_the_mean_of_its_hours},
            {"full_is_given_by_the_caller", t_full_is_given_by_the_caller},
            {"the_largest_figures_fit", t_the_largest_figures_fit})
