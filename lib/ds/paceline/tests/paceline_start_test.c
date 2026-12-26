#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/paceline/paceline.h"
#include "lib/ds/paceline/tests/paceline_kit.h"

enum { NOON = 4080, HALF = 5040, LATE = 9072, LAST = 9720, HOUR = 60, WORDS = 5, CASES = 5, SHARES = 600, SHARE_STEP = 5000 };

typedef struct word_row {
    uint32_t used_ppm;
    uint64_t pace_ppm_per_hour;
    paceline_start starts[WORDS];
} word_row;

static paceline_start start_with(uint32_t goal_ppm, int64_t minutes, uint32_t used_ppm, paceline_question question) {
    paceline_rule rule = paceline_usual();
    paceline_reading reading = paceline_kit_reading(minutes, used_ppm, 0);
    rule.goal_ppm = goal_ppm;
    return paceline_may_start(&rule, &reading, &question, paceline_kit_at(minutes)).start;
}

static paceline_start start_at(int64_t minutes, uint32_t used_ppm, bool begun) {
    return start_with(PACELINE_WHOLE_PPM, minutes, used_ppm, (paceline_question){.begun = begun});
}

static paceline_start start_after(paceline_limit limit, const paceline_reading *reading, int64_t now_us) {
    paceline_rule rule = paceline_usual();
    paceline_question question = {.limit = limit};
    return paceline_may_start(&rule, reading, &question, now_us).start;
}

static void t_the_line_grows_with_the_window(ctest_t *test) {
    CHECK_EQ_U64(test, start_at(0, 100000, false), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_at(0, 100001, false), PACELINE_START_NO_ROOM);
    CHECK_EQ_U64(test, start_at(HALF, 600000, false), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_at(HALF, 600001, false), PACELINE_START_NO_ROOM);
    CHECK_EQ_U64(test, start_with(400000, HALF, 300000, (paceline_question){0}), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_with(400000, HALF, 300001, (paceline_question){0}), PACELINE_START_NO_ROOM);
}

static void t_running_and_expected_work_count(ctest_t *test) {
    paceline_question question = {.reserved_ppm = 20000, .expected_ppm = 30000};
    paceline_question largest = {.reserved_ppm = UINT32_MAX, .expected_ppm = 1};
    CHECK_EQ_U64(test, start_with(PACELINE_WHOLE_PPM, HALF, 550000, question), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_with(PACELINE_WHOLE_PPM, HALF, 550001, question), PACELINE_START_NO_ROOM);
    CHECK_EQ_U64(test, start_with(PACELINE_WHOLE_PPM, HALF, 0, largest), PACELINE_START_NO_ROOM);
}

static void t_the_reserve_is_for_begun_work(ctest_t *test) {
    paceline_question more = {.word = PACELINE_WORD_MORE, .begun = true};
    CHECK_EQ_U64(test, start_at(LATE, 950000, false), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_at(LATE, 950001, false), PACELINE_START_NO_ROOM);
    CHECK_EQ_U64(test, start_at(LATE, 1000000, true), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_at(LATE, 1000001, true), PACELINE_START_NO_ROOM);
    CHECK_EQ_U64(test, start_with(PACELINE_WHOLE_PPM, LATE, 1000000, more), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_at(HALF, 600001, true), PACELINE_START_NO_ROOM);
    CHECK_EQ_U64(test, start_with(40000, HALF, 0, (paceline_question){0}), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_with(40000, HALF, 1, (paceline_question){0}), PACELINE_START_NO_ROOM);
    CHECK_EQ_U64(test, start_with(40000, HALF, 1, (paceline_question){.begun = true}), PACELINE_START_NOW);
}

static void t_the_last_hours_open_the_line(ctest_t *test) {
    paceline_question question = {.reserved_ppm = 10000, .expected_ppm = 10000};
    CHECK_EQ_U64(test, start_with(PACELINE_WHOLE_PPM, LAST - 1, 980000, question), PACELINE_START_NO_ROOM);
    CHECK_EQ_U64(test, start_with(PACELINE_WHOLE_PPM, LAST, 980000, question), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_with(PACELINE_WHOLE_PPM, LAST + 1, 980000, question), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_with(PACELINE_WHOLE_PPM, LAST + 1, 980001, question), PACELINE_START_NO_ROOM);
}

