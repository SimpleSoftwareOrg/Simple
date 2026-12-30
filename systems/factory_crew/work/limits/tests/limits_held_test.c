#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/factory_crew/work/limits/tests/limits_bench.h"

enum { AHEAD_S = 2 * BENCH_DAY_S };

static crew_asked held_note(uint64_t count, int64_t seconds) {
    return (crew_asked){.person = BENCH_PERSON, .about = BENCH_FIRST, .value = count,
                        .until_us = limits_bench_now() + seconds * BENCH_SECOND_US};
}

static bool open_first(void) {
    return limits_bench_open() && limits_bench_add(BENCH_FIRST, BENCH_PERSON, CREW_ANTHROPIC);
}

static bool named_at(int64_t time_us) {
    limits_bench_pass((time_us - limits_bench_now()) / BENCH_SECOND_US);
    return limits_bench_tick() && limits_bench_count(CREW_KIND_RESET_HELD) == 1;
}

static bool see_week(const char *state, uint32_t used_ppm) {
    bench_line line = {.account = BENCH_FIRST, .window = "seven_day", .state = state, .used_ppm = used_ppm,
                       .reset_us = limits_bench_now() + BENCH_DAY_S * BENCH_SECOND_US};
    return limits_bench_see(&line);
}

static bool repeats(const crew_asked *note) {
    crew_reset_held held = {0};
    if (!limits_bench_output(CREW_KIND_RESET_HELD, 0, &held, sizeof held)) return false;
    return held.account == note->about && held.person == note->person && held.count == note->value &&
           held.valid_until_us == note->until_us;
}

static void t_an_unused_reset_is_named_in_time(ctest_t *test) {
    crew_asked note;
    CHECK(test, open_first());
    note = held_note(2, 10 * BENCH_DAY_S);
    CHECK_EQ_U64(test, limits_bench_hold(&note), CREW_DONE);
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_RESET_HELD), 1);
    CHECK(test, !named_at(note.until_us - (AHEAD_S + 1) * BENCH_SECOND_US));
    CHECK(test, named_at(note.until_us - (AHEAD_S - LIMITS_ASK_S) * BENCH_SECOND_US));
    CHECK(test, repeats(&note));
    CHECK(test, limits_bench_restart());
    CHECK(test, !named_at(note.until_us - BENCH_DAY_S * BENCH_SECOND_US));
    CHECK(test, limits_bench_folds_again());
}

static void t_exactly_48_hours_before_is_in_time(ctest_t *test) {
    crew_asked note;
    CHECK(test, open_first());
    note = held_note(1, AHEAD_S + BENCH_HOUR_S);
    CHECK_EQ_U64(test, limits_bench_hold(&note), CREW_DONE);
    CHECK(test, named_at(note.until_us - AHEAD_S * BENCH_SECOND_US));
}

static bool named_with(const char *state, uint32_t used_ppm, uint32_t count) {
    return see_week(state, used_ppm) && limits_bench_count(CREW_KIND_RESET_HELD) == count;
}

static void t_an_unused_reset_is_named_when_the_account_is_empty(ctest_t *test) {
    crew_asked note;
    CHECK(test, open_first());
    note = held_note(1, 0);
    note.until_us = 0;
    CHECK_EQ_U64(test, limits_bench_hold(&note), CREW_DONE);
    CHECK(test, named_with("lasts", 990000, 0));
    CHECK(test, named_with("empty", 1000000, 1));
    CHECK(test, named_with("empty", 1000000, 0));
    CHECK(test, named_with("lasts", 0, 0));
    CHECK(test, limits_bench_refuse(BENCH_FIRST, limits_bench_now() + BENCH_HOUR_S * BENCH_SECOND_US));
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_RESET_HELD), 1);
}

static void t_the_second_emptiness_is_named_too(ctest_t *test) {
    crew_asked note;
    CHECK(test, limits_bench_open() && limits_bench_add(BENCH_FIRST, BENCH_PERSON, CREW_OPENCODE));
    note = held_note(2, 10 * BENCH_DAY_S);
    CHECK_EQ_U64(test, limits_bench_hold(&note), CREW_DONE);
    for (uint32_t time = 0; time < 3; time++) {
        CHECK(test, limits_bench_refuse(BENCH_FIRST, limits_bench_now() + 2 * BENCH_HOUR_S * BENCH_SECOND_US));
        CHECK(test, repeats(&note) && limits_bench_count(CREW_KIND_RESET_HELD) == 1);
        limits_bench_pass(BENCH_HOUR_S);
        CHECK(test, limits_bench_refuse(BENCH_FIRST, limits_bench_now() + BENCH_HOUR_S * BENCH_SECOND_US));
        CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_LIMIT_SEEN), 1);
        CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_RESET_HELD), 0);
        limits_bench_pass(20 * BENCH_HOUR_S);
        CHECK(test, !limits_is_empty(limits_find(limits_bench_book(), BENCH_FIRST), limits_bench_now()));
    }
    CHECK(test, limits_bench_folds_again());
}

