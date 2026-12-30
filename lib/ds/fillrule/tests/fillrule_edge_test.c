#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/fillrule/fillrule.h"
#include "lib/ds/fillrule/tests/fillrule_kit.h"

enum { FLOOR = FILLRULE_KIT_FLOOR_MB };

static fillrule g_disk;
static fillrule g_before;

static fillrule *new_disk(void) {
    memset(&g_disk, 0, sizeof g_disk);
    return &g_disk;
}

static void check_answer(ctest_t *test, fillrule_answer answer, fillrule_verdict verdict, uint64_t full_s) {
    CHECK_EQ_U64(test, answer.verdict, verdict);
    CHECK_EQ_U64(test, answer.full_s, full_s);
}

static void check_steps(ctest_t *test, const fillrule_kit_step *steps, uint32_t count) {
    CHECK_EQ_U64(test, fillrule_kit_walk(&g_disk, steps, count), count);
}

static void check_verdicts(ctest_t *test, const fillrule_kit_line *line, fillrule_verdict verdict) {
    CHECK_EQ_U64(test, fillrule_kit_follow(&g_disk, line, verdict, 0).verdicts, 0);
}

static void t_a_warning_does_not_flicker(ctest_t *test) {
    static const fillrule_kit_step steps[] = {
        {4320, FLOOR + 43201, 0, 97521, FILLRULE_FILLS},
        {4320, FLOOR + 64800, 0, 119120, FILLRULE_FILLS},
        {4320, FLOOR + 64801, 0, 119121, FILLRULE_FINE},
        {4320, FLOOR + 43201, 0, 97521, FILLRULE_FINE},
        {4320, FLOOR + 43200, 0, 97520, FILLRULE_FINE},
        {4919, FLOOR + 43200, 0, 98119, FILLRULE_FINE},
        {4920, FLOOR + 43200, 0, 98120, FILLRULE_FILLS},
    };
    CHECK(test, fillrule_kit_warned(&g_disk));
    check_steps(test, steps, sizeof steps / sizeof steps[0]);
}

static void t_one_good_look_begins_the_ten_minutes_anew(ctest_t *test) {
    static const fillrule_kit_step steps[] = {
        {4320, FLOOR + 64801, 0, 119121, FILLRULE_FINE}, {4320, FLOOR + 43200, 0, 97520, FILLRULE_FINE},
        {4620, FLOOR + 43201, 0, 97821, FILLRULE_FINE},  {4621, FLOOR + 43200, 0, 97821, FILLRULE_FINE},
        {5220, FLOOR + 43200, 0, 98420, FILLRULE_FINE},  {5221, FLOOR + 43200, 0, 98421, FILLRULE_FILLS},
    };
    CHECK(test, fillrule_kit_warned(&g_disk));
    check_steps(test, steps, sizeof steps / sizeof steps[0]);
}

static void t_low_goes_away_ten_percent_above_the_floor(ctest_t *test) {
    static const fillrule_kit_line calm = {0, 1800, 180, 60000, 0};
    static const fillrule_kit_step steps[] = {
        {1800, FLOOR, 0, 0, FILLRULE_FINE},       {1800, FLOOR, 1, 0, FILLRULE_LOW},
        {1800, FLOOR, 0, 0, FILLRULE_LOW},        {1800, FLOOR + 5000, 1, 0, FILLRULE_LOW},
        {1800, FLOOR + 5000, 0, 0, FILLRULE_FINE}, {1800, FLOOR, 0, 0, FILLRULE_FINE},
    };
    new_disk();
    check_verdicts(test, &calm, FILLRULE_FINE);
    check_steps(test, steps, sizeof steps / sizeof steps[0]);
}

static void t_low_turns_into_fills_while_the_disk_still_fills(ctest_t *test) {
    static const fillrule_kit_step steps[] = {
        {4320, FLOOR, 1, 54319, FILLRULE_LOW},
        {4320, FLOOR + 4999, 0, 59319, FILLRULE_LOW},
        {4320, FLOOR + 5000, 0, 59320, FILLRULE_FILLS},
    };
    CHECK(test, fillrule_kit_warned(&g_disk));
    check_steps(test, steps, sizeof steps / sizeof steps[0]);
}

