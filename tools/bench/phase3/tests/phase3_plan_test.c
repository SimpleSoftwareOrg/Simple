#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/bench/phase3/phase3_new.h"

enum { PLAN_TEXT_BYTES = 65536, SHORT_BYTES = 64 };

static phase3_plan_room room;
static char text_room[PLAN_TEXT_BYTES];

static core_str_t printed(void) {
    core_buf_t out;
    if (!core_buf_init(&out, text_room, sizeof text_room) || !phase3_plan_print(&room, &out)) {
        return (core_str_t){NULL, 0};
    }
    return core_buf_str(&out);
}

static bool has_line(core_str_t text, const char *line) {
    core_str_t wanted = core_str_from_cstr(line);
    size_t found = core_str_find(text, wanted);
    size_t end = found + wanted.len;
    return text.ptr != NULL && found < text.len && (end == text.len || text.ptr[end] == '\n');
}

static uint64_t last_number(core_str_t line) {
    uint64_t value = 0;
    uint64_t scale = 1;
    for (size_t left = line.len; left > 0 && line.ptr[left - 1] >= '0' && line.ptr[left - 1] <= '9'; left--) {
        value += scale * (uint64_t)(line.ptr[left - 1] - '0');
        scale *= 10;
    }
    return value;
}

static core_str_t printed_like(core_str_t text, const char *pinned) {
    core_str_t lead = core_str_from_cstr(pinned);
    while (lead.len > 0 && lead.ptr[lead.len - 1] != ' ') lead.len--;
    core_str_t rest = text;
    core_str_t line;
    while (rest.len > 0 && core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (core_str_starts_with(line, lead)) return line;
    }
    return (core_str_t){NULL, 0};
}

static void check_bound(ctest_t *test, core_str_t text, const char *pinned) {
    uint64_t found = last_number(printed_like(text, pinned));
    uint64_t expected = last_number(core_str_from_cstr(pinned));
    CHECK_EQ_U64(test, found, expected);
    CHECK(test, has_line(text, pinned));
}

static uint32_t lines_starting(core_str_t text, const char *word) {
    core_str_t rest = text;
    core_str_t line;
    uint32_t count = 0;
    while (rest.len > 0 && core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        count += core_str_starts_with(line, core_str_from_cstr(word)) ? 1u : 0u;
    }
    return count;
}

static void t_the_plan_gives_the_pinned_step_bounds(ctest_t *test) {
    core_str_t text = printed();
    check_bound(test, text, "system 1 venue step_bytes 4194304 inbox_inputs 5 bound 2402768");
    check_bound(test, text, "system 2 money step_bytes 4194304 inbox_inputs 5 bound 4147544");
    check_bound(test, text, "system 3 outside step_bytes 1048576 inbox_inputs 4 bound 617376");
    check_bound(test, text, "system 4 front step_bytes 4194304 inbox_inputs 4 bound 2227928");
    check_bound(test, text, "system 5 trade step_bytes 819200 inbox_inputs 3 bound 790312");
    check_bound(test, text, "system 6 house step_bytes 1048576 inbox_inputs 4 bound 706048");
    check_bound(test, text, "system 7 posting step_bytes 4194304 inbox_inputs 8 bound 3925512");
    check_bound(test, text, "system 8 inbox step_bytes 4194304 inbox_inputs 8 bound 2516344");
    check_bound(test, text, "system 9 screens step_bytes 524288 inbox_inputs 4 bound 263168");
    CHECK_EQ_U64(test, lines_starting(text, "system "), CLUB_SYSTEMS);
}

static void t_the_marks_are_the_computed_ones(ctest_t *test) {
    phase3_marks marks = phase3_marks_of();
    core_str_t text = printed();
    CHECK_EQ_U64(test, marks.floor, 28729848);
    CHECK_EQ_U64(test, marks.step, 32932384);
    CHECK_EQ_U64(test, marks.drain, 142966784);
    CHECK_EQ_U64(test, marks.push, 175899168);
    CHECK(test, has_line(text, "marks floor 28729848 step 32932384 drain 142966784 push 175899168"));
    CHECK_EQ_U64(test, marks.push, marks.step + marks.drain);
}

static const char *const tick_lines[] = {"tick 1 calendar", "tick 1 people",   "tick 1 reservations", "tick 1 staff",
                                         "tick 1 feedback", "tick 2 money",    "tick 2 pos",          "tick 2 bank",
                                         "tick 2 invoices", "tick 2 books",    "tick 3 icash",        "tick 3 d1",
                                         "tick 3 viva",     "tick 3 sync",     "tick 4 mcp",          "tick 5 mix",     "tick 5 recipes",
                                         "tick 5 supply",   "tick 6 knowhow", "tick 6 cases",       "tick 7 editorial",
                                         "tick 7 channels", "tick 7 16394",    "tick 8 mail", "tick 8 sources", "tick 9 book"};

static void t_the_twenty_six_tick_bindings_are_named(ctest_t *test) {
    core_str_t text = printed();
    for (size_t index = 0; index < sizeof tick_lines / sizeof tick_lines[0]; index++) CHECK(test, has_line(text, tick_lines[index]));
    CHECK_EQ_U64(test, lines_starting(text, "tick "), 26);
}

static void t_every_kind_of_the_plan_has_a_name(ctest_t *test) {
    core_str_t text = printed();
    CHECK_EQ_U64(test, lines_starting(text, "kind "), CLUB_PLAN_KINDS);
    CHECK(test, has_line(text, "kind 4 4101 http.received"));
    CHECK(test, has_line(text, "kind 4 4104 http.send"));
    CHECK(test, has_line(text, "kind 1 61440 call.request_1"));
}

static void t_a_short_buffer_is_refused(ctest_t *test) {
    char small[SHORT_BYTES];
    core_buf_t out;
    CHECK(test, core_buf_init(&out, small, sizeof small));
    CHECK(test, !phase3_plan_print(&room, &out));
}

CTEST_SUITE("phase3_plan",
            {"the_plan_gives_the_pinned_step_bounds", t_the_plan_gives_the_pinned_step_bounds},
            {"the_marks_are_the_computed_ones", t_the_marks_are_the_computed_ones},
            {"the_twenty_six_tick_bindings_are_named", t_the_twenty_six_tick_bindings_are_named},
            {"every_kind_of_the_plan_has_a_name", t_every_kind_of_the_plan_has_a_name},
            {"a_short_buffer_is_refused", t_a_short_buffer_is_refused})
