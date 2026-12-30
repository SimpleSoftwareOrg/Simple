#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/fillrule/fillrule.h"
#include "lib/ds/fillrule/tests/fillrule_kit.h"

static fillrule g_disk;

static fillrule *new_disk(void) {
    memset(&g_disk, 0, sizeof g_disk);
    return &g_disk;
}

static void check_line(ctest_t *test, const fillrule_kit_line *line, fillrule_verdict verdict, uint64_t full_after_s) {
    fillrule_kit_misses misses = fillrule_kit_follow(&g_disk, line, verdict, full_after_s);
    CHECK_EQ_U64(test, misses.verdicts, 0);
    CHECK_EQ_U64(test, misses.times, 0);
}

static void check_steps(ctest_t *test, const fillrule_kit_step *steps, uint32_t count) {
    CHECK_EQ_U64(test, fillrule_kit_walk(new_disk(), steps, count), count);
}

static void t_a_steady_loss_warns_about_twelve_hours_before(ctest_t *test) {
    static const fillrule_kit_line unknown = {0, 1620, 180, 96800, 1};
    static const fillrule_kit_line fine = {1800, 4140, 180, 95000, 1};
    static const fillrule_kit_line fills = {4320, 46800, 180, 92480, 1};
    static const fillrule_kit_line low = {46980, 46980, 180, 49820, 1};
    new_disk();
    check_line(test, &unknown, FILLRULE_FINE, 0);
    check_line(test, &fine, FILLRULE_FINE, 96800);
    check_line(test, &fills, FILLRULE_FILLS, 96800);
    check_line(test, &low, FILLRULE_LOW, 96800);
}

static void t_a_look_each_minute_warns_after_ten_minutes(ctest_t *test) {
    static const fillrule_kit_line unknown = {0, 1740, 60, 96800, 1};
    static const fillrule_kit_line fine = {1800, 4140, 60, 95000, 1};
    static const fillrule_kit_line fills = {4200, 7200, 60, 92600, 1};
    new_disk();
    check_line(test, &unknown, FILLRULE_FINE, 0);
    check_line(test, &fine, FILLRULE_FINE, 96800);
    check_line(test, &fills, FILLRULE_FILLS, 96800);
}

static void t_one_big_file_is_no_warning(ctest_t *test) {
    static const fillrule_kit_line before = {0, 10620, 180, 96800, 0};
    static const fillrule_kit_line after = {10800, 28800, 180, 56800, 0};
    new_disk();
    check_line(test, &before, FILLRULE_FINE, 0);
    check_line(test, &after, FILLRULE_FINE, 0);
}

static void t_a_sudden_loss_warns_at_the_sixth_look(ctest_t *test) {
    static const fillrule_kit_line calm = {0, 7200, 180, 90000, 0};
    static const fillrule_kit_line fine = {7380, 8100, 180, 89100, 5};
    static const fillrule_kit_line fills = {8280, 9900, 180, 84600, 5};
    new_disk();
    check_line(test, &calm, FILLRULE_FINE, 0);
    check_line(test, &fine, FILLRULE_FINE, 0);
    check_line(test, &fills, FILLRULE_FILLS, 25200);
}

static void t_the_short_look_needs_three_changes(ctest_t *test) {
    static const fillrule_kit_step quarters[] = {
        {0, 200000, 0, 0, FILLRULE_FINE},        {900, 191000, 0, 0, FILLRULE_FINE},
        {1800, 182000, 0, 0, FILLRULE_FINE},     {2700, 173000, 0, 20000, FILLRULE_FINE},
        {3600, 164000, 0, 20000, FILLRULE_FILLS},
    };
    static const fillrule_kit_step thirds[] = {
        {0, 200000, 0, 0, FILLRULE_FINE},
        {600, 194000, 0, 0, FILLRULE_FINE},
        {1200, 188000, 0, 0, FILLRULE_FINE},
        {1800, 182000, 0, 20000, FILLRULE_FILLS},
    };
    check_steps(test, quarters, sizeof quarters / sizeof quarters[0]);
    check_steps(test, thirds, sizeof thirds / sizeof thirds[0]);
}

static void t_half_an_hour_is_needed_for_a_forecast(ctest_t *test) {
    static const fillrule_kit_line unknown = {0, 1620, 180, 60000, 1};
    static const fillrule_kit_line still = {1799, 1799, 180, 58201, 1};
    static const fillrule_kit_line known = {1800, 2399, 599, 58200, 1};
    static const fillrule_kit_line fills = {2400, 2400, 180, 57600, 1};
    new_disk();
    check_line(test, &unknown, FILLRULE_FINE, 0);
    check_line(test, &still, FILLRULE_FINE, 0);
    check_line(test, &known, FILLRULE_FINE, 60000);
    check_line(test, &fills, FILLRULE_FILLS, 60000);
}

