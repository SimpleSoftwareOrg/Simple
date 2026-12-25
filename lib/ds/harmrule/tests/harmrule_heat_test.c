#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/harmrule/harmrule.h"

enum { LIMIT = 90, HOT = 91, COOL = 85, BETWEEN = 86, UNKNOWN = -1, LENGTH = 300, EDGES = 8, LOOKS = 1000 };

typedef struct stretch {
    uint64_t from_s;
    uint64_t seconds;
    int64_t degrees;
} stretch;

typedef struct edge_row {
    int64_t degrees;
    harmrule_verdict from_zeros;
    harmrule_verdict after_heat;
} edge_row;

static harmrule_answer look(harmrule_heat *heat, uint64_t at_s, int64_t degrees) {
    harmrule_heat_rule rule = harmrule_processor_usual();
    harmrule_heat_sample sample = {at_s, degrees};
    return harmrule_heat_look(&rule, heat, &sample);
}

static harmrule_answer hold(const harmrule_heat_rule *rule, harmrule_heat *heat, stretch part) {
    harmrule_answer answer = heat->answer;
    for (uint64_t index = 0; index <= part.seconds; index++) {
        harmrule_heat_sample sample = {part.from_s + index, part.degrees};
        answer = harmrule_heat_look(rule, heat, &sample);
    }
    return answer;
}

static harmrule_answer keep(harmrule_heat *heat, uint64_t from_s, uint64_t seconds, int64_t degrees) {
    harmrule_heat_rule rule = harmrule_processor_usual();
    return hold(&rule, heat, (stretch){from_s, seconds, degrees});
}

static harmrule_answer each(harmrule_heat *heat, uint64_t step_s, uint32_t looks) {
    harmrule_answer answer = heat->answer;
    for (uint32_t index = 0; index < looks; index++) answer = look(heat, index * step_s, HOT);
    return answer;
}

static void expect(ctest_t *test, harmrule_answer answer, harmrule_verdict verdict) {
    CHECK_EQ_U64(test, answer.verdict, verdict);
    CHECK_EQ_U64(test, answer.cause, verdict == HARMRULE_HOT ? HARMRULE_PROCESSOR_HEAT : HARMRULE_NO_CAUSE);
}

static void t_four_minutes_and_fifty_nine_seconds_is_no_heat(ctest_t *test) {
    harmrule_heat heat = {0};
    expect(test, keep(&heat, 0, 299, HOT), HARMRULE_FINE);
    expect(test, look(&heat, 300, HOT), HARMRULE_HOT);
}

static void t_exactly_the_limit_is_not_hot(ctest_t *test) {
    harmrule_heat_rule disk_rule = harmrule_disk_usual();
    harmrule_heat processor = {0};
    harmrule_heat disk = {0};
    expect(test, keep(&processor, 1000, 600, LIMIT), HARMRULE_FINE);
    expect(test, keep(&processor, 1601, 600, HOT), HARMRULE_HOT);
    expect(test, hold(&disk_rule, &disk, (stretch){1000, 600, 70}), HARMRULE_FINE);
    harmrule_answer answer = hold(&disk_rule, &disk, (stretch){1601, 600, 71});
    CHECK_EQ_U64(test, answer.verdict, HARMRULE_HOT);
    CHECK_EQ_U64(test, answer.cause, HARMRULE_DISK_HEAT);
}

static void t_one_look_at_the_limit_begins_anew(ctest_t *test) {
    harmrule_heat heat = {0};
    (void)keep(&heat, 0, 299, HOT);
    (void)look(&heat, 300, LIMIT);
    expect(test, keep(&heat, 301, 299, HOT), HARMRULE_FINE);
    expect(test, look(&heat, 601, HOT), HARMRULE_HOT);
}

static void t_a_gap_in_the_samples_is_no_heat(ctest_t *test) {
    harmrule_heat heat = {0};
    (void)keep(&heat, 0, 120, HOT);
    expect(test, keep(&heat, 121, 119, UNKNOWN), HARMRULE_FINE);
    expect(test, keep(&heat, 241, 179, HOT), HARMRULE_FINE);
    expect(test, look(&heat, 421, HOT), HARMRULE_HOT);
}

