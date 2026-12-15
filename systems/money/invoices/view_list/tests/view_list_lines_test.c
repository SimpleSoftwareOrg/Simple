#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/invoices/view_list/tests/view_list_bench.h"

enum { SET_BYTES = sizeof(invoices_lines_set), LINE_BYTES = sizeof(invoices_line), MAY_1 = 20939 };

static unsigned char payload[SET_BYTES + INVOICES_LINES_PART_MAX * LINE_BYTES];
static char shown[ROWS_TEXT_MAX + 1];

static invoices_line line_of(const char *code, const char *name, int64_t quantity_milli, int32_t cents) {
    invoices_line line = {.quantity_milli = quantity_milli, .net_unit_cents = cents, .vat_permille = 200,
                          .unit = INVOICES_UNIT_PIECE};
    memcpy(line.code, code, strlen(code));
    memcpy(line.name, name, strlen(name));
    return line;
}

typedef struct part_place {
    uint32_t invoice;
    uint8_t part;
    uint8_t parts;
    uint8_t reserved[2];
} part_place;

static void keep(part_place place, const invoices_line *lines, uint8_t count) {
    const ev_fold *fold = &lines_book_module.selectors[0].folds[0];
    invoices_lines_set event = {.invoice = place.invoice, .part = place.part, .parts = place.parts, .count = count,
                                .issued = MAY_1};
    ev_head head = {.len = SET_BYTES + (uint32_t)count * LINE_BYTES, .kind = fold->kind, .seq = 1};
    memcpy(event.eik, "175000001", 9);
    memcpy(payload, &event, sizeof event);
    if (count > 0u) memcpy(payload + SET_BYTES, lines, (size_t)count * LINE_BYTES);
    fold->fold(vlb_lines_book(), &head, payload);
}

static invoices_answered_lines answer(uint16_t tool, uint8_t outcome, uint32_t invoice) {
    invoices_answered_lines answered = {.call = vlb_answered(tool, outcome).call, .invoice = invoice, .outcome = outcome};
    answered.call.ticket.tool = tool;
    return answered;
}

static const char *reply(const invoices_answered_lines *answered, const char *text, bool *is_error) {
    core_str_t rendered = {NULL, 0};
    invoices_answered_lines fixed = *answered;
    fixed.text_bytes = (uint16_t)(text == NULL ? 0u : strlen(text));
    if (vlb_deliver_lines(&fixed, text) != EVTEST_OK || !vlb_rendered(&rendered, is_error)) return "(no reply)";
    memcpy(shown, rendered.ptr, rendered.len);
    shown[rendered.len] = 0;
    return shown;
}

static void t_kept_lines_are_listed_with_a_total(ctest_t *test) {
    invoices_line lines[2] = {line_of("K-7", "Tonic", 24000, 115), line_of("", "Ice", 2500, 80)};
    invoices_answered_lines answered = answer(INVOICES_TOOL_GET_LINES, INVOICES_OUTCOME_READ, 4);
    bool is_error = true;
    CHECK(test, vlb_reset());
    keep((part_place){4, 0, 1, {0}}, lines, 2);
    CHECK_EQ_STR(test, reply(&answered, NULL, &is_error),
                 "Invoice 4, issued 2027-05-01, supplier EIK 175000001: 2 lines\n"
                 "- K-7 | Tonic: 24 piece at 1.15 EUR net, VAT 20%, 27.60 EUR net\n"
                 "- Ice: 2.5 piece at 0.80 EUR net, VAT 20%, 2.00 EUR net\n"
                 "Net total of the lines: 29.60 EUR.\n");
    CHECK(test, !is_error);
}

static void t_missing_and_partial_lines_are_named(ctest_t *test) {
    invoices_line lines[1] = {line_of("", "Lemons", 1000, 300)};
    invoices_answered_lines answered = answer(INVOICES_TOOL_GET_LINES, INVOICES_OUTCOME_READ, 5);
    bool is_error = true;
    CHECK(test, vlb_reset());
    CHECK_EQ_STR(test, reply(&answered, NULL, &is_error),
                 "Invoice 5 has no lines kept; submit them with submit_invoice_lines.\n");
    keep((part_place){5, 0, 2, {0}}, lines, 1);
    CHECK_EQ_STR(test, reply(&answered, NULL, &is_error),
                 "Invoice 5, issued 2027-05-01, supplier EIK 175000001: 1 line (not every part arrived)\n"
                 "- Lemons: 1 piece at 3.00 EUR net, VAT 20%, 3.00 EUR net\n"
                 "Net total of the lines: 3.00 EUR.\n");
}

