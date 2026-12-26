#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/harmrule/harmrule.h"

enum { DAY = 86400, WEEK = 604800, UNKNOWN = -1, MONTH = 30, LIFE_ROWS = 5, SPARE_ROWS = 9 };

typedef struct life_row {
    int64_t used;
    harmrule_answer answer;
} life_row;

typedef struct spare_row {
    int64_t spare;
    int64_t least;
    harmrule_answer answer;
} spare_row;

static const harmrule_answer NOTHING_KNOWN = {HARMRULE_UNKNOWN, HARMRULE_NO_CAUSE};
static const harmrule_answer FINE = {HARMRULE_FINE, HARMRULE_NO_CAUSE};
static const harmrule_answer WORN = {HARMRULE_WEARS_OUT, HARMRULE_USED_LIFE};
static const harmrule_answer NO_SPARE = {HARMRULE_FAILING, HARMRULE_SPARE};
static const harmrule_answer ERRORS = {HARMRULE_FAILING, HARMRULE_ERRORS};

static harmrule_wear_sample good(uint64_t day) {
    return (harmrule_wear_sample){.at_s = day * DAY, .used = 10, .spare = 100, .spare_least = 10, .errors = 0};
}

static harmrule_wear_sample nothing(uint64_t day) {
    return (harmrule_wear_sample){day * DAY, UNKNOWN, UNKNOWN, UNKNOWN, UNKNOWN};
}

static harmrule_answer look(harmrule_wear *wear, harmrule_wear_sample sample) {
    harmrule_wear_rule rule = harmrule_wear_usual();
    return harmrule_wear_look(&rule, wear, &sample);
}

static harmrule_answer used_of(harmrule_wear *wear, uint64_t day, int64_t used) {
    harmrule_wear_sample sample = good(day);
    sample.used = used;
    return look(wear, sample);
}

static harmrule_answer spare_of(harmrule_wear *wear, int64_t spare, int64_t least) {
    harmrule_wear_sample sample = good(0);
    sample.spare = spare;
    sample.spare_least = least;
    return look(wear, sample);
}

static harmrule_answer errors_of(harmrule_wear *wear, uint64_t at_s, int64_t errors) {
    harmrule_wear_sample sample = good(0);
    sample.at_s = at_s;
    sample.errors = errors;
    return look(wear, sample);
}

static void expect(ctest_t *test, harmrule_answer answer, harmrule_answer wanted) {
    CHECK_EQ_U64(test, answer.verdict, wanted.verdict);
    CHECK_EQ_U64(test, answer.cause, wanted.cause);
}

static void t_the_rated_life_ends_at_the_limit(ctest_t *test) {
    const life_row rows[LIFE_ROWS] = {{0, FINE}, {89, FINE}, {90, WORN}, {255, WORN}, {INT64_MAX, WORN}};
    harmrule_wear back = {0};
    for (uint32_t index = 0; index < LIFE_ROWS; index++) {
        harmrule_wear wear = {0};
        expect(test, used_of(&wear, 0, rows[index].used), rows[index].answer);
    }
    expect(test, used_of(&back, 0, 90), WORN);
    expect(test, used_of(&back, 1, 89), FINE);
}

static void t_the_spare_ends_at_its_threshold(ctest_t *test) {
    const spare_row rows[SPARE_ROWS] = {
        {11, 10, FINE},      {10, 10, NO_SPARE}, {9, 10, NO_SPARE},           {0, 0, NO_SPARE},                  {1, 0, FINE},
        {UNKNOWN, 10, FINE}, {5, UNKNOWN, FINE}, {UNKNOWN, UNKNOWN, FINE}, {INT64_MAX, INT64_MAX, NO_SPARE},
    };
    for (uint32_t index = 0; index < SPARE_ROWS; index++) {
        harmrule_wear wear = {0};
        expect(test, spare_of(&wear, rows[index].spare, rows[index].least), rows[index].answer);
    }
}