static void t_a_used_or_expired_reset_is_not_named(ctest_t *test) {
    crew_asked note;
    CHECK(test, open_first());
    note = held_note(1, 10 * BENCH_DAY_S);
    CHECK_EQ_U64(test, limits_bench_hold(&note), CREW_DONE);
    note.value = 0;
    CHECK_EQ_U64(test, limits_bench_hold(&note), CREW_DONE);
    CHECK(test, !named_at(note.until_us - BENCH_DAY_S * BENCH_SECOND_US));
    CHECK(test, open_first());
    note = held_note(1, 10 * BENCH_DAY_S);
    CHECK_EQ_U64(test, limits_bench_hold(&note), CREW_DONE);
    CHECK(test, !named_at(note.until_us));
}

static void t_the_same_note_twice_does_not_use_up_the_word(ctest_t *test) {
    crew_asked note;
    CHECK(test, open_first());
    note = held_note(1, BENCH_DAY_S);
    CHECK_EQ_U64(test, limits_bench_hold(&note), CREW_DONE);
    CHECK_EQ_U64(test, limits_bench_hold(&note), CREW_DONE);
    CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_RESET_HELD), 0);
    CHECK(test, named_at(limits_bench_now() + BENCH_SECOND_US));
}

static void t_only_the_owner_notes_a_reset(ctest_t *test) {
    static const struct {
        uint64_t person;
        uint64_t account;
        uint64_t count;
        int64_t seconds;
        uint8_t caller;
        uint8_t result;
    } cases[] = {{BENCH_OTHER, BENCH_FIRST, 1, 10, CREW_CALLER_PERSON, CREW_NOT_YOURS},
                 {BENCH_PERSON, BENCH_SECOND, 1, 10, CREW_CALLER_PERSON, CREW_NOT_YOURS},
                 {BENCH_PERSON, BENCH_FIRST, 1, 10, CREW_CALLER_PROGRAM, CREW_NOT_AGREED},
                 {BENCH_PERSON, BENCH_FIRST, CREW_RESETS_MOST + 1, 10, CREW_CALLER_PERSON, CREW_BAD_VALUE},
                 {BENCH_PERSON, BENCH_FIRST, CREW_RESETS_MOST, 10, CREW_CALLER_PERSON, CREW_DONE},
                 {BENCH_PERSON, BENCH_FIRST, 1, 0, CREW_CALLER_PERSON, CREW_BAD_VALUE}};
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        crew_asked note;
        CHECK(test, open_first());
        note = held_note(cases[index].count, cases[index].seconds);
        note.person = cases[index].person;
        note.about = cases[index].account;
        note.caller = cases[index].caller;
        CHECK_EQ_U64(test, limits_bench_hold(&note), cases[index].result);
        CHECK_EQ_U64(test, limits_bench_count(CREW_KIND_RESET_HELD), cases[index].result == CREW_DONE ? 1 : 0);
    }
}

static void t_a_closed_account_holds_nothing(ctest_t *test) {
    crew_asked note;
    CHECK(test, open_first());
    note = held_note(1, BENCH_DAY_S);
    CHECK_EQ_U64(test, limits_bench_hold(&note), CREW_DONE);
    CHECK(test, limits_bench_change(BENCH_FIRST, CREW_CHANGED_CLOSED, 0, 0));
    CHECK(test, !named_at(limits_bench_now() + BENCH_SECOND_US));
    CHECK_EQ_U64(test, limits_bench_hold(&note), CREW_NOT_FOUND);
}

CTEST_SUITE("limits_held",
            {"an_unused_reset_is_named_in_time", t_an_unused_reset_is_named_in_time},
            {"exactly_48_hours_before_is_in_time", t_exactly_48_hours_before_is_in_time},
            {"an_unused_reset_is_named_when_the_account_is_empty",
             t_an_unused_reset_is_named_when_the_account_is_empty},
            {"the_second_emptiness_is_named_too", t_the_second_emptiness_is_named_too},
            {"a_used_or_expired_reset_is_not_named", t_a_used_or_expired_reset_is_not_named},
            {"the_same_note_twice_does_not_use_up_the_word", t_the_same_note_twice_does_not_use_up_the_word},
            {"only_the_owner_notes_a_reset", t_only_the_owner_notes_a_reset},
            {"a_closed_account_holds_nothing", t_a_closed_account_holds_nothing})
