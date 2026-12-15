#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/invoices_ask/tests/invoices_ask_bench.h"

enum { LINE_BYTES = sizeof(invoices_line), FIXED = sizeof(invoices_submit_lines) };

static const char two_lines[] =
    "{\"invoice_id\":1,\"lines\":[{\"code\":\"K-7\",\"name\":\"Tonic 0.2\",\"quantity\":24,\"unit\":\"piece\","
    "\"net_unit_price\":1.15,\"vat_percent\":20},{\"name\":\"Ice\",\"quantity\":-2.5,\"unit\":\"kilogram\","
    "\"net_unit_price\":0.8,\"vat_percent\":9.5}]}";

static bool opened(void) {
    if (!ask_bench_start()) return false;
    ask_bench_invoices_held(1);
    return true;
}

static const invoices_line *sent_lines(uint32_t count) {
    uint16_t kind = 0;
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    invoices_submit_lines request;
    if (!ask_bench_output(0, &kind, &payload, &bytes) || kind != INVOICES_SUBMIT_LINES) return NULL;
    if (bytes != FIXED + count * LINE_BYTES) return NULL;
    memcpy(&request, payload, sizeof request);
    if (request.invoice != 1u || request.count != count) return NULL;
    return (const invoices_line *)(const void *)(payload + FIXED);
}

static void t_lines_are_sent_in_order(ctest_t *test) {
    const invoices_line *lines = NULL;
    CHECK(test, opened());
    CHECK_EQ_I64(test, invoices_ask_bench_ask(INVOICES_ASK_SUBMIT_LINES, two_lines), EVTEST_OK);
    CHECK_EQ_U64(test, invoices_ask_bench_outputs(), 1);
    lines = sent_lines(2);
    CHECK(test, lines != NULL);
    if (lines == NULL) return;
    CHECK_EQ_STR(test, lines[0].code, "K-7");
    CHECK_EQ_STR(test, lines[0].name, "Tonic 0.2");
    CHECK_EQ_I64(test, lines[0].quantity_milli, 24000);
    CHECK_EQ_U64(test, lines[0].unit, INVOICES_UNIT_PIECE);
    CHECK_EQ_I64(test, lines[0].net_unit_cents, 115);
    CHECK_EQ_U64(test, lines[0].vat_permille, 200);
    CHECK_EQ_STR(test, lines[1].code, "");
    CHECK_EQ_I64(test, lines[1].quantity_milli, -2500);
    CHECK_EQ_U64(test, lines[1].unit, INVOICES_UNIT_KILOGRAM);
    CHECK_EQ_I64(test, lines[1].net_unit_cents, 80);
    CHECK_EQ_U64(test, lines[1].vat_permille, 95);
}

static void t_an_empty_list_clears_the_lines(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_I64(test, invoices_ask_bench_ask(INVOICES_ASK_SUBMIT_LINES, "{\"invoice_id\":1,\"lines\":[]}"), EVTEST_OK);
    CHECK(test, sent_lines(0) != NULL);
}

static void t_256_lines_are_taken_and_257_are_not(ctest_t *test) {
    static char arguments[65536];
    const char *line = "{\"name\":\"n\",\"quantity\":1,\"unit\":\"pack\",\"net_unit_price\":1,\"vat_percent\":20},";
    CHECK(test, opened());
    strcpy(arguments, "{\"invoice_id\":1,\"lines\":[");
    strcat(arguments, invoices_ask_bench_repeat(line, 256));
    arguments[strlen(arguments) - 1u] = 0;
    strcat(arguments, "]}");
    CHECK_EQ_I64(test, invoices_ask_bench_ask(INVOICES_ASK_SUBMIT_LINES, arguments), EVTEST_OK);
    CHECK(test, sent_lines(256) != NULL);
    strcpy(arguments, "{\"invoice_id\":1,\"lines\":[");
    strcat(arguments, invoices_ask_bench_repeat(line, 257));
    arguments[strlen(arguments) - 1u] = 0;
    strcat(arguments, "]}");
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_SUBMIT_LINES, arguments, "lines: give a list of at most 256 lines."));
}