static void t_the_line_itself_falls_away_in_the_last_hours(ctest_t *test) {
    paceline_rule rule = paceline_usual();
    paceline_question question = {.begun = true};
    paceline_reading before = paceline_kit_reading(LAST - 1, 990000, 0);
    paceline_reading after = paceline_kit_reading(LAST + 1, 990000, 0);
    rule.ahead_ppm = 0;
    CHECK_EQ_U64(test, paceline_may_start(&rule, &before, &question, before.sampled_us).start, PACELINE_START_NO_ROOM);
    CHECK_EQ_U64(test, paceline_may_start(&rule, &after, &question, after.sampled_us).start, PACELINE_START_NOW);
}

static void t_a_goal_above_the_whole_is_the_whole(ctest_t *test) {
    CHECK_EQ_U64(test, start_with(UINT32_MAX, LAST, 1000000, (paceline_question){0}), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_with(UINT32_MAX, LAST, 1000001, (paceline_question){0}), PACELINE_START_NO_ROOM);
    CHECK_EQ_U64(test, start_with(UINT32_MAX, LAST, 1000001, (paceline_question){.word = PACELINE_WORD_SLOW}), PACELINE_START_TOO_FAST);
}

static void t_each_word_of_the_owner(ctest_t *test) {
    static const word_row rows[CASES] = {
        {500000, 5000, {PACELINE_START_NOW, PACELINE_START_NOW, PACELINE_START_NOW, PACELINE_START_STOPPED, PACELINE_START_NOW}},
        {500000, 5001, {PACELINE_START_NOW, PACELINE_START_NOW, PACELINE_START_TOO_FAST, PACELINE_START_STOPPED, PACELINE_START_NOW}},
        {510000, 0, {PACELINE_START_NO_ROOM, PACELINE_START_NOW, PACELINE_START_NO_ROOM, PACELINE_START_STOPPED, PACELINE_START_NO_ROOM}},
        {1000000, 0, {PACELINE_START_NO_ROOM, PACELINE_START_NOW, PACELINE_START_NO_ROOM, PACELINE_START_STOPPED, PACELINE_START_NO_ROOM}},
        {1000001, 0, {PACELINE_START_NO_ROOM, PACELINE_START_NO_ROOM, PACELINE_START_TOO_FAST, PACELINE_START_STOPPED, PACELINE_START_NO_ROOM}},
    };
    paceline_rule rule = paceline_usual();
    for (uint32_t index = 0; index < CASES; index++) {
        paceline_reading reading = paceline_kit_reading(NOON, rows[index].used_ppm, rows[index].pace_ppm_per_hour);
        for (paceline_word word = PACELINE_NO_WORD; word <= PACELINE_WORD_MORE; word++) {
            paceline_question question = {.word = word};
            paceline_answer answer = paceline_may_start(&rule, &reading, &question, paceline_kit_at(NOON));
            CHECK_EQ_U64(test, answer.start, rows[index].starts[word]);
            CHECK(test, answer.more_wanted == (word == PACELINE_WORD_MORE));
        }
    }
}

static void t_a_higher_share_never_allows_more(ctest_t *test) {
    for (paceline_word word = PACELINE_NO_WORD; word <= PACELINE_WORD_MORE; word++) {
        paceline_question question = {.word = word};
        uint32_t changes = 0;
        bool before = word != PACELINE_WORD_STOP;
        for (uint32_t share = 0; share < SHARES; share++) {
            bool starts = start_with(PACELINE_WHOLE_PPM, HALF, share * SHARE_STEP, question) == PACELINE_START_NOW;
            changes += starts != before ? 1u : 0u;
            before = starts;
        }
        CHECK_EQ_U64(test, changes, word == PACELINE_WORD_STOP ? 0 : 1);
        CHECK(test, !before);
        CHECK(test, start_with(PACELINE_WHOLE_PPM, HALF, UINT32_MAX, question) != PACELINE_START_NOW);
    }
}

static void t_begun_work_waits_for_slow_and_stop_too(ctest_t *test) {
    paceline_question slow = {.word = PACELINE_WORD_SLOW, .begun = true};
    paceline_question stop = {.word = PACELINE_WORD_STOP, .begun = true};
    CHECK_EQ_U64(test, start_with(PACELINE_WHOLE_PPM, LAST, 1000001, slow), PACELINE_START_TOO_FAST);
    CHECK_EQ_U64(test, start_with(PACELINE_WHOLE_PPM, LAST, 0, stop), PACELINE_START_STOPPED);
}

