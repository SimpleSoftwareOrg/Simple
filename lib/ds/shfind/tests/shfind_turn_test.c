#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shfind/tests/shfind_kit.h"

enum { LONG_TEXT = 10 * 1024 * 1024, LINE = 64, SOME_TEXT = 40000, BUDGET = 1000, ROOM = 10, BYTES = 256, SOME_LINES = 40, SHORT_LINE = 100 };
enum { PARTS = 4000, PART = 10 };

static shfind_kit_said g_said;
static shfind_run g_long_run;
static shfind_run g_short_run;
static linematch_memory g_memory;
static char g_long[LONG_TEXT];

static void fill_lines(void) {
    memset(g_long, 'x', sizeof g_long);
    for (size_t end = LINE; end <= sizeof g_long; end += LINE) g_long[end - 1] = '\n';
}

static void t_a_long_search_lets_others_through(ctest_t *test) {
    static char long_bytes[BYTES];
    static char short_bytes[BYTES];
    static core_str_t words[SHFIND_KIT_WORDS];
    static core_str_t others[SHFIND_KIT_WORDS];
    shfind_call call = {0};
    shfind_call other = {0};
    shfind_text output = {long_bytes, sizeof long_bytes, 0};
    shfind_text answer = {short_bytes, sizeof short_bytes, 0};
    shfind_text errors = {NULL, 0, 0};
    CHECK(test, shfind_kit_open());
    shfind_kit_split("grep~-n~needle", words, &call);
    shfind_kit_split("grep~-c~c.*t~main.c", others, &other);
    call.input = (core_str_t){g_long, sizeof g_long};
    call.has_input = true;
    fill_lines();
    memcpy(g_long + sizeof g_long - LINE, "needle", 6);
    shfind_begin(&g_long_run, &call);
    CHECK_EQ_U64(test, shfind_turn(&g_long_run, SHFIND_PIECE, &output, &errors), SHFIND_MORE);
    shfind_begin(&g_short_run, &other);
    CHECK_EQ_U64(test, shfind_turn(&g_short_run, SHFIND_PIECE, &answer, &errors), SHFIND_DONE);
    CHECK_EQ_MEM(test, answer.bytes, answer.length, "5\n", 2);
    CHECK_EQ_U64(test, output.length, 0);
    size_t turns = 1;
    while (shfind_turn(&g_long_run, SHFIND_PIECE, &output, &errors) == SHFIND_MORE) turns++;
    CHECK(test, turns >= 2 * (LONG_TEXT / SHFIND_PIECE));
    CHECK_EQ_MEM(test, output.bytes, 14, "163840:needlex", 14);
}

static void t_every_kind_of_search_comes_in_pieces(ctest_t *test) {
    static const char *const lines[] = {"grep~needle", "grep~-c~-v~needle", "grep~-i~needle", "grep~-c~x$", "grep~-e~needle~-e~pin", "rg~needle",
        "grep~-x~y", "grep~-w~needle"};
    CHECK(test, shfind_kit_open());
    fill_lines();
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        shfind_kit_asked asked = {lines[index], {g_long, SOME_TEXT}, true, BUDGET, SHFIND_KIT_ROOM};
        shfind_kit_run(&asked, &g_said);
        CHECK_EQ_U64(test, g_said.answer, SHFIND_DONE);
        CHECK_EQ_STR(test, g_said.turns >= 2 * SOME_TEXT / BUDGET ? lines[index] : "too few turns", lines[index]);
        asked.budget = SHFIND_KIT_WHOLE;
        shfind_kit_run(&asked, &g_said);
        CHECK_EQ_U64(test, g_said.turns, 1);
    }
}

static void t_no_way_is_passed_over_between_two_pieces(ctest_t *test) {
    static const char *const lines[] = {"grep~-c~-e~one~-e~two", "grep~-c~-v~-e~one~-e~two"};
    static const char *const counts[] = {"4\n", "36\n"};
    CHECK(test, shfind_kit_open());
    memset(g_long, '.', SOME_LINES * SHORT_LINE);
    for (size_t line = 0; line < SOME_LINES; line++) {
        g_long[(line + 1u) * SHORT_LINE - 1u] = '\n';
        if (line % 10u == 9) memcpy(g_long + line * SHORT_LINE, line == 29 ? "two" : "one", 3);
    }
    for (size_t budget = 1; budget < SOME_LINES * SHORT_LINE * 2; budget++) {
        for (size_t index = 0; index < 2; index++) {
            shfind_kit_asked asked = {lines[index], {g_long, SOME_LINES * SHORT_LINE}, true, budget, SHFIND_KIT_ROOM};
            shfind_kit_run(&asked, &g_said);
            CHECK_EQ_STR(test, g_said.output, counts[index]);
        }
    }
}