static void t_a_failing_disk_stays_failing_after_a_good_sample(ctest_t *test) {
    harmrule_wear wear = {0};
    expect(test, spare_of(&wear, 5, 10), NO_SPARE);
    expect(test, look(&wear, good(1)), NO_SPARE);
    expect(test, errors_of(&wear, 2 * DAY, 1), NO_SPARE);
    expect(test, errors_of(&wear, 3 * DAY, 2), NO_SPARE);
    expect(test, look(&wear, nothing(4)), NO_SPARE);
    expect(test, used_of(&wear, 5, 95), NO_SPARE);
}

static void t_old_errors_that_do_not_grow_are_no_alarm(ctest_t *test) {
    harmrule_wear wear = {0};
    for (uint64_t day = 0; day < MONTH; day++) expect(test, errors_of(&wear, day * DAY, 5000), FINE);
}

static void t_errors_that_grow_twice_in_seven_days_are_failing(ctest_t *test) {
    harmrule_wear within = {0};
    harmrule_wear later = {0};
    expect(test, errors_of(&within, 0, 0), FINE);
    expect(test, errors_of(&within, DAY, 1), FINE);
    expect(test, errors_of(&within, DAY + WEEK, 2), ERRORS);
    expect(test, look(&within, good(9)), ERRORS);
    expect(test, errors_of(&later, 0, 0), FINE);
    expect(test, errors_of(&later, DAY, 1), FINE);
    expect(test, errors_of(&later, DAY + WEEK + 1, 2), FINE);
    expect(test, errors_of(&later, 9 * DAY, 3), ERRORS);
}

static void t_one_growth_is_one_however_large(ctest_t *test) {
    harmrule_wear wear = {0};
    expect(test, errors_of(&wear, 0, 0), FINE);
    expect(test, errors_of(&wear, DAY, INT64_MAX), FINE);
    expect(test, errors_of(&wear, 2 * DAY, INT64_MAX), FINE);
}

static void t_a_clock_set_back_is_no_time(ctest_t *test) {
    harmrule_wear wear = {0};
    expect(test, errors_of(&wear, 0, 0), FINE);
    expect(test, errors_of(&wear, 10 * DAY, 1), FINE);
    expect(test, errors_of(&wear, 9 * DAY, 2), ERRORS);
}

static void t_the_first_known_number_is_no_growth(ctest_t *test) {
    harmrule_wear wear = {0};
    expect(test, errors_of(&wear, 0, UNKNOWN), FINE);
    expect(test, errors_of(&wear, DAY, 7), FINE);
    expect(test, errors_of(&wear, 2 * DAY, 8), FINE);
    expect(test, errors_of(&wear, 3 * DAY, 9), ERRORS);
}

static void t_unknown_errors_do_not_begin_anew(ctest_t *test) {
    harmrule_wear wear = {0};
    expect(test, errors_of(&wear, 0, 5), FINE);
    expect(test, errors_of(&wear, DAY, UNKNOWN), FINE);
    expect(test, errors_of(&wear, 2 * DAY, 5), FINE);
    expect(test, errors_of(&wear, 3 * DAY, 6), FINE);
    expect(test, errors_of(&wear, 4 * DAY, UNKNOWN), FINE);
    expect(test, errors_of(&wear, 5 * DAY, 7), ERRORS);
}

static void t_a_counter_that_begins_anew_is_no_growth(ctest_t *test) {
    harmrule_wear wear = {0};
    expect(test, errors_of(&wear, 0, 100), FINE);
    expect(test, errors_of(&wear, DAY, 3), FINE);
    expect(test, errors_of(&wear, 2 * DAY, 4), FINE);
    expect(test, errors_of(&wear, 3 * DAY, 5), ERRORS);
}

static void t_the_worst_answer_wins(ctest_t *test) {
    harmrule_wear worn = {0};
    harmrule_wear_sample sample = good(0);
    sample.used = 95;
    for (int64_t day = 0; day < 3; day++) {
        sample.at_s += DAY;
        sample.errors = day;
        expect(test, look(&worn, sample), day < 2 ? WORN : ERRORS);
    }
    harmrule_wear empty = {0};
    sample.spare = 5;
    expect(test, look(&empty, sample), NO_SPARE);
}

