#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { WITH_NIGHT = 1, WITH_LINE = 2 };

static const rows_field with_columns[] = {
    {.name = "bar_cents", .shape = WITH_NIGHT, .key = 1, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "Bar",
     .fact = "What came in at the bar so far", .with = "final"},
    {.name = "final", .shape = WITH_NIGHT, .key = 2, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 1, .label = "Closed",
     .fact = "Nothing more comes in"},
    {.name = "cents", .shape = WITH_LINE, .key = 1, .kind = ROWS_COLUMN_MONEY, .rank = 1, .class = 1, .label = "Cost",
     .fact = "What it costs, 0 when not known", .with = "known final"},
    {.name = "known", .shape = WITH_LINE, .key = 2, .kind = ROWS_COLUMN_SWITCH, .rank = 1, .class = 1, .label = "Known",
     .fact = "The amount is known"},
};
static const rows_list with_lists[] = {{.name = "lines", .shape = WITH_LINE, .parent = WITH_NIGHT}};
static const rows_table with_table = {.columns = with_columns, .lists = with_lists, .shape = WITH_NIGHT, .column_count = 4, .list_count = 1};
static const screendoc_read with_reads[] = {{.name = "shop.night", .table = &with_table}};
static const screendoc_rules with_rules = {.reads = with_reads, .read_count = 1};

static const char with_two[] = "\"one\":{\"read\":\"shop.night\"},\"two\":{\"read\":\"shop.night\"}";

static const char *with_shown(const char *sources, const char *words) {
    const screendoc_kit_shape shape = {
        .pattern = "{'id':'root','component':'Column','children':{'path':'/one/rows','componentId':'night'}},"
                   "{'id':'night','component':'Text','juiVerbatim':true,'text':{'@call':'formatString','args':{'value':"};
    const char *parts = screendoc_kit_joined(screendoc_kit_shaped(&shape, 1), screendoc_kit_joined("\"", words, "\""), "}}}");
    return screendoc_kit_judged(&with_rules, screendoc_kit_small(sources, parts), "today");
}

static const char *with_one(const char *words) {
    return with_shown("\"one\":{\"read\":\"shop.night\"}", words);
}

static void t_a_sum_stands_only_beside_its_state(ctest_t *test) {
    CHECK_EQ_STR(test, with_one("${juiMoney(value: bar_cents, currency: 'EUR')}"),
                 "source one: uses \"bar_cents\" but not the fact that says whether it is whole. Use that one in this screen too, in words or in a "
                 "condition: final\n");
    CHECK_EQ_STR(test, with_one("${juiMoney(value: bar_cents, currency: 'EUR')}${juiChoose(if: final, then: '', else: ' so far')}"), "");
    CHECK_EQ_STR(test, with_one("${juiChoose(if: final, then: 'Closed', else: 'Open')}"), "");
}

static void t_a_sum_over_a_list_brings_what_its_lines_need(ctest_t *test) {
    const char *sum = "${juiMoney(value: juiSum(values: lines, field: 'cents'), currency: 'EUR')}";
    const char *state = "${juiChoose(if: final, then: '', else: ' so far')}";
    const char *missing = "${pluralize(value: juiCount(values: lines, where: 'known', is: false), one: ', one not known', other: ', some not known')}";
    const char *said = with_one(sum);
    CHECK(test, screendoc_kit_holds(said, "source one: uses \"cents\"") && screendoc_kit_holds(said, "condition: known\n"));
    CHECK(test, screendoc_kit_holds(said, "condition: final\n"));
    said = with_one(screendoc_kit_joined(sum, state, ""));
    CHECK(test, screendoc_kit_holds(said, "condition: known\n") && !screendoc_kit_holds(said, "condition: final\n"));
    CHECK_EQ_STR(test, with_one(screendoc_kit_joined(sum, state, missing)), "");
}

static void t_what_another_source_shows_does_not_count(ctest_t *test) {
    const char *parts =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"a\",\"b\"]},"
        "{\"id\":\"a\",\"component\":\"Column\",\"children\":{\"path\":\"/one/rows\",\"componentId\":\"sum\"}},"
        "{\"id\":\"b\",\"component\":\"Column\",\"children\":{\"path\":\"/two/rows\",\"componentId\":\"state\"}},"
        "{\"id\":\"sum\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"juiMoney\",\"args\":{\"value\":{\"@path\":\"bar_cents\"},"
        "\"currency\":\"EUR\"}}},"
        "{\"id\":\"state\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"juiChoose\",\"args\":{\"if\":{\"@path\":\"final\"},"
        "\"then\":\"Closed\",\"else\":\"Open\"}}}";
    const char *said = screendoc_kit_judged(&with_rules, screendoc_kit_small(with_two, parts), "today");
    CHECK(test, screendoc_kit_holds(said, "source one: uses \"bar_cents\""));
}

CTEST_SUITE("screendoc_with", {"a_sum_stands_only_beside_its_state", t_a_sum_stands_only_beside_its_state},
            {"a_sum_over_a_list_brings_what_its_lines_need", t_a_sum_over_a_list_brings_what_its_lines_need},
            {"what_another_source_shows_does_not_count", t_what_another_source_shows_does_not_count})