static void t_three_changes_are_needed(ctest_t *test) {
    static const fillrule_kit_step once[] = {
        {0, 90000, 0, 0, FILLRULE_FINE},
        {3600, 90000, 0, 0, FILLRULE_FINE},
        {7200, 90000, 0, 0, FILLRULE_FINE},
        {10800, 70000, 0, 0, FILLRULE_FINE},
    };
    static const fillrule_kit_step always[] = {
        {0, 200000, 0, 0, FILLRULE_FINE},          {3600, 190000, 0, 0, FILLRULE_FINE},
        {7200, 180000, 0, 0, FILLRULE_FINE},       {10800, 170000, 0, 72000, FILLRULE_FINE},
        {14400, 160000, 0, 72000, FILLRULE_FILLS},
    };
    check_steps(test, once, sizeof once / sizeof once[0]);
    check_steps(test, always, sizeof always / sizeof always[0]);
}

static void t_of_two_middle_changes_it_is_the_lower(ctest_t *test) {
    static const fillrule_kit_step steps[] = {
        {0, 900000, 0, 0, FILLRULE_FINE},
        {1000, 899000, 0, 0, FILLRULE_FINE},
        {2000, 895000, 0, 0, FILLRULE_FINE},
        {3000, 893000, 0, 449500, FILLRULE_FINE},
        {4000, 890000, 0, 449000, FILLRULE_FINE},
    };
    check_steps(test, steps, sizeof steps / sizeof steps[0]);
}

static void t_only_the_last_six_hours_count(ctest_t *test) {
    static const fillrule_kit_line calm = {0, 28800, 180, 90000, 0};
    static const fillrule_kit_line before = {28980, 39600, 180, 89820, 1};
    static const fillrule_kit_line fine = {39780, 40320, 180, 79020, 1};
    static const fillrule_kit_line fills = {40500, 40500, 180, 78300, 1};
    new_disk();
    check_line(test, &calm, FILLRULE_FINE, 0);
    check_line(test, &before, FILLRULE_FINE, 0);
    check_line(test, &fine, FILLRULE_FINE, 118800);
    check_line(test, &fills, FILLRULE_FILLS, 118800);
}

static void t_a_disk_that_grows_is_fine(ctest_t *test) {
    uint32_t others = 0;
    new_disk();
    for (uint64_t second = 0; second <= 7020; second += 180) {
        fillrule_answer answer = fillrule_kit_look(&g_disk, second, (60000 + second) * FILLRULE_KIT_MB);
        if (answer.verdict != FILLRULE_FINE || answer.full_s != 0) others++;
    }
    CHECK_EQ_U64(test, others, 0);
}

static void t_a_calm_disk_becomes_fine_again(ctest_t *test) {
    static const fillrule_kit_line calm = {4500, 8460, 180, 92480, 0};
    static const fillrule_kit_line fine = {8640, 8640, 180, 92480, 0};
    CHECK(test, fillrule_kit_warned(&g_disk));
    CHECK_EQ_U64(test, fillrule_kit_follow(&g_disk, &calm, FILLRULE_FILLS, 0).verdicts, 0);
    check_line(test, &fine, FILLRULE_FINE, 0);
}

CTEST_SUITE("fillrule_pace", {"a_steady_loss_warns_about_twelve_hours_before", t_a_steady_loss_warns_about_twelve_hours_before},
            {"a_look_each_minute_warns_after_ten_minutes", t_a_look_each_minute_warns_after_ten_minutes},
            {"one_big_file_is_no_warning", t_one_big_file_is_no_warning},
            {"a_sudden_loss_warns_at_the_sixth_look", t_a_sudden_loss_warns_at_the_sixth_look},
            {"the_short_look_needs_three_changes", t_the_short_look_needs_three_changes},
            {"half_an_hour_is_needed_for_a_forecast", t_half_an_hour_is_needed_for_a_forecast},
            {"three_changes_are_needed", t_three_changes_are_needed},
            {"of_two_middle_changes_it_is_the_lower", t_of_two_middle_changes_it_is_the_lower},
            {"only_the_last_six_hours_count", t_only_the_last_six_hours_count},
            {"a_disk_that_grows_is_fine", t_a_disk_that_grows_is_fine},
            {"a_calm_disk_becomes_fine_again", t_a_calm_disk_becomes_fine_again})