static bool refused_line(const char *line, const char *text) {
    static char arguments[1024];
    strcpy(arguments, "{\"invoice_id\":1,\"lines\":[{\"name\":\"a\",\"quantity\":1,\"unit\":\"piece\",\"net_unit_price\":1,"
                      "\"vat_percent\":20},");
    strcat(arguments, line);
    strcat(arguments, "]}");
    return invoices_ask_bench_refused(INVOICES_ASK_SUBMIT_LINES, arguments, text);
}

static void t_a_wrong_line_is_named_by_its_place(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, refused_line("7", "lines[1]: give an object with name, quantity, unit, net_unit_price and vat_percent."));
    CHECK(test, refused_line("{\"quantity\":1,\"unit\":\"piece\",\"net_unit_price\":1,\"vat_percent\":20}",
                             "lines[1].name: required."));
    CHECK(test, refused_line("{\"name\":\"b\",\"quantity\":1,\"unit\":\"box\",\"net_unit_price\":1,\"vat_percent\":20}",
                             "lines[1].unit: give piece, pack, litre or kilogram."));
    CHECK(test, refused_line("{\"name\":\"b\",\"quantity\":1.0005,\"unit\":\"piece\",\"net_unit_price\":1,\"vat_percent\":20}",
                             "lines[1].quantity: give a number with at most three decimals, at most 1000000 either way."));
    CHECK(test, refused_line("{\"name\":\"b\",\"quantity\":1000001,\"unit\":\"piece\",\"net_unit_price\":1,\"vat_percent\":20}",
                             "lines[1].quantity: give a number with at most three decimals, at most 1000000 either way."));
}

static void t_a_wrong_number_is_named_by_its_place(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, refused_line("{\"name\":\"b\",\"quantity\":1,\"unit\":\"piece\",\"net_unit_price\":1,\"vat_percent\":100.1}",
                             "lines[1].vat_percent: give a percent from 0 to 100 with at most one decimal."));
    CHECK(test, refused_line("{\"name\":\"b\",\"quantity\":1,\"unit\":\"piece\",\"net_unit_price\":1,\"vat_percent\":-1}",
                             "lines[1].vat_percent: give a percent from 0 to 100 with at most one decimal."));
    CHECK(test, refused_line("{\"name\":\"b\",\"quantity\":1,\"unit\":\"piece\",\"net_unit_price\":0.001,\"vat_percent\":1}",
                             "lines[1].net_unit_price: give EUR with at most two decimals, at most 1000000."));
    CHECK(test, refused_line("{\"name\":\"b\",\"colour\":1,\"quantity\":1,\"unit\":\"piece\",\"net_unit_price\":1,\"vat_percent\":1}",
                             "unknown argument: lines[1].colour."));
}

static void t_the_list_itself_is_checked(ctest_t *test) {
    CHECK(test, opened());
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_SUBMIT_LINES, "{\"invoice_id\":1}", "lines: required."));
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_SUBMIT_LINES, "{\"invoice_id\":1,\"lines\":{}}",
                                           "lines: give a list of at most 256 lines."));
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_SUBMIT_LINES, "{\"lines\":[]}", "invoice_id: required."));
}

static void t_get_lines_asks_the_view(ctest_t *test) {
    invoices_answered_lines answered = {.call = invoices_ask_bench_call(INVOICES_ASK_GET_LINES, 16), .invoice = 1,
                                        .outcome = INVOICES_OUTCOME_READ};
    ask_bench_record record = {INVOICES_ANSWERED_LINES, &answered, sizeof answered, {NULL}};
    CHECK(test, opened());
    CHECK(test, ask_bench_record_is(INVOICES_ASK_GET_LINES, "{\"invoice_id\":1}", &record));
    CHECK(test, invoices_ask_bench_refused(INVOICES_ASK_GET_LINES, "{}", "invoice_id: required."));
}

CTEST_SUITE("invoices_ask_lines", {"lines_are_sent_in_order", t_lines_are_sent_in_order},
            {"an_empty_list_clears_the_lines", t_an_empty_list_clears_the_lines},
            {"256_lines_are_taken_and_257_are_not", t_256_lines_are_taken_and_257_are_not},
            {"a_wrong_line_is_named_by_its_place", t_a_wrong_line_is_named_by_its_place},
            {"a_wrong_number_is_named_by_its_place", t_a_wrong_number_is_named_by_its_place},
            {"the_list_itself_is_checked", t_the_list_itself_is_checked},
            {"get_lines_asks_the_view", t_get_lines_asks_the_view})
