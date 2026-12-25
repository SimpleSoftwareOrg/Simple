#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/shtext/tests/shtext_kit.h"

enum {
    SORT_LINES = 20000,
    SORT_BUDGET = 1048576,
    LONG_TEXT = 40000,
    TURN_BUDGET = 1000,
    ROOM = 10,
    WHOLE = 1 << 20
};

static shtext_kit_said g_said;
static shtext_run g_run;
static char g_input[LONG_TEXT * 4];

static size_t append_number(char *into, size_t at, size_t value) {
    char digits[16];
    size_t count = 0;
    while (value != 0) {
        digits[count] = "0123456789"[value % 10u];
        value /= 10u;
        count++;
    }
    while (count != 0) {
        count--;
        into[at] = digits[count];
        at++;
    }
    into[at] = '\n';
    return at + 1u;
}

static void t_a_long_sort_lets_others_through(ctest_t *test) {
    size_t length = 0;
    for (size_t value = SORT_LINES; value != 0; value--) length = append_number(g_input, length, value);
    CHECK(test, shtext_kit_open());
    shtext_kit_run(&(shtext_kit_asked){"sort\037-n", {g_input, length}, SORT_BUDGET, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK(test, g_said.turns >= 20u && g_said.turns <= 60u);
    CHECK_EQ_U64(test, g_said.output_length, length);
    CHECK(test, memcmp(g_said.output, "1\n2\n", 4) == 0);
    CHECK(test, memcmp(g_said.output + g_said.output_length - 6u, "20000\n", 6) == 0);
}

static void t_a_turn_gives_no_more_than_its_budget(ctest_t *test) {
    core_str_t words[] = {core_str_from_cstr("sed"), core_str_from_cstr("p")};
    shtext_call call = {
        .words = words,
        .count = 2,
        .input = {g_input, LONG_TEXT},
        .tree = shtext_kit_port(),
        .memory = shtext_kit_memory(),
        .matcher = shtext_kit_matcher(),
    };
    shtext_text output = {g_said.output, SHTEXT_KIT_ROOM, 0};
    shtext_text errors = {g_said.errors, SHTEXT_KIT_ROOM, 0};
    size_t before = 0;
    shtext_answer answer = SHTEXT_MORE;
    CHECK(test, shtext_kit_open());
    memset(g_input, 'x', LONG_TEXT);
    shtext_begin(&g_run, &call);
    while (answer == SHTEXT_MORE) {
        answer = shtext_turn(&g_run, TURN_BUDGET, &output, &errors);
        CHECK(test, output.length - before <= TURN_BUDGET);
        before = output.length;
    }
    CHECK_EQ_U64(test, answer, SHTEXT_DONE);
    CHECK_EQ_U64(test, output.length, LONG_TEXT * 2u + 1u);
}

static void t_a_full_output_waits_and_loses_nothing(ctest_t *test) {
    char bytes[] = "..........#";
    core_str_t words[] = {core_str_from_cstr("tac"), core_str_from_cstr("abc")};
    shtext_call call = {
        .words = words,
        .count = 2,
        .tree = shtext_kit_port(),
        .memory = shtext_kit_memory(),
        .matcher = shtext_kit_matcher(),
    };
    shtext_text output = {bytes, ROOM, 0};
    shtext_text errors = {NULL, 0, 0};
    CHECK(test, shtext_kit_open());
    shtext_begin(&g_run, &call);
    CHECK_EQ_U64(test, shtext_turn(&g_run, WHOLE, &output, &errors), SHTEXT_DONE);
    CHECK_EQ_U64(test, output.length, 6);
    CHECK_EQ_MEM(test, bytes, 6, "c\nb\na\n", 6);
    output.most = 4;
    output.length = 0;
    shtext_begin(&g_run, &call);
    CHECK_EQ_U64(test, shtext_turn(&g_run, WHOLE, &output, &errors), SHTEXT_FULL);
    CHECK_EQ_U64(test, output.length, 4);
    CHECK_EQ_MEM(test, bytes, 4, "c\nb\n", 4);
    output.length = 0;
    CHECK_EQ_U64(test, shtext_turn(&g_run, WHOLE, &output, &errors), SHTEXT_DONE);
    CHECK_EQ_U64(test, output.length, 2);
    CHECK_EQ_MEM(test, bytes, 2, "a\n", 2);
}

static void t_rev_turns_signs_and_not_bytes(ctest_t *test) {
    CHECK(test, shtext_kit_open());
    shtext_kit_run(&(shtext_kit_asked){"rev", core_str_from_cstr("ab\320\266c\n\nx\n"), WHOLE, SHTEXT_KIT_ROOM}, &g_said);
    CHECK_EQ_U64(test, g_said.answer, SHTEXT_DONE);
    CHECK_EQ_STR(test, g_said.output, "c\320\266ba\n\nx\n");
}

CTEST_SUITE(
    "shtext_turn",
    {"a_long_sort_lets_others_through", t_a_long_sort_lets_others_through},
    {"a_turn_gives_no_more_than_its_budget", t_a_turn_gives_no_more_than_its_budget},
    {"a_full_output_waits_and_loses_nothing", t_a_full_output_waits_and_loses_nothing},
    {"rev_turns_signs_and_not_bytes", t_rev_turns_signs_and_not_bytes}
)