static void t_a_disk_just_above_the_floor_stays_reported(ctest_t *test) {
    static const fillrule_kit_line calm = {4500, 47700, 180, FLOOR + 4999, 0};
    static const fillrule_kit_step steps[] = {
        {47700, FLOOR + 5000, 1, 0, FILLRULE_FILLS},
        {47700, FLOOR + 5000, 0, 0, FILLRULE_FINE},
    };
    CHECK(test, fillrule_kit_warned(&g_disk));
    check_verdicts(test, &calm, FILLRULE_FILLS);
    check_steps(test, steps, sizeof steps / sizeof steps[0]);
}

static void t_the_short_look_ends_at_six_hours(ctest_t *test) {
    static const fillrule_kit_step steps[] = {
        {1800, 108005, 0, 23401, FILLRULE_FINE},
        {1800, 108005, 1, 23400, FILLRULE_FILLS},
        {1800, 391000, 0, 80000, FILLRULE_FILLS},
    };
    CHECK(test, fillrule_kit_fast(&g_disk));
    check_steps(test, steps, sizeof steps / sizeof steps[0]);
}

static void t_thirty_quiet_minutes_end_the_word(ctest_t *test) {
    static const fillrule_kit_step near = {1800, 108000, 0, 23400, FILLRULE_FILLS};
    static const fillrule_kit_line quiet = {1980, 3240, 180, 391000, 0};
    static const fillrule_kit_step steps[] = {
        {3420, 391000, 0, 81620, FILLRULE_FILLS},
        {3599, 391000, 0, 81799, FILLRULE_FILLS},
        {3600, 391000, 0, 0, FILLRULE_FINE},
    };
    CHECK(test, fillrule_kit_fast(&g_disk));
    check_steps(test, &near, 1);
    check_verdicts(test, &quiet, FILLRULE_FILLS);
    check_steps(test, steps, sizeof steps / sizeof steps[0]);
}

static void t_the_last_near_look_counts(ctest_t *test) {
    static const fillrule_kit_step near[] = {
        {1800, 108000, 0, 23400, FILLRULE_FILLS},
        {1860, 108000, 0, 23460, FILLRULE_FILLS},
        {1920, 391000, 0, 80120, FILLRULE_FILLS},
    };
    static const fillrule_kit_line quiet = {1980, 3600, 180, 391000, 0};
    static const fillrule_kit_step steps[] = {
        {3659, 391000, 0, 0, FILLRULE_FILLS},
        {3660, 391000, 0, 0, FILLRULE_FINE},
    };
    CHECK(test, fillrule_kit_fast(&g_disk));
    check_steps(test, near, sizeof near / sizeof near[0]);
    check_verdicts(test, &quiet, FILLRULE_FILLS);
    check_steps(test, steps, sizeof steps / sizeof steps[0]);
}

static void t_low_comes_before_the_short_look(ctest_t *test) {
    static const fillrule_kit_step steps[] = {
        {1800, FLOOR, 1, 11799, FILLRULE_LOW},
        {1800, FLOOR + 4999, 0, 12799, FILLRULE_LOW},
        {1800, FLOOR + 5000, 0, 12800, FILLRULE_FILLS},
    };
    CHECK(test, fillrule_kit_fast(&g_disk));
    check_steps(test, steps, sizeof steps / sizeof steps[0]);
}

static void t_low_warns_without_any_forecast(ctest_t *test) {
    static const fillrule_kit_step low = {0, FLOOR, 1, 0, FILLRULE_LOW};
    static const fillrule_kit_step fine = {0, FLOOR, 0, 0, FILLRULE_FINE};
    static const fillrule_kit_line still_low = {180, 1620, 180, 60000, 0};
    static const fillrule_kit_step known = {1800, 60000, 0, 0, FILLRULE_FINE};
    new_disk();
    check_steps(test, &fine, 1);
    new_disk();
    check_steps(test, &low, 1);
    check_verdicts(test, &still_low, FILLRULE_LOW);
    check_steps(test, &known, 1);
}