static void t_an_unknown_value_changes_no_answer(ctest_t *test) {
    harmrule_heat heat = {0};
    expect(test, keep(&heat, 0, 1000, UNKNOWN), HARMRULE_UNKNOWN);
    expect(test, look(&heat, 1001, HOT), HARMRULE_FINE);
    expect(test, keep(&heat, 1002, 299, HOT), HARMRULE_HOT);
    expect(test, keep(&heat, 1302, 900, UNKNOWN), HARMRULE_HOT);
}

static void t_missing_looks_are_no_time(ctest_t *test) {
    harmrule_heat apart = {0};
    harmrule_heat minutes = {0};
    harmrule_heat widest = {0};
    harmrule_heat too_wide = {0};
    expect(test, each(&apart, LENGTH, 2), HARMRULE_FINE);
    expect(test, each(&minutes, 60, 5), HARMRULE_FINE);
    expect(test, look(&minutes, 300, HOT), HARMRULE_HOT);
    expect(test, each(&widest, 120, 3), HARMRULE_FINE);
    expect(test, look(&widest, 360, HOT), HARMRULE_HOT);
    expect(test, each(&too_wide, 121, 30), HARMRULE_FINE);
}

static void t_the_parts_around_a_gap_are_added(ctest_t *test) {
    harmrule_heat heat = {0};
    (void)keep(&heat, 0, 200, HOT);
    expect(test, keep(&heat, 100000, 99, HOT), HARMRULE_FINE);
    expect(test, look(&heat, 100100, HOT), HARMRULE_HOT);
}

static void t_it_cools_for_five_minutes_five_degrees_below(ctest_t *test) {
    harmrule_heat heat = {0};
    expect(test, keep(&heat, 0, 300, HOT), HARMRULE_HOT);
    expect(test, keep(&heat, 301, 299, COOL), HARMRULE_HOT);
    expect(test, look(&heat, 601, COOL), HARMRULE_FINE);
}

static void t_it_stays_hot_in_between(ctest_t *test) {
    harmrule_heat warm = {0};
    harmrule_heat broken = {0};
    (void)keep(&warm, 0, 300, HOT);
    expect(test, keep(&warm, 301, 1700, BETWEEN), HARMRULE_HOT);
    (void)keep(&broken, 0, 300, HOT);
    (void)keep(&broken, 301, 299, COOL);
    (void)look(&broken, 601, BETWEEN);
    expect(test, keep(&broken, 602, 299, COOL), HARMRULE_HOT);
    expect(test, look(&broken, 902, COOL), HARMRULE_FINE);
}

static void t_an_unknown_value_does_not_cool(ctest_t *test) {
    harmrule_heat heat = {0};
    (void)keep(&heat, 0, 300, HOT);
    (void)keep(&heat, 301, 100, COOL);
    expect(test, keep(&heat, 402, 500, UNKNOWN), HARMRULE_HOT);
    expect(test, keep(&heat, 903, 199, COOL), HARMRULE_HOT);
    expect(test, look(&heat, 1103, COOL), HARMRULE_FINE);
}

static void t_a_clock_set_back_is_no_time(ctest_t *test) {
    harmrule_heat back = {0};
    harmrule_heat still = {0};
    (void)keep(&back, 1000, 200, HOT);
    expect(test, keep(&back, 500, 99, HOT), HARMRULE_FINE);
    expect(test, look(&back, 600, HOT), HARMRULE_HOT);
    for (uint32_t index = 0; index < LOOKS; index++) expect(test, look(&still, 5, HOT), HARMRULE_FINE);
}