static void t_a_heavy_pattern_pays_for_its_steps(ctest_t *test) {
    shfind_kit_asked asked = {"grep~-c~-E~(x|xx|xxx|xxxx)*y", {g_long, SOME_TEXT}, true, SOME_TEXT, SHFIND_KIT_ROOM};
    CHECK(test, shfind_kit_open());
    memset(g_long, 'x', sizeof g_long);
    for (size_t end = LINE; end <= SOME_TEXT; end += LINE) g_long[end - 1] = end % (4 * LINE) == 0 ? 'y' : '\n';
    shfind_kit_run(&asked, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_DONE);
    CHECK(test, g_said.turns >= LINE / 4);
}

static void t_the_end_of_a_long_line_is_looked_for_once(ctest_t *test) {
    core_str_t words[] = {core_str_from_cstr("grep"), core_str_from_cstr("-c"), core_str_from_cstr("abc")};
    shfind_call call = {
        .words = words, .count = 3, .input = {g_long, SOME_TEXT - SHFIND_STEP}, .tree = shfind_kit_port(), .memory = &g_memory, .has_input = true
    };
    shfind_text output = {g_said.output, SHFIND_KIT_ROOM, 0};
    shfind_text errors = {NULL, 0, 0};
    CHECK(test, shfind_kit_open());
    memset(g_long, 'y', SOME_TEXT);
    for (size_t line = 0; line < BUDGET / PART; line++) memcpy(g_long + line * PART, "abc defgh\n", PART);
    shfind_begin(&g_long_run, &call);
    for (size_t turns = 0; turns < BUDGET && g_long_run.file.searched == 0; turns++)
        CHECK_EQ_U64(test, shfind_turn(&g_long_run, BUDGET, &output, &errors), SHFIND_MORE);
    CHECK_EQ_U64(test, g_long_run.file.searched, PART);
    CHECK_EQ_U64(test, shfind_turn(&g_long_run, BUDGET, &output, &errors), SHFIND_MORE);
    CHECK(test, g_long_run.file.searched > BUDGET / 10);
    while (shfind_turn(&g_long_run, BUDGET, &output, &errors) == SHFIND_MORE) {}
    CHECK_EQ_MEM(test, output.bytes, output.length, "100\n", 4);
}

static void t_a_long_line_is_judged_once_for_all_its_parts(ctest_t *test) {
    core_str_t words[] = {core_str_from_cstr("grep"), core_str_from_cstr("-ow"), core_str_from_cstr("count")};
    shfind_call call = {
        .words = words, .count = 3, .input = {g_long, PARTS * PART}, .tree = shfind_kit_port(), .memory = &g_memory, .has_input = true
    };
    shfind_text output = {g_said.output, SHFIND_KIT_ROOM, 0};
    shfind_text errors = {NULL, 0, 0};
    shfind_answer answer = SHFIND_MORE;
    CHECK(test, shfind_kit_open());
    for (size_t part = 0; part < PARTS; part++) memcpy(g_long + part * PART, "count (x) ", PART);
    shfind_begin(&g_long_run, &call);
    for (size_t turns = 0; turns < BUDGET && output.length == 0; turns++)
        CHECK_EQ_U64(test, shfind_turn(&g_long_run, BUDGET, &output, &errors), SHFIND_MORE);
    g_long[PARTS / 2 * PART - 1] = '\n';
    memcpy(g_long + (PARTS - 1) * PART + 5, "\342\200\224", 3);
    while (answer == SHFIND_MORE) answer = shfind_turn(&g_long_run, BUDGET, &output, &errors);
    CHECK_EQ_U64(test, answer, SHFIND_DONE);
    CHECK_EQ_U64(test, output.length, (PARTS - 1) * 6);
}