static void t_only_the_word_slow_needs_a_pace(ctest_t *test) {
    paceline_rule rule = paceline_usual();
    paceline_reading reading = paceline_kit_reading(HALF, 0, 0);
    paceline_question question = {0};
    reading.pace_known = false;
    CHECK_EQ_U64(test, paceline_may_start(&rule, &reading, &question, paceline_kit_at(HALF)).start, PACELINE_START_NOW);
    question.word = PACELINE_WORD_SLOW;
    CHECK_EQ_U64(test, paceline_may_start(&rule, &reading, &question, paceline_kit_at(HALF)).start, PACELINE_START_UNKNOWN);
}

static void t_without_a_fresh_share_the_answer_is_unknown(ctest_t *test) {
    paceline_reading reading = paceline_kit_reading(HALF, 0, 0);
    paceline_limit none = {0};
    CHECK_EQ_U64(test, start_after(none, &reading, paceline_kit_at(HALF + HOUR)), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_after(none, &reading, paceline_kit_at(HALF + HOUR) + 1), PACELINE_START_UNKNOWN);
    reading.reset_known = false;
    CHECK_EQ_U64(test, start_after(none, &reading, paceline_kit_at(HALF)), PACELINE_START_UNKNOWN);
}

static void t_r14_a_limit_answer_closes_until_the_reset(ctest_t *test) {
    paceline_limit limit = {
        .answered = true,
        .answered_us = paceline_kit_at(NOON),
        .reset_known = true,
        .reset_us = paceline_kit_at(KIT_LENGTH_MINUTES),
    };
    paceline_reading later = paceline_kit_reading(LATE, 800000, 0);
    paceline_reading last = paceline_kit_reading(KIT_LENGTH_MINUTES - 1, 800000, 0);
    paceline_reading next = paceline_kit_reading(KIT_LENGTH_MINUTES, 0, 0);
    next.reset_us = paceline_kit_at(2 * KIT_LENGTH_MINUTES);
    CHECK_EQ_U64(test, start_after((paceline_limit){0}, &later, paceline_kit_at(LATE)), PACELINE_START_NOW);
    CHECK_EQ_U64(test, start_after(limit, &later, paceline_kit_at(LATE)), PACELINE_START_LIMITED);
    CHECK_EQ_U64(test, start_after(limit, &last, limit.reset_us - 1), PACELINE_START_LIMITED);
    CHECK_EQ_U64(test, start_after(limit, &next, limit.reset_us), PACELINE_START_NOW);
}

static void t_the_word_stop_goes_before_a_limit_answer_and_slow_after(ctest_t *test) {
    paceline_limit limit = {.answered = true, .answered_us = paceline_kit_at(HALF), .reset_known = true, .reset_us = paceline_kit_at(LATE)};
    paceline_question stop = {.limit = limit, .word = PACELINE_WORD_STOP};
    paceline_question slow = {.limit = limit, .word = PACELINE_WORD_SLOW};
    CHECK_EQ_U64(test, start_with(PACELINE_WHOLE_PPM, HALF, 1000001, stop), PACELINE_START_STOPPED);
    CHECK_EQ_U64(test, start_with(PACELINE_WHOLE_PPM, HALF, 1000001, slow), PACELINE_START_LIMITED);
}

static void t_r14_a_limit_answer_without_a_reset_takes_that_of_the_window(ctest_t *test) {
    paceline_limit limit = {.answered = true, .answered_us = paceline_kit_at(NOON)};
    paceline_limit first = {.answered = true, .answered_us = paceline_kit_at(0)};
    paceline_reading last = paceline_kit_reading(KIT_LENGTH_MINUTES - 1, 800000, 0);
    paceline_reading next = paceline_kit_reading(KIT_LENGTH_MINUTES, 0, 0);
    next.reset_us = paceline_kit_at(2 * KIT_LENGTH_MINUTES);
    CHECK_EQ_U64(test, start_after(limit, &last, last.sampled_us), PACELINE_START_LIMITED);
    CHECK_EQ_U64(test, start_after(first, &last, last.sampled_us), PACELINE_START_LIMITED);
    CHECK_EQ_U64(test, start_after(limit, &next, next.sampled_us), PACELINE_START_NOW);
}

static void t_r14_the_reset_of_the_window_opens_it_without_a_new_reading(ctest_t *test) {
    paceline_limit limit = {.answered = true, .answered_us = paceline_kit_at(KIT_LENGTH_MINUTES) - 1};
    paceline_reading last = paceline_kit_reading(KIT_LENGTH_MINUTES - 1, 800000, 0);
    CHECK_EQ_U64(test, start_after(limit, &last, last.reset_us - 1), PACELINE_START_LIMITED);
    CHECK_EQ_U64(test, start_after(limit, &last, last.reset_us), PACELINE_START_UNKNOWN);
    CHECK_EQ_U64(test, start_after(limit, &last, last.reset_us + 1), PACELINE_START_UNKNOWN);
}