static void t_a_full_disk_is_low_at_any_floor(ctest_t *test) {
    fillrule_reading reading = {.at_s = 7, .free = 0, .size = 100, .floor = 0};
    check_answer(test, fillrule_look(new_disk(), &reading), FILLRULE_LOW, 0);
    reading.free = 1;
    check_answer(test, fillrule_look(new_disk(), &reading), FILLRULE_FINE, 0);
}

static void t_a_clock_set_back_begins_anew(ctest_t *test) {
    CHECK(test, fillrule_kit_warned(&g_disk));
    check_answer(test, fillrule_kit_look(&g_disk, 4319, 92480 * FILLRULE_KIT_MB), FILLRULE_FINE, 0);
    CHECK_EQ_U64(test, g_disk.entered, 1);
}

static void t_a_clock_set_back_forgets_the_short_look(ctest_t *test) {
    static const fillrule_kit_step rush = {1800, 108000, 0, 23400, FILLRULE_FILLS};
    static const fillrule_kit_step low = {0, FLOOR, 1, 0, FILLRULE_LOW};
    static const fillrule_kit_line still_low = {180, 1620, 180, 60000, 0};
    static const fillrule_kit_step fine = {1800, 60000, 0, 0, FILLRULE_FINE};
    CHECK(test, fillrule_kit_fast(&g_disk));
    check_steps(test, &rush, 1);
    check_steps(test, &low, 1);
    check_verdicts(test, &still_low, FILLRULE_LOW);
    check_steps(test, &fine, 1);
}

static void t_another_size_begins_anew(ctest_t *test) {
    fillrule_reading reading = {
        .at_s = FILLRULE_KIT_START_S + 4320,
        .free = 92480 * FILLRULE_KIT_MB,
        .size = FILLRULE_KIT_SIZE + 1,
        .floor = FLOOR * FILLRULE_KIT_MB,
    };
    CHECK(test, fillrule_kit_warned(&g_disk));
    check_answer(test, fillrule_look(&g_disk, &reading), FILLRULE_FINE, 0);
    CHECK_EQ_U64(test, g_disk.entered, 1);
}

static void t_the_same_second_changes_nothing(ctest_t *test) {
    CHECK(test, fillrule_kit_warned(&g_disk));
    memcpy(&g_before, &g_disk, sizeof g_disk);
    check_answer(test, fillrule_kit_look(&g_disk, 4320, 92480 * FILLRULE_KIT_MB), FILLRULE_FILLS, FILLRULE_KIT_START_S + 96800);
    CHECK_EQ_MEM(test, &g_disk, sizeof g_disk, &g_before, sizeof g_before);
}

static void t_samples_are_three_minutes_apart(ctest_t *test) {
    static const fillrule_kit_step steps[] = {
        {0, 60000, 0, 0, FILLRULE_FINE},
        {179, 60000, 0, 0, FILLRULE_FINE},
        {180, 60000, 0, 0, FILLRULE_FINE},
    };
    new_disk();
    check_steps(test, steps, 2);
    CHECK_EQ_U64(test, g_disk.entered, 1);
    check_steps(test, steps + 2, 1);
    CHECK_EQ_U64(test, g_disk.entered, 2);
}

static void t_a_wrong_reading_is_not_known(ctest_t *test) {
    fillrule_reading nothing = {.at_s = FILLRULE_KIT_START_S + 4500, .free = 0, .size = 0, .floor = 0};
    fillrule_reading more = {.at_s = FILLRULE_KIT_START_S + 4500, .free = FILLRULE_KIT_SIZE + 1, .size = FILLRULE_KIT_SIZE, .floor = 0};
    CHECK(test, fillrule_kit_warned(&g_disk));
    memcpy(&g_before, &g_disk, sizeof g_disk);
    check_answer(test, fillrule_look(&g_disk, &nothing), FILLRULE_UNKNOWN, 0);
    check_answer(test, fillrule_look(&g_disk, &more), FILLRULE_UNKNOWN, 0);
    CHECK_EQ_MEM(test, &g_disk, sizeof g_disk, &g_before, sizeof g_before);
}

