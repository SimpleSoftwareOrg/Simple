#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/lake/usage/report/tests/report_kit.h"

static const char prices[] = "model-a\t2023-01-01\t0\t3000000\t300000\t3750000\t6000000\t15000000\tinvented\n"
                             "model-f\t2023-01-01\t0\t0\t0\t0\t0\t0\tinvented\n";

static const char answers[] =
    "msg_1\tclaude\t1700000000000\trecord\t\ts-1\t\t\tmodel-a\t1000\t2000\t100\t10\t200\t50\n"
    "msg_2\tclaude\t1700000001000\trecord\t\ts-1\tagent-7\treader\tmodel-a\t1\t0\t0\t0\t0\t0\n"
    "msg_3\tclaude\t1700006399999\trecord\t\ts-2\t\t\tmodel-b\t10\t20\t30\t40\t50\t60\n"
    "msg_4\tclaude\t1700006400000\trecord\tcedar\ts-1\t\t\tmodel-b\t5\t\t\t\t7\t\n"
    "msg_5\topencode\t1700006400001\trecord\t\ts-3\t\t\tmodel-a\t0\t0\t0\t0\t1\t0\n";

static const char owners[] = "s-1\tamber\tapp\ns-2\tbirch\tpin\n";

static const char expected[] =
    "day\t2023-11-14\t3\t1011\t2020\t130\t50\t250\t110\t7788\t210\t0\n"
    "day\t2023-11-15\t2\t5\t0\t0\t0\t8\t0\t15\t12\t1\n"
    "model\tmodel-a\t3\t1001\t2000\t100\t10\t201\t50\t7803\t0\t0\n"
    "model\tmodel-b\t2\t15\t20\t30\t40\t57\t60\t\t222\t1\n"
    "account\tamber\t2\t1001\t2000\t100\t10\t200\t50\t7788\t0\t0\n"
    "account\tbirch\t1\t10\t20\t30\t40\t50\t60\t\t210\t0\n"
    "account\tcedar\t1\t5\t\t\t\t7\t\t\t12\t1\n"
    "account\t(no account)\t1\t0\t0\t0\t0\t1\t0\t15\t0\t0\n"
    "session\ts-1\t3\t1006\t2000\t100\t10\t207\t50\t7788\t12\t1\n"
    "session\ts-2\t1\t10\t20\t30\t40\t50\t60\t\t210\t0\n"
    "session\ts-3\t1\t0\t0\t0\t0\t1\t0\t15\t0\t0\n"
    "agent\t(no agent)\t4\t1015\t2020\t130\t50\t258\t110\t7800\t222\t1\n"
    "agent\tagent-7\t1\t1\t0\t0\t0\t0\t0\t3\t0\t0\n"
    "agent_type\t(no agent type)\t4\t1015\t2020\t130\t50\t258\t110\t7800\t222\t1\n"
    "agent_type\treader\t1\t1\t0\t0\t0\t0\t0\t3\t0\t0\n";

static void t_a_table_made_by_hand_gives_the_exact_report(ctest_t *test) {
    CHECK(test, report_kit_start(prices) && report_kit_put("answers.tsv", answers) && report_kit_put("owners.tsv", owners));
    CHECK_EQ_U64(test, usage_report_run(report_kit_now()), USAGE_REPORT_OK);
    CHECK_EQ_STR(test, report_kit_table(), expected);
    CHECK_EQ_U64(test, usage_report_run(report_kit_now()), USAGE_REPORT_OK);
    CHECK_EQ_STR(test, report_kit_table(), expected);
}

static void add_total(usage_group *total, const usage_group *group) {
    uint32_t kind;
    for (kind = 0; kind < USAGE_KINDS; kind++) total->tokens[kind] += group->tokens[kind];
    total->answers += group->answers;
    total->millionths += group->millionths;
    total->unpriced_tokens += group->unpriced_tokens;
    total->partial += group->partial;
}