static void t_r14_an_answer_after_the_reset_closes_the_next_window(ctest_t *test) {
    paceline_limit limit = {.answered = true, .answered_us = paceline_kit_at(KIT_LENGTH_MINUTES)};
    paceline_reading last = paceline_kit_reading(KIT_LENGTH_MINUTES - 1, 800000, 0);
    CHECK_EQ_U64(test, start_after(limit, &last, limit.answered_us), PACELINE_START_LIMITED);
    CHECK_EQ_U64(test, start_after(limit, &last, paceline_kit_at(2 * KIT_LENGTH_MINUTES) - 1), PACELINE_START_LIMITED);
    CHECK_EQ_U64(test, start_after(limit, &last, paceline_kit_at(2 * KIT_LENGTH_MINUTES)), PACELINE_START_UNKNOWN);
}

static void t_r14_the_reset_of_the_answer_goes_before_that_of_the_window(ctest_t *test) {
    paceline_limit limit = {.answered = true, .answered_us = paceline_kit_at(NOON), .reset_known = true, .reset_us = paceline_kit_at(HALF)};
    paceline_reading reading = paceline_kit_reading(HALF - 1, 0, 0);
    CHECK_EQ_U64(test, start_after(limit, &reading, limit.reset_us - 1), PACELINE_START_LIMITED);
    CHECK_EQ_U64(test, start_after(limit, &reading, limit.reset_us), PACELINE_START_NOW);
}

static void t_r14_without_any_reset_it_closes_for_one_length(ctest_t *test) {
    paceline_limit limit = {.answered = true, .answered_us = paceline_kit_at(NOON)};
    paceline_reading reading = paceline_kit_reading(NOON, 800000, 0);
    reading.reset_known = false;
    CHECK_EQ_U64(test, start_after(limit, &reading, paceline_kit_at(NOON + KIT_LENGTH_MINUTES) - 1), PACELINE_START_LIMITED);
    CHECK_EQ_U64(test, start_after(limit, &reading, paceline_kit_at(NOON + KIT_LENGTH_MINUTES)), PACELINE_START_UNKNOWN);
}

CTEST_SUITE("paceline_start",
            {"the_line_grows_with_the_window", t_the_line_grows_with_the_window},
            {"running_and_expected_work_count", t_running_and_expected_work_count},
            {"the_reserve_is_for_begun_work", t_the_reserve_is_for_begun_work},
            {"the_last_hours_open_the_line", t_the_last_hours_open_the_line},
            {"the_line_itself_falls_away_in_the_last_hours", t_the_line_itself_falls_away_in_the_last_hours},
            {"a_goal_above_the_whole_is_the_whole", t_a_goal_above_the_whole_is_the_whole},
            {"each_word_of_the_owner", t_each_word_of_the_owner},
            {"a_higher_share_never_allows_more", t_a_higher_share_never_allows_more},
            {"begun_work_waits_for_slow_and_stop_too", t_begun_work_waits_for_slow_and_stop_too},
            {"only_the_word_slow_needs_a_pace", t_only_the_word_slow_needs_a_pace},
            {"without_a_fresh_share_the_answer_is_unknown", t_without_a_fresh_share_the_answer_is_unknown},
            {"the_word_stop_goes_before_a_limit_answer_and_slow_after", t_the_word_stop_goes_before_a_limit_answer_and_slow_after},
            {"r14_a_limit_answer_closes_until_the_reset", t_r14_a_limit_answer_closes_until_the_reset},
            {"r14_a_limit_answer_without_a_reset_takes_that_of_the_window", t_r14_a_limit_answer_without_a_reset_takes_that_of_the_window},
            {"r14_the_reset_of_the_window_opens_it_without_a_new_reading", t_r14_the_reset_of_the_window_opens_it_without_a_new_reading},
            {"r14_an_answer_after_the_reset_closes_the_next_window", t_r14_an_answer_after_the_reset_closes_the_next_window},
            {"r14_the_reset_of_the_answer_goes_before_that_of_the_window", t_r14_the_reset_of_the_answer_goes_before_that_of_the_window},
            {"r14_without_any_reset_it_closes_for_one_length", t_r14_without_any_reset_it_closes_for_one_length})