static void t_every_edge_of_the_degrees(ctest_t *test) {
    static const edge_row rows[EDGES] = {
        {INT64_MIN, HARMRULE_UNKNOWN, HARMRULE_HOT}, {UNKNOWN, HARMRULE_UNKNOWN, HARMRULE_HOT}, {0, HARMRULE_FINE, HARMRULE_FINE},
        {COOL, HARMRULE_FINE, HARMRULE_FINE},        {BETWEEN, HARMRULE_FINE, HARMRULE_HOT},    {LIMIT, HARMRULE_FINE, HARMRULE_HOT},
        {HOT, HARMRULE_HOT, HARMRULE_HOT},           {INT64_MAX, HARMRULE_HOT, HARMRULE_HOT},
    };
    for (uint32_t index = 0; index < EDGES; index++) {
        harmrule_heat first = {0};
        harmrule_heat after = {0};
        expect(test, keep(&first, 0, LENGTH, rows[index].degrees), rows[index].from_zeros);
        (void)keep(&after, 0, LENGTH, HOT);
        expect(test, keep(&after, 301, LENGTH, rows[index].degrees), rows[index].after_heat);
    }
}

static void t_the_limits_are_input(ctest_t *test) {
    harmrule_heat_rule at_once = {HARMRULE_PROCESSOR_HEAT, 0, 5, 0, 0};
    harmrule_heat_rule low = harmrule_processor_usual();
    harmrule_heat zero = {0};
    harmrule_heat one = {0};
    harmrule_heat heat = {0};
    low.limit = 3;
    expect(test, hold(&at_once, &zero, (stretch){0, 0, 0}), HARMRULE_FINE);
    expect(test, hold(&at_once, &one, (stretch){0, 0, 1}), HARMRULE_HOT);
    expect(test, hold(&low, &heat, (stretch){0, 300, 4}), HARMRULE_HOT);
    expect(test, hold(&low, &heat, (stretch){301, 300, 1}), HARMRULE_HOT);
    expect(test, hold(&low, &heat, (stretch){602, 300, 0}), HARMRULE_FINE);
}

static void t_the_largest_limit_is_no_special_value(ctest_t *test) {
    harmrule_heat_rule rule = harmrule_processor_usual();
    harmrule_heat at_limit = {0};
    harmrule_heat above = {0};
    rule.limit = UINT32_MAX;
    expect(test, hold(&rule, &at_limit, (stretch){0, 300, UINT32_MAX}), HARMRULE_FINE);
    expect(test, hold(&rule, &above, (stretch){0, 300, INT64_C(4294967296)}), HARMRULE_HOT);
}

static void t_the_largest_times_do_not_wrap(ctest_t *test) {
    harmrule_heat heat = {0};
    expect(test, keep(&heat, UINT64_MAX - 300, 299, HOT), HARMRULE_FINE);
    expect(test, look(&heat, UINT64_MAX, HOT), HARMRULE_HOT);
    expect(test, look(&heat, 0, HOT), HARMRULE_HOT);
}

CTEST_SUITE("harmrule_heat",
            {"four_minutes_and_fifty_nine_seconds_is_no_heat", t_four_minutes_and_fifty_nine_seconds_is_no_heat},
            {"exactly_the_limit_is_not_hot", t_exactly_the_limit_is_not_hot},
            {"one_look_at_the_limit_begins_anew", t_one_look_at_the_limit_begins_anew},
            {"a_gap_in_the_samples_is_no_heat", t_a_gap_in_the_samples_is_no_heat},
            {"an_unknown_value_changes_no_answer", t_an_unknown_value_changes_no_answer},
            {"missing_looks_are_no_time", t_missing_looks_are_no_time},
            {"the_parts_around_a_gap_are_added", t_the_parts_around_a_gap_are_added},
            {"it_cools_for_five_minutes_five_degrees_below", t_it_cools_for_five_minutes_five_degrees_below},
            {"it_stays_hot_in_between", t_it_stays_hot_in_between},
            {"an_unknown_value_does_not_cool", t_an_unknown_value_does_not_cool},
            {"a_clock_set_back_is_no_time", t_a_clock_set_back_is_no_time},
            {"every_edge_of_the_degrees", t_every_edge_of_the_degrees}, {"the_limits_are_input", t_the_limits_are_input},
            {"the_largest_limit_is_no_special_value", t_the_largest_limit_is_no_special_value},
            {"the_largest_times_do_not_wrap", t_the_largest_times_do_not_wrap})