static void t_the_spare_is_named_before_the_errors(ctest_t *test) {
    harmrule_wear wear = {0};
    harmrule_wear_sample sample = good(2);
    sample.spare = 5;
    sample.errors = 2;
    expect(test, look(&wear, good(0)), FINE);
    expect(test, errors_of(&wear, DAY, 1), FINE);
    expect(test, look(&wear, sample), NO_SPARE);
}

static void t_values_that_are_not_known_are_not_fine(ctest_t *test) {
    harmrule_wear wear = {0};
    harmrule_wear only_spare = {0};
    harmrule_wear_sample sample = nothing(0);
    sample.spare = 5;
    sample.spare_least = 10;
    expect(test, look(&wear, nothing(0)), NOTHING_KNOWN);
    expect(test, used_of(&wear, 1, UNKNOWN), NOTHING_KNOWN);
    expect(test, look(&wear, good(2)), FINE);
    expect(test, used_of(&wear, 3, UNKNOWN), FINE);
    expect(test, used_of(&wear, 4, 90), WORN);
    expect(test, look(&wear, nothing(5)), WORN);
    expect(test, look(&only_spare, sample), NO_SPARE);
}

static void t_the_smallest_number_is_not_known(ctest_t *test) {
    harmrule_wear wear = {0};
    harmrule_wear_sample sample = {0, INT64_MIN, INT64_MIN, INT64_MIN, INT64_MIN};
    expect(test, look(&wear, sample), NOTHING_KNOWN);
    expect(test, errors_of(&wear, DAY, 1), FINE);
    expect(test, errors_of(&wear, 2 * DAY, 2), FINE);
}

static void t_the_wear_limits_are_input(ctest_t *test) {
    harmrule_wear_rule rule = {.used_most = 0, .again_s = 0};
    harmrule_wear_sample sample = {.at_s = 5, .used = 0, .spare = 100, .spare_least = 10, .errors = 0};
    harmrule_wear same = {0};
    harmrule_wear apart = {0};
    expect(test, harmrule_wear_look(&rule, &same, &sample), WORN);
    rule.used_most = 90;
    for (int64_t errors = 0; errors < 3; errors++) {
        sample.errors = errors;
        expect(test, harmrule_wear_look(&rule, &same, &sample), errors < 2 ? FINE : ERRORS);
    }
    for (int64_t errors = 0; errors < 3; errors++) {
        sample.errors = errors;
        expect(test, harmrule_wear_look(&rule, &apart, &sample), FINE);
        sample.at_s += 1;
    }
}

CTEST_SUITE("harmrule_wear", {"the_rated_life_ends_at_the_limit", t_the_rated_life_ends_at_the_limit},
            {"the_spare_ends_at_its_threshold", t_the_spare_ends_at_its_threshold},
            {"a_failing_disk_stays_failing_after_a_good_sample", t_a_failing_disk_stays_failing_after_a_good_sample},
            {"old_errors_that_do_not_grow_are_no_alarm", t_old_errors_that_do_not_grow_are_no_alarm},
            {"errors_that_grow_twice_in_seven_days_are_failing", t_errors_that_grow_twice_in_seven_days_are_failing},
            {"one_growth_is_one_however_large", t_one_growth_is_one_however_large},
            {"a_clock_set_back_is_no_time", t_a_clock_set_back_is_no_time},
            {"the_first_known_number_is_no_growth", t_the_first_known_number_is_no_growth},
            {"unknown_errors_do_not_begin_anew", t_unknown_errors_do_not_begin_anew},
            {"a_counter_that_begins_anew_is_no_growth", t_a_counter_that_begins_anew_is_no_growth},
            {"the_worst_answer_wins", t_the_worst_answer_wins},
            {"the_spare_is_named_before_the_errors", t_the_spare_is_named_before_the_errors},
            {"values_that_are_not_known_are_not_fine", t_values_that_are_not_known_are_not_fine},
            {"the_smallest_number_is_not_known", t_the_smallest_number_is_not_known},
            {"the_wear_limits_are_input", t_the_wear_limits_are_input})
