#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/supply/supply_ask/tests/supply_ask_bench.h"

static const char *reply_of(uint16_t tool, const char *arguments, bool *is_error) {
    if (supply_bench_ask(tool, arguments) != EVTEST_OK) return "(not delivered)";
    return supply_bench_reply(is_error);
}

static void t_the_module_is_pinned(ctest_t *test) {
    CHECK_EQ_STR(test, supply_ask_module.name, "supply.ask");
    CHECK_EQ_U64(test, supply_ask_module.handler_count, 1);
    CHECK_EQ_U64(test, supply_ask_module.handlers[0].kind, SUPPLY_CALL_ASKED);
    CHECK_EQ_U64(test, supply_ask_module.handlers[0].emit_count, 4);
    CHECK_EQ_U64(test, supply_ask_module.read_count, 1);
    CHECK_EQ_STR(test, supply_ask_module.reads[0].selector, "supply.book");
    CHECK_EQ_U64(test, supply_ask_module.scratch_bytes, 235520);
}

static void t_suppliers_are_listed(ctest_t *test) {
    bool is_error = true;
    CHECK(test, supply_bench_reset());
    CHECK_EQ_STR(test, reply_of(SUPPLY_TOOL_SUPPLIERS, "{}", &is_error), "No suppliers yet; add one with set_supplier.\n");
    CHECK(test, supply_bench_shelf());
    CHECK_EQ_STR(test, reply_of(SUPPLY_TOOL_SUPPLIERS, "{}", &is_error), "175000001 | First Drinks Ltd | 2 articles\n");
    CHECK(test, !is_error);
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_SUPPLIERS, "{\"x\":1}", "unknown argument: x."));
}

static void t_articles_show_the_pack_the_stock_and_the_latest_price(ctest_t *test) {
    bool is_error = true;
    CHECK(test, supply_bench_reset());
    CHECK(test, supply_bench_shelf());
    CHECK_EQ_STR(test, reply_of(SUPPLY_TOOL_ARTICLES, "{\"supplier\":\"175000001\"}", &is_error),
                 "B-07 | House gin 0.7 | pack 700 ml | stock 201 | 12.50 EUR net, VAT 20%, from 2027-01-02 (price list)\n"
                 "C-24 | Tonic crate | pack 24 pieces | stock none | no price\n");
    CHECK_EQ_STR(test, reply_of(SUPPLY_TOOL_ARTICLES, "{\"supplier\":\"175000001\",\"offset\":2}", &is_error),
                 "No articles; add them with set_article.\n");
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_ARTICLES, "{\"supplier\":\"175000002\"}",
                                 "supplier: no supplier has EIK 175000002; add it with set_supplier first."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_ARTICLES, "{\"supplier\":\"17500\"}", "supplier: give the supplier's EIK, 9 or 13 digits."));
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_ARTICLES, "{}", "supplier: required; give the supplier's EIK."));
}

static void t_a_long_article_list_is_cut_with_the_next_offset(ctest_t *test) {
    bool is_error = true;
    char code[8] = "A-000";
    const char *reply = NULL;
    CHECK(test, supply_bench_reset());
    supply_bench_supplier("175000001", "First");
    for (uint32_t index = 0; index < SUPPLY_KEEP_ARTICLES; index++) {
        code[2] = (char)('0' + index / 100u);
        code[3] = (char)('0' + index / 10u % 10u);
        code[4] = (char)('0' + index % 10u);
        supply_bench_article("175000001", code, SUPPLY_UNIT_PIECE, 6000);
    }
    CHECK(test, supply_bench_preset());
    reply = reply_of(SUPPLY_TOOL_ARTICLES, "{\"supplier\":\"175000001\"}", &is_error);
    CHECK(test, reply != NULL && strstr(reply, "More: offset ") != NULL);
    CHECK(test, reply != NULL && strlen(reply) < SUPPLY_ASK_PAGE_BYTES + 200u);
}

static void t_prices_show_the_history_or_the_latest(ctest_t *test) {
    bool is_error = true;
    CHECK(test, supply_bench_reset());
    supply_bench_supplier("175000001", "First Drinks Ltd");
    supply_bench_article("175000001", "B-07", SUPPLY_UNIT_ML, 700000);
    supply_bench_article("175000001", "C-24", SUPPLY_UNIT_PIECE, 24000);
    supply_bench_price("175000001", "B-07", BENCH_DAY, 1250);
    supply_bench_price("175000001", "B-07", BENCH_DAY + 31, 1310);
    CHECK(test, supply_bench_preset());
    CHECK_EQ_STR(test, reply_of(SUPPLY_TOOL_PRICES, "{\"supplier\":\"175000001\",\"code\":\"B-07\"}", &is_error),
                 "B-07 | House gin 0.7 | pack 700 ml\n"
                 "  13.10 EUR net, VAT 20%, from 2027-02-02 (price list)\n"
                 "  12.50 EUR net, VAT 20%, from 2027-01-02 (price list)\n");
    CHECK_EQ_STR(test, reply_of(SUPPLY_TOOL_PRICES, "{\"supplier\":\"175000001\",\"code\":\"C-24\"}", &is_error),
                 "C-24 | Tonic crate | pack 24 pieces\nNo prices yet.\n");
    CHECK_EQ_STR(test, reply_of(SUPPLY_TOOL_PRICES, "{\"supplier\":\"175000001\"}", &is_error),
                 "B-07 | House gin 0.7 | 13.10 EUR net, VAT 20%, from 2027-02-02 (price list)\n");
    CHECK(test, supply_bench_refused_is(SUPPLY_TOOL_PRICES, "{\"supplier\":\"175000001\",\"code\":\"Z\"}",
                                 "code: the supplier has no article with this code."));
}

