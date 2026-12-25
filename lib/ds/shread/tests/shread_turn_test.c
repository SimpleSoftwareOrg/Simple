#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shread/tests/shread_kit.h"

enum { LONG_TEXT = 40000, BUDGET = 1000, ROOM = 10, WHOLE = 1 << 20 };

static shread_kit_said g_said;
static shread_run g_run;
static char g_long[LONG_TEXT];

static void ask_long(const char *words, size_t budget) {
    shread_kit_asked asked = {words, {g_long, sizeof g_long}, false, budget, SHREAD_KIT_ROOM};
    shread_kit_run(&asked, &g_said);
}

static void t_a_long_text_is_read_in_pieces(ctest_t *test) {
    static const char *const lines[] = {"cat", "cat|-n", "nl", "wc", "head|-n|3", "tail|-n|3", "tail|-n|+3", "head|-n|-3"};
    CHECK(test, shread_kit_open());
    memset(g_long, 'x', sizeof g_long);
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        ask_long(lines[index], BUDGET);
        CHECK_EQ_U64(test, g_said.answer, SHREAD_DONE);
        CHECK_EQ_STR(test, g_said.turns >= LONG_TEXT / BUDGET ? lines[index] : "too few turns", lines[index]);
        CHECK(test, g_said.turns <= 3 * LONG_TEXT / BUDGET);
        ask_long(lines[index], WHOLE);
        CHECK_EQ_U64(test, g_said.turns, 1);
    }
}

static void t_a_turn_gives_no_more_than_its_budget(ctest_t *test) {
    core_str_t words[] = {core_str_from_cstr("cat")};
    shread_call call = {.words = words, .count = 1, .input = {g_long, sizeof g_long}, .tree = shread_kit_port()};
    shread_text output = {g_said.output, SHREAD_KIT_ROOM, 0};
    shread_text errors = {g_said.errors, SHREAD_KIT_ROOM, 0};
    size_t before = 0;
    shread_answer answer = SHREAD_MORE;
    CHECK(test, shread_kit_open());
    memset(g_long, 'x', sizeof g_long);
    shread_begin(&g_run, &call);
    while (answer == SHREAD_MORE) {
        answer = shread_turn(&g_run, BUDGET, &output, &errors);
        CHECK(test, output.length - before <= BUDGET);
        before = output.length;
    }
    CHECK_EQ_U64(test, answer, SHREAD_DONE);
    CHECK_EQ_U64(test, output.length, LONG_TEXT);
}

static void t_a_full_output_waits_and_loses_nothing(ctest_t *test) {
    char bytes[] = "..........#";
    core_str_t words[] = {core_str_from_cstr("cat"), core_str_from_cstr("a.txt")};
    shread_call call = {.words = words, .count = 2, .tree = shread_kit_port()};
    shread_text output = {bytes, ROOM, 0};
    shread_text errors = {NULL, 0, 0};
    CHECK(test, shread_kit_open());
    shread_begin(&g_run, &call);
    CHECK_EQ_U64(test, shread_turn(&g_run, WHOLE, &output, &errors), SHREAD_FULL);
    CHECK_EQ_STR(test, bytes, "one\ntwo\nth#");
    CHECK_EQ_U64(test, shread_turn(&g_run, WHOLE, &output, &errors), SHREAD_FULL);
    CHECK_EQ_U64(test, output.length, ROOM);
    output.length = 0;
    CHECK_EQ_U64(test, shread_turn(&g_run, WHOLE, &output, &errors), SHREAD_DONE);
    CHECK_EQ_U64(test, output.length, 4);
    CHECK_EQ_MEM(test, bytes, 4, "ree\n", 4);
}

static void t_a_message_waits_for_room_too(ctest_t *test) {
    static char bytes[64];
    core_str_t words[] = {core_str_from_cstr("cat"), core_str_from_cstr("nope")};
    shread_call call = {.words = words, .count = 2, .tree = shread_kit_port()};
    shread_text output = {bytes, sizeof bytes, 0};
    shread_text errors = {NULL, 0, 0};
    CHECK(test, shread_kit_open());
    shread_begin(&g_run, &call);
    CHECK_EQ_U64(test, shread_turn(&g_run, WHOLE, &output, &errors), SHREAD_FULL);
    CHECK_EQ_U64(test, output.length, 0);
    errors = output;
    CHECK_EQ_U64(test, shread_turn(&g_run, WHOLE, &output, &errors), SHREAD_DONE);
    CHECK_EQ_STR(test, bytes, "cat: nope: No such file or directory\n");
}

static void t_an_empty_budget_goes_on_all_the_same(ctest_t *test) {
    shread_kit_asked asked = {"ls|-la|lib", {NULL, 0}, false, 0, SHREAD_KIT_ROOM};
    CHECK(test, shread_kit_open());
    shread_kit_run(&asked, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHREAD_DONE);
    CHECK(test, g_said.turns > g_said.output_length);
}

CTEST_SUITE("shread_turn", {"a_long_text_is_read_in_pieces", t_a_long_text_is_read_in_pieces},
            {"a_turn_gives_no_more_than_its_budget", t_a_turn_gives_no_more_than_its_budget},
            {"a_full_output_waits_and_loses_nothing", t_a_full_output_waits_and_loses_nothing},
            {"a_message_waits_for_room_too", t_a_message_waits_for_room_too},
            {"an_empty_budget_goes_on_all_the_same", t_an_empty_budget_goes_on_all_the_same})
