#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/mod/mcpserve/tests/mcpserve_bench.h"
#include "lib/view/caller/caller.h"

static const char list_body[] = "{\"jsonrpc\":\"2.0\",\"id\":8,\"method\":\"tools/list\"}";
static const char ping_body[] = "{\"jsonrpc\":\"2.0\",\"id\":5,\"method\":\"tools/call\",\"params\":{\"name\":\"kiosk\","
                                "\"arguments\":{\"action\":\"ping\"}}}";
static const char show_body[] = "{\"jsonrpc\":\"2.0\",\"id\":6,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                                "\"arguments\":{\"action\":\"show\"}}}";
static const char member_email[] = "member@example.test";
static const menu_oracle_mode admitted = {MENU_ORACLE_ADMIT, {0}, NULL};
static char shorter[BENCH_ANSWER_ROOM];
static char filtered[BENCH_ANSWER_ROOM];

static void know(ctest_t *test, uint16_t actions) {
    declare_table front = {.action_count = actions};
    CHECK(test, bench_front(&front));
    CHECK_EQ_I64(test, bench_known(0, 41, member_email), EVTEST_OK);
}

static void ask(ctest_t *test, uint64_t conn, const char *body) {
    bench_http http = mcpserve_bench_call(conn, member_email, body);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
}

static void check_not_run(ctest_t *test, uint64_t conn, const char *body, const char *says) {
    ask(test, conn, body);
    CHECK(test, mcpserve_bench_answer_has(conn, says));
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING), 0);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_REQUEST_1) + mcpserve_bench_count(BENCH_REQUEST_2), 0);
}

static void t_an_action_past_the_count_is_not_listed_and_not_run(ctest_t *test) {
    CHECK(test, mcpserve_bench_open());
    know(test, MENU_TALLY_SHOW);
    ask(test, 31, list_body);
    CHECK(test, mcpserve_bench_answer_has(31, "tally"));
    CHECK(test, !mcpserve_bench_answer_has(31, "tally_show"));
    CHECK(test, !mcpserve_bench_answer_has(31, "kiosk"));
    check_not_run(test, 32, show_body, "action: give one of add.");
    check_not_run(test, 33, ping_body, "Unknown tool");
}

static void t_the_list_is_the_one_of_a_log_without_them(ctest_t *test) {
    uint32_t bytes = 0;
    CHECK(test, mcpserve_bench_open());
    for (uint16_t slot = MENU_KIOSK_PING; slot < MENU_ACTIONS; slot++) mcpserve_bench_table()->menu.actions[slot].accepted = 0;
    CHECK(test, bench_open_with(mcpserve_bench_table()));
    know(test, MENU_KIOSK_PING);
    ask(test, 34, list_body);
    bytes = mcpserve_bench_answer(34, shorter, sizeof shorter);
    CHECK(test, bytes > 0u);
    CHECK(test, mcpserve_bench_open());
    know(test, MENU_KIOSK_PING);
    ask(test, 34, list_body);
    CHECK_EQ_U64(test, mcpserve_bench_answer(34, filtered, sizeof filtered), bytes);
    CHECK_EQ_MEM(test, filtered, bytes, shorter, bytes);
}

static void t_a_build_that_knows_them_all_changes_nothing(ctest_t *test) {
    bench_http list = mcpserve_bench_call(35, member_email, list_body);
    CHECK(test, mcpserve_bench_open());
    know(test, MENU_ACTIONS);
    ask(test, 35, list_body);
    CHECK(test, bench_same_answer(35, &list, &admitted));
    CHECK(test, mcpserve_bench_answer_has(35, "tally_show"));
    CHECK(test, mcpserve_bench_answer_has(35, "ping"));
}

static void t_a_row_without_a_name_is_not_listed_and_not_run(ctest_t *test) {
    static const menu_action_row retired = {"", "", ""};
    CHECK(test, mcpserve_bench_open());
    menu_action(mcpserve_bench_table(), MENU_TALLY_SHOW, &retired);
    mcpserve_bench_table()->menu.action_count--;
    CHECK(test, bench_open_with(mcpserve_bench_table()));
    know(test, MENU_ACTIONS);
    ask(test, 36, list_body);
    CHECK(test, mcpserve_bench_answer_has(36, "ping"));
    CHECK(test, !mcpserve_bench_answer_has(36, "tally_show"));
    check_not_run(test, 37, show_body, "action: give one of add.");
    check_not_run(test, 38, "{\"jsonrpc\":\"2.0\",\"id\":6,\"method\":\"tools/call\",\"params\":{\"name\":\"tally\","
                            "\"arguments\":{\"action\":\"\"}}}", "action: give one of add.");
}

static void t_a_waiting_call_still_gets_its_own_answer(ctest_t *test) {
    menu_oracle_mode refused = {MENU_ORACLE_REFUSE, {0}, caller_refusal_text(CALLER_FULL)};
    bench_http http = mcpserve_bench_call(39, "newcomer@example.test", ping_body);
    declare_table front = {.action_count = MENU_TALLY_SHOW};
    CHECK(test, mcpserve_bench_open());
    know(test, MENU_ACTIONS);
    CHECK_EQ_I64(test, bench_step_http(&http), EVTEST_OK);
    CHECK_EQ_U64(test, mcpserve_bench_count(BENCH_PENDING), 1);
    CHECK(test, bench_front(&front));
    CHECK_EQ_I64(test, bench_caller_refused(39, CALLER_FULL, "newcomer@example.test"), EVTEST_OK);
    CHECK(test, bench_same_answer(39, &http, &refused));
}

CTEST_SUITE("mcpserve_newer",
            {"an_action_past_the_count_is_not_listed_and_not_run", t_an_action_past_the_count_is_not_listed_and_not_run},
            {"the_list_is_the_one_of_a_log_without_them", t_the_list_is_the_one_of_a_log_without_them},
            {"a_build_that_knows_them_all_changes_nothing", t_a_build_that_knows_them_all_changes_nothing},
            {"a_row_without_a_name_is_not_listed_and_not_run", t_a_row_without_a_name_is_not_listed_and_not_run},
            {"a_waiting_call_still_gets_its_own_answer", t_a_waiting_call_still_gets_its_own_answer})