static const char *history_of(uint32_t prices) {
    bool is_error = true;
    const char *reply = NULL;
    if (!supply_bench_reset()) return "(not reset)";
    supply_bench_supplier("175000001", "First Drinks Ltd");
    supply_bench_article("175000001", "B-07", SUPPLY_UNIT_ML, 700000);
    for (uint32_t step = 0; step < prices; step++) supply_bench_price("175000001", "B-07", BENCH_DAY + (int32_t)step, 1250);
    if (!supply_bench_preset()) return "(not preset)";
    reply = reply_of(SUPPLY_TOOL_PRICES, "{\"supplier\":\"175000001\",\"code\":\"B-07\"}", &is_error);
    return reply == NULL || is_error ? "(refused)" : reply;
}

static void t_the_history_says_how_many_prices_left(ctest_t *test) {
    const char *reply = history_of(SUPPLY_KEEP_PRICES);
    CHECK(test, strstr(reply, "from 2027-01-02 (price list)\n") != NULL && strstr(reply, "Older prices") == NULL);
    reply = history_of(SUPPLY_KEEP_PRICES + 2);
    CHECK(test, strstr(reply, "from 2027-01-04 (price list)\n  Older prices no longer kept: up to 2\n") != NULL);
}

static void t_the_report_tools_are_left_to_supply_report(ctest_t *test) {
    CHECK(test, supply_bench_reset());
    for (uint16_t tool = SUPPLY_TOOL_RESTOCK; tool <= SUPPLY_TOOL_ORDER; tool++) {
        CHECK_EQ_U64(test, supply_bench_ask(tool, "{}"), EVTEST_OK);
        CHECK_EQ_U64(test, supply_bench_outputs(), 0);
    }
    CHECK_EQ_U64(test, supply_bench_ask(SUPPLY_TOOL_PRICES, "{}"), EVTEST_OK);
    CHECK_EQ_U64(test, supply_bench_outputs(), 1);
}

static void t_a_tool_of_another_version_is_refused_at_once(ctest_t *test) {
    static const char text[] = "Refused: this tool is not in the version of the server that runs now; nothing was done.";
    static const uint16_t unknown[] = {SUPPLY_TOOLS, CALL_TOOL_MAX};
    CHECK(test, supply_bench_reset());
    for (uint32_t index = 0; index < sizeof unknown / sizeof unknown[0]; index++) {
        CHECK(test, supply_bench_refused_is(unknown[index], "{}", text));
        CHECK_EQ_U64(test, supply_bench_outputs(), 1);
    }
}

static void t_a_worker_is_refused(ctest_t *test) {
    call_request call = supply_bench_call(SUPPLY_TOOL_PRICES, 2);
    CHECK(test, supply_bench_reset());
    for (uint8_t caller = 4; caller <= 5; caller++) {
        call.ticket.caller = caller;
        CHECK_EQ_I64(test, supply_bench_send(&call, "{}", 2), EVTEST_OK);
        CHECK_EQ_U64(test, supply_bench_outputs(), 0);
    }
}

CTEST_SUITE("supply_ask_read", {"the_module_is_pinned", t_the_module_is_pinned},
            {"suppliers_are_listed", t_suppliers_are_listed},
            {"articles_show_the_pack_the_stock_and_the_latest_price", t_articles_show_the_pack_the_stock_and_the_latest_price},
            {"a_long_article_list_is_cut_with_the_next_offset", t_a_long_article_list_is_cut_with_the_next_offset},
            {"prices_show_the_history_or_the_latest", t_prices_show_the_history_or_the_latest},
            {"the_history_says_how_many_prices_left", t_the_history_says_how_many_prices_left},
            {"the_report_tools_are_left_to_supply_report", t_the_report_tools_are_left_to_supply_report},
            {"a_tool_of_another_version_is_refused_at_once", t_a_tool_of_another_version_is_refused_at_once},
            {"a_worker_is_refused", t_a_worker_is_refused})