static void t_line_numbers_are_counted_in_pieces(ctest_t *test) {
    shfind_kit_asked asked = {"grep~-n~needle", {g_long, SOME_TEXT}, true, BUDGET, SHFIND_KIT_ROOM};
    CHECK(test, shfind_kit_open());
    fill_lines();
    memcpy(g_long + SOME_TEXT - LINE, "needle", 6);
    shfind_kit_run(&asked, &g_said);
    CHECK_EQ_MEM(test, g_said.output, 10, "625:needle", 10);
    CHECK(test, g_said.turns >= 3 * SOME_TEXT / BUDGET);
}

static void t_a_turn_gives_no_more_than_its_budget(ctest_t *test) {
    core_str_t words[] = {core_str_from_cstr("grep"), core_str_from_cstr("x")};
    shfind_call call = {
        .words = words, .count = 2, .input = {g_long, SOME_TEXT}, .tree = shfind_kit_port(), .memory = &g_memory, .has_input = true
    };
    shfind_text output = {g_said.output, SHFIND_KIT_ROOM, 0};
    shfind_text errors = {g_said.errors, SHFIND_KIT_ROOM, 0};
    size_t before = 0;
    shfind_answer answer = SHFIND_MORE;
    CHECK(test, shfind_kit_open());
    fill_lines();
    shfind_begin(&g_long_run, &call);
    while (answer == SHFIND_MORE) {
        answer = shfind_turn(&g_long_run, BUDGET, &output, &errors);
        CHECK(test, output.length - before <= BUDGET);
        before = output.length;
    }
    CHECK_EQ_U64(test, answer, SHFIND_DONE);
    CHECK_EQ_U64(test, output.length, SOME_TEXT);
}

static void t_a_full_output_waits_and_loses_nothing(ctest_t *test) {
    char bytes[] = "..........#";
    core_str_t words[] = {core_str_from_cstr("grep"), core_str_from_cstr("int"), core_str_from_cstr("lib-a/one.c")};
    shfind_call call = {.words = words, .count = 3, .tree = shfind_kit_port(), .memory = &g_memory};
    shfind_text output = {bytes, ROOM, 0};
    shfind_text errors = {NULL, 0, 0};
    CHECK(test, shfind_kit_open());
    shfind_begin(&g_long_run, &call);
    CHECK_EQ_U64(test, shfind_turn(&g_long_run, SHFIND_PIECE, &output, &errors), SHFIND_FULL);
    CHECK_EQ_STR(test, bytes, "int one;\ni#");
    CHECK_EQ_U64(test, shfind_turn(&g_long_run, SHFIND_PIECE, &output, &errors), SHFIND_FULL);
    CHECK_EQ_U64(test, output.length, ROOM);
    output.length = 0;
    CHECK_EQ_U64(test, shfind_turn(&g_long_run, SHFIND_PIECE, &output, &errors), SHFIND_DONE);
    CHECK_EQ_STR(test, bytes, "nt count;\n#");
}

static void t_an_empty_budget_goes_on_all_the_same(ctest_t *test) {
    shfind_kit_asked asked = {"grep~-rn~count~lib", {0}, false, 0, SHFIND_KIT_ROOM};
    CHECK(test, shfind_kit_open());
    shfind_kit_run(&asked, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHFIND_DONE);
    CHECK(test, g_said.turns > g_said.output_length);
}

CTEST_SUITE("shfind_turn", {"a_long_search_lets_others_through", t_a_long_search_lets_others_through},
    {"every_kind_of_search_comes_in_pieces", t_every_kind_of_search_comes_in_pieces},
    {"no_way_is_passed_over_between_two_pieces", t_no_way_is_passed_over_between_two_pieces},
    {"a_heavy_pattern_pays_for_its_steps", t_a_heavy_pattern_pays_for_its_steps},
    {"the_end_of_a_long_line_is_looked_for_once", t_the_end_of_a_long_line_is_looked_for_once},
    {"a_long_line_is_judged_once_for_all_its_parts", t_a_long_line_is_judged_once_for_all_its_parts},
    {"line_numbers_are_counted_in_pieces", t_line_numbers_are_counted_in_pieces},
    {"a_turn_gives_no_more_than_its_budget", t_a_turn_gives_no_more_than_its_budget},
    {"a_full_output_waits_and_loses_nothing", t_a_full_output_waits_and_loses_nothing},
    {"an_empty_budget_goes_on_all_the_same", t_an_empty_budget_goes_on_all_the_same})
