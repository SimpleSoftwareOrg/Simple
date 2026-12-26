#include <string.h>

#include "ctest/ctest.h"
#include "tools/nodelab/wirerules.h"

static wirerules rules;

static uint32_t read_text(const char *text) {
    return wirerules_read(&rules, core_str_from_cstr(text));
}

static void check_rule(ctest_t *test, wirerule rule, wiremode mode, uint32_t amount) {
    CHECK_EQ_I64(test, rule.mode, mode);
    CHECK_EQ_U64(test, rule.amount, amount);
}

static void t_a_rule_names_its_node_way_and_amount(ctest_t *test) {
    CHECK_EQ_U64(test, read_text("2 into hold\n3 from late 300\n254 both break 1000000000\n"), 0);
    check_rule(test, rules.table[2][WIRE_INTO], WIRE_HOLD, 0);
    check_rule(test, rules.table[2][WIRE_FROM], WIRE_NONE, 0);
    check_rule(test, rules.table[3][WIRE_INTO], WIRE_NONE, 0);
    check_rule(test, rules.table[3][WIRE_FROM], WIRE_LATE, 300);
    check_rule(test, rules.table[254][WIRE_INTO], WIRE_BREAK, 1000000000);
    check_rule(test, rules.table[254][WIRE_FROM], WIRE_BREAK, 1000000000);
    CHECK_EQ_U64(test, read_text(""), 0);
    check_rule(test, rules.table[2][WIRE_INTO], WIRE_NONE, 0);
}

static void t_a_bad_rule_is_named_with_its_line(ctest_t *test) {
    static const char *const bad[] = {
        "x into hold\n", "0 into hold\n", "255 into hold\n", "4294967298 into hold\n", "3 onto hold\n", "3 into\n", "3 into held\n",
        "3 into hold 5\n", "3 into hold \n", "3 into late\n", "3 into late 0\n", "3 into late x\n", "3 into break 1000000001\n",
        "3 into late 5 \n", "3  into hold\n", " 3 into hold\n", "3 into none\n", "\n", "3 into hold", "2 from late 5\n", "3 into hold\r\n"};
    static char text[64];
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        strcpy(text, "2 into hold\n");
        strcat(text, bad[index]);
        CHECK_EQ_U64(test, read_text(text), 2);
        CHECK_EQ_U64(test, read_text(bad[index]), index == 19 ? 0 : 1);
    }
}

CTEST_SUITE("wirerules",
            {"a_rule_names_its_node_way_and_amount", t_a_rule_names_its_node_way_and_amount},
            {"a_bad_rule_is_named_with_its_line", t_a_bad_rule_is_named_with_its_line})