static void t_the_largest_numbers_do_not_overflow(ctest_t *test) {
    const uint64_t loss_per_s = 1000000000000000;
    fillrule_reading reading = {.size = UINT64_MAX, .floor = 0};
    uint32_t others = 0;
    new_disk();
    for (uint64_t second = 0; second <= 3600; second += 180) {
        fillrule_answer answer = {0};
        bool known = second >= 1800;
        reading.at_s = UINT64_MAX - 3600 + second;
        reading.free = UINT64_MAX - second * loss_per_s;
        answer = fillrule_look(&g_disk, &reading);
        if (answer.verdict != (known ? FILLRULE_FILLS : FILLRULE_FINE)) others++;
        if (answer.full_s != (known ? UINT64_MAX : 0)) others++;
    }
    CHECK_EQ_U64(test, others, 0);
}

static void t_the_largest_floor_is_no_trouble(ctest_t *test) {
    fillrule_reading reading = {.at_s = 0, .free = UINT64_MAX, .size = UINT64_MAX, .floor = UINT64_MAX};
    check_answer(test, fillrule_look(new_disk(), &reading), FILLRULE_FINE, 0);
    reading.at_s = UINT64_MAX;
    reading.free = 0;
    check_answer(test, fillrule_look(&g_disk, &reading), FILLRULE_LOW, 0);
}

static void t_the_usual_floor_is_a_tenth_or_fifty_gigabytes(ctest_t *test) {
    CHECK_EQ_U64(test, fillrule_usual_floor(0), 0);
    CHECK_EQ_U64(test, fillrule_usual_floor(100000000000), 10000000000);
    CHECK_EQ_U64(test, fillrule_usual_floor(500000000000), 50000000000);
    CHECK_EQ_U64(test, fillrule_usual_floor(500000000010), 50000000000);
    CHECK_EQ_U64(test, fillrule_usual_floor(UINT64_MAX), 50000000000);
}

CTEST_SUITE("fillrule_edge", {"a_warning_does_not_flicker", t_a_warning_does_not_flicker},
            {"one_good_look_begins_the_ten_minutes_anew", t_one_good_look_begins_the_ten_minutes_anew},
            {"low_goes_away_ten_percent_above_the_floor", t_low_goes_away_ten_percent_above_the_floor},
            {"low_turns_into_fills_while_the_disk_still_fills", t_low_turns_into_fills_while_the_disk_still_fills},
            {"a_disk_just_above_the_floor_stays_reported", t_a_disk_just_above_the_floor_stays_reported},
            {"the_short_look_ends_at_six_hours", t_the_short_look_ends_at_six_hours},
            {"thirty_quiet_minutes_end_the_word", t_thirty_quiet_minutes_end_the_word},
            {"the_last_near_look_counts", t_the_last_near_look_counts},
            {"low_comes_before_the_short_look", t_low_comes_before_the_short_look},
            {"low_warns_without_any_forecast", t_low_warns_without_any_forecast},
            {"a_full_disk_is_low_at_any_floor", t_a_full_disk_is_low_at_any_floor},
            {"a_clock_set_back_begins_anew", t_a_clock_set_back_begins_anew},
            {"a_clock_set_back_forgets_the_short_look", t_a_clock_set_back_forgets_the_short_look},
            {"another_size_begins_anew", t_another_size_begins_anew},
            {"the_same_second_changes_nothing", t_the_same_second_changes_nothing},
            {"samples_are_three_minutes_apart", t_samples_are_three_minutes_apart},
            {"a_wrong_reading_is_not_known", t_a_wrong_reading_is_not_known},
            {"the_largest_numbers_do_not_overflow", t_the_largest_numbers_do_not_overflow},
            {"the_largest_floor_is_no_trouble", t_the_largest_floor_is_no_trouble},
            {"the_usual_floor_is_a_tenth_or_fifty_gigabytes", t_the_usual_floor_is_a_tenth_or_fifty_gigabytes})