static void t_submissions_and_refusals_have_their_texts(ctest_t *test) {
    invoices_answered_lines done = answer(INVOICES_TOOL_SUBMIT_LINES, INVOICES_OUTCOME_DONE, 6);
    invoices_answered_lines refused = answer(INVOICES_TOOL_SUBMIT_LINES, INVOICES_OUTCOME_REFUSED, 6);
    invoices_answered_lines wrong = answer(INVOICES_TOOL_SUBMIT_LINES, INVOICES_OUTCOME_BAD_ARGUMENTS, 0);
    bool is_error = true;
    CHECK(test, vlb_reset());
    done.count = 3;
    CHECK_EQ_STR(test, reply(&done, NULL, &is_error), "Lines kept for invoice 6: 3 lines.\n");
    CHECK(test, !is_error);
    done.count = 0;
    CHECK_EQ_STR(test, reply(&done, NULL, &is_error), "Lines cleared for invoice 6.\n");
    refused.refusal = INVOICES_LINES_NO_EIK;
    CHECK_EQ_STR(test, reply(&refused, NULL, &is_error),
                 "Refused: invoice 6 has no supplier EIK; correct it first with correct_invoice.\n");
    CHECK(test, is_error);
    refused.refusal = INVOICES_LINES_NOT_READ;
    CHECK_EQ_STR(test, reply(&refused, NULL, &is_error), "Refused: invoice 6 is not read as an invoice; read or correct it first.\n");
    CHECK_EQ_STR(test, reply(&wrong, "lines: required.", &is_error), "lines: required.\n");
    CHECK(test, is_error);
}

static void t_answers_that_do_not_hold_are_broken(ctest_t *test) {
    invoices_answered_lines other = answer(INVOICES_TOOL_GET_LINES - 3u, INVOICES_OUTCOME_READ, 4);
    invoices_answered_lines empty = answer(INVOICES_TOOL_SUBMIT_LINES, INVOICES_OUTCOME_BAD_ARGUMENTS, 0);
    invoices_answered_lines broken = answer(INVOICES_TOOL_SUBMIT_LINES, INVOICES_OUTCOME_BROKEN, 0);
    bool is_error = false;
    CHECK(test, vlb_reset());
    CHECK_EQ_STR(test, reply(&other, NULL, &is_error), "the invoice list is not available.\n");
    CHECK(test, is_error);
    CHECK_EQ_STR(test, reply(&empty, NULL, &is_error), "the invoice list is not available.\n");
    CHECK_EQ_STR(test, reply(&broken, "the invoice list is not available.", &is_error), "the invoice list is not available.\n");
}

static void t_a_long_list_is_cut_but_totalled(ctest_t *test) {
    static invoices_line lines[INVOICES_LINES_PART_MAX];
    invoices_answered_lines answered = answer(INVOICES_TOOL_GET_LINES, INVOICES_OUTCOME_READ, 7);
    bool is_error = true;
    const char *text = NULL;
    for (uint32_t index = 0; index < INVOICES_LINES_PART_MAX; index++) {
        lines[index] = line_of("CODE-ABCDEFGHIJKLMNOPQRS", "A rather long article name for the cut test 1", 1000, 100);
    }
    CHECK(test, vlb_reset());
    for (uint8_t part = 0; part < INVOICES_LINES_PARTS_MAX; part++) keep((part_place){7, part, INVOICES_LINES_PARTS_MAX, {0}}, lines, INVOICES_LINES_PART_MAX);
    text = reply(&answered, NULL, &is_error);
    CHECK(test, strstr(text, "256 lines\n") != NULL);
    CHECK(test, strstr(text, " not shown; the total counts them all.\nNet total of the lines: 256.00 EUR.\n") != NULL);
    CHECK(test, strlen(text) <= VIEW_LIST_TEXT_BUDGET + VIEW_LIST_NOT_SHOWN_RESERVE);
}

CTEST_SUITE("view_list_lines", {"kept_lines_are_listed_with_a_total", t_kept_lines_are_listed_with_a_total},
            {"missing_and_partial_lines_are_named", t_missing_and_partial_lines_are_named},
            {"submissions_and_refusals_have_their_texts", t_submissions_and_refusals_have_their_texts},
            {"answers_that_do_not_hold_are_broken", t_answers_that_do_not_hold_are_broken},
            {"a_long_list_is_cut_but_totalled", t_a_long_list_is_cut_but_totalled})