static void t_every_dimension_sums_to_the_same_total(ctest_t *test) {
    static usage_group totals[USAGE_DIMENSIONS];
    const usage_report *report = report_kit_now();
    uint32_t index;
    memset(totals, 0, sizeof totals);
    CHECK(test, report_kit_start(prices) && report_kit_put("answers.tsv", answers) && report_kit_put("owners.tsv", owners));
    CHECK_EQ_U64(test, usage_report_run(report_kit_now()), USAGE_REPORT_OK);
    for (index = 0; index < report->count; index++) add_total(&totals[report->groups[index].dimension], &report->groups[index]);
    CHECK_EQ_U64(test, totals[0].answers, 5);
    for (index = 1; index < USAGE_DIMENSIONS; index++) CHECK(test, memcmp(&totals[index], &totals[0], sizeof totals[0]) == 0);
}

static void t_a_model_without_a_price_is_not_free(ctest_t *test) {
    static const char some[] = "msg_1\tclaude\t1700000000000\trecord\ta\ts\t\t\tmodel-f\t5\t0\t0\t0\t0\t0\n"
                               "msg_2\tclaude\t1700000000000\trecord\tb\ts\t\t\tmodel-x\t6\t0\t0\t0\t0\t0\n"
                               "msg_3\tclaude\t1700000000000\trecord\tc\ts\t\t\tmodel-x\t0\t0\t0\t0\t0\t0\n";
    CHECK(test, report_kit_start(prices) && report_kit_put("answers.tsv", some));
    CHECK_EQ_U64(test, usage_report_run(report_kit_now()), USAGE_REPORT_OK);
    CHECK(test, strstr(report_kit_table(), "day\t2023-11-14\t3\t11\t0\t0\t0\t0\t0\t0\t6\t0\n") != NULL);
    CHECK(test, strstr(report_kit_table(), "account\ta\t1\t5\t0\t0\t0\t0\t0\t0\t0\t0\n") != NULL);
    CHECK(test, strstr(report_kit_table(), "account\tb\t1\t6\t0\t0\t0\t0\t0\t\t6\t0\n") != NULL);
}

static void t_the_price_is_divided_only_at_the_end(ctest_t *test) {
    static const char cheap[] = "model-c\t2023-01-01\t0\t400000\t0\t0\t0\t0\tinvented\n";
    static const char some[] = "msg_1\tclaude\t1700000000000\trecord\t\ts-1\t\t\tmodel-c\t1\t0\t0\t0\t0\t0\n"
                               "msg_2\tclaude\t1700000000000\trecord\t\ts-2\t\t\tmodel-c\t2\t0\t0\t0\t0\t0\n";
    CHECK(test, report_kit_start(cheap) && report_kit_put("answers.tsv", some));
    CHECK_EQ_U64(test, usage_report_run(report_kit_now()), USAGE_REPORT_OK);
    CHECK(test, strstr(report_kit_table(), "day\t2023-11-14\t2\t3\t0\t0\t0\t0\t0\t1\t0\t0\n") != NULL);
    CHECK(test, strstr(report_kit_table(), "session\ts-1\t1\t1\t0\t0\t0\t0\t0\t0\t0\t0\n") != NULL);
}

static void t_the_same_word_in_two_dimensions_is_two_groups(ctest_t *test) {
    static const char some[] = "msg_1\tclaude\t9000000000000000\trecord\tsame\tsame\tsame\tsame\tsame\t1\t0\t0\t0\t0\t0\n";
    CHECK(test, report_kit_start("") && report_kit_put("answers.tsv", some));
    CHECK_EQ_U64(test, usage_report_run(report_kit_now()), USAGE_REPORT_OK);
    CHECK_EQ_U64(test, report_kit_now()->count, USAGE_DIMENSIONS);
    CHECK(test, strstr(report_kit_table(), "day\t(no day)\t1\t1\t") != NULL);
    CHECK(test, strstr(report_kit_table(), "agent_type\tsame\t1\t1\t") != NULL);
}

CTEST_SUITE("usage_report", {"a_table_made_by_hand_gives_the_exact_report", t_a_table_made_by_hand_gives_the_exact_report},
            {"every_dimension_sums_to_the_same_total", t_every_dimension_sums_to_the_same_total},
            {"a_model_without_a_price_is_not_free", t_a_model_without_a_price_is_not_free},
            {"the_price_is_divided_only_at_the_end", t_the_price_is_divided_only_at_the_end},
            {"the_same_word_in_two_dimensions_is_two_groups", t_the_same_word_in_two_dimensions_is_two_groups})
