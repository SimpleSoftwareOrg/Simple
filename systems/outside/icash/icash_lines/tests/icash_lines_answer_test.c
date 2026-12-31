#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_lines/tests/icash_lines_doc.h"

static icash_lines_receipt receipt;

static icash_lines_rc parse_whole(const doc_receipt *head, const doc_line *lines, uint32_t count) {
    doc_whole(head, lines, count);
    return doc_parse(&receipt);
}

static icash_lines_rc parse_text(const char *text) {
    doc_begin();
    doc_put(text);
    return doc_parse(&receipt);
}

static bool bad_line(const doc_line *line) {
    doc_receipt head = doc_plain_receipt();
    return parse_whole(&head, line, 1) == ICASH_LINES_BAD_ANSWER && doc_all_zero(&receipt);
}

static bool bad_receipt(const doc_receipt *head) {
    doc_line line = doc_plain_line();
    return parse_whole(head, &line, 1) == ICASH_LINES_BAD_ANSWER && doc_all_zero(&receipt);
}

static void t_a_stored_answer_gives_its_receipt_and_line(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    doc_line line = doc_plain_line();
    const icash_lines_line *kept = &receipt.lines[0];
    CHECK_EQ_I64(test, parse_whole(&head, &line, 1), 0);
    CHECK_EQ_U64(test, receipt.operation, 5001);
    CHECK_EQ_U64(test, receipt.cash_register, 2);
    CHECK_EQ_I64(test, receipt.complete_utc, 1767992472);
    CHECK_EQ_U64(test, receipt.status, 1);
    CHECK_EQ_U64(test, receipt.kind, 1);
    CHECK(test, receipt.total_known && !receipt.more);
    CHECK_EQ_I64(test, receipt.total_cents, 950);
    CHECK_EQ_U64(test, receipt.count, 1);
    CHECK_EQ_U64(test, icash_lines_count(&receipt), 1);
    CHECK_EQ_MEM(test, kept->inventory, sizeof kept->inventory, "1001\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0", 20);
    CHECK_EQ_I64(test, kept->quantity_milli, 2000);
    CHECK_EQ_I64(test, kept->unit_cents, 475);
    CHECK_EQ_I64(test, kept->line_cents, 950);
    CHECK_EQ_U64(test, kept->status, 1);
}

static void t_no_sale_items_gives_no_lines(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    CHECK_EQ_I64(test, parse_whole(&head, NULL, 0), 0);
    CHECK_EQ_U64(test, receipt.count, 0);
    CHECK_EQ_U64(test, receipt.operation, 5001);
    head.extra = ",'OperationSaleItems':null";
    CHECK_EQ_I64(test, parse_whole(&head, NULL, 0), 0);
    CHECK_EQ_U64(test, icash_lines_count(&receipt), 0);
    head.extra = ",'OperationSaleItems':[]";
    CHECK_EQ_I64(test, parse_whole(&head, NULL, 0), 0);
    CHECK_EQ_U64(test, receipt.count, 0);
    CHECK(test, !receipt.more);
}

static void t_a_hundred_and_twenty_eight_lines_are_all_kept(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    doc_line line = doc_plain_line();
    CHECK_EQ_I64(test, parse_whole(&head, &line, ICASH_LINES_MAX), 0);
    CHECK_EQ_U64(test, receipt.count, ICASH_LINES_MAX);
    CHECK_EQ_U64(test, icash_lines_count(&receipt), ICASH_LINES_MAX);
    CHECK(test, !receipt.more);
    CHECK_EQ_I64(test, receipt.lines[ICASH_LINES_MAX - 1].line_cents, 950);
}

static void t_one_line_more_keeps_the_first_ones_and_says_more(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    doc_line line = doc_plain_line();
    doc_line last = {"'NORMAL'", "'1001'", "'1,5'", "'1'"};
    CHECK_EQ_I64(test, parse_whole(&head, &line, ICASH_LINES_MAX + 1), 0);
    CHECK_EQ_U64(test, receipt.count, ICASH_LINES_MAX + 1);
    CHECK_EQ_U64(test, icash_lines_count(&receipt), ICASH_LINES_MAX);
    CHECK(test, receipt.more);
    CHECK_EQ_I64(test, receipt.lines[ICASH_LINES_MAX - 1].quantity_milli, 2000);
    doc_receipt_open(&head);
    doc_put_lines(&line, ICASH_LINES_MAX);
    doc_put(",'Tail':[");
    doc_put_line(&last, true);
    doc_put("]");
    doc_receipt_close();
    CHECK_EQ_I64(test, doc_parse(&receipt), 0);
}

static void t_a_bad_line_past_the_last_kept_still_makes_the_answer_bad(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    doc_line line = doc_plain_line();
    doc_line last = {"'NORMAL'", "'1001'", "'1,5'", "'1'"};
    doc_receipt_open(&head);
    doc_put(",'OperationSaleItems':[");
    for (uint32_t index = 0; index < ICASH_LINES_MAX; index++) doc_put_line(&line, index == 0);
    doc_put_line(&last, false);
    doc_put("]");
    doc_receipt_close();
    CHECK_EQ_I64(test, doc_parse(&receipt), 1);
    CHECK(test, doc_all_zero(&receipt));
}

static void t_a_refund_keeps_its_signs(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    doc_line line = {"'NORMAL'", "'1001'", "'-2.00000'", "'4.750000'"};
    head.type = "'ReturnClient'";
    head.price = "'-9.50000'";
    CHECK_EQ_I64(test, parse_whole(&head, &line, 1), 0);
    CHECK_EQ_U64(test, receipt.kind, 2);
    CHECK_EQ_I64(test, receipt.total_cents, -950);
    CHECK_EQ_I64(test, receipt.lines[0].quantity_milli, -2000);
    CHECK_EQ_I64(test, receipt.lines[0].unit_cents, 475);
    CHECK_EQ_I64(test, receipt.lines[0].line_cents, -950);
}

static void t_a_deleted_line_is_kept_with_its_status(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    doc_line lines[2] = {{"'DELETED'", "'1001'", "'1.00000'", "'3.000000'"}, {"'Odd'", "'1002'", "'1'", "'1'"}};
    doc_receipt_open(&head);
    doc_put(",'OperationSaleItems':[");
    doc_put_line(&lines[0], true);
    doc_put_line(&lines[1], false);
    doc_put("]");
    doc_receipt_close();
    CHECK_EQ_I64(test, doc_parse(&receipt), 0);
    CHECK_EQ_U64(test, receipt.count, 2);
    CHECK_EQ_U64(test, receipt.lines[0].status, 2);
    CHECK_EQ_I64(test, receipt.lines[0].line_cents, 300);
    CHECK_EQ_U64(test, receipt.lines[1].status, 5);
}

static void t_receipt_words_map_to_their_values(ctest_t *test) {
    static const char *const statuses[] = {"'NORMAL'", "'DELETED'", "'POS_OPEN'", "'TEMP'", "'normal'"};
    static const char *const types[] = {"'Sell'", "'ReturnClient'", "'Revision'"};
    doc_receipt head = doc_plain_receipt();
    for (uint32_t index = 0; index < 5; index++) {
        head.status = statuses[index];
        CHECK(test, parse_whole(&head, NULL, 0) == ICASH_LINES_OK && receipt.status == index + 1);
    }
    head = doc_plain_receipt();
    for (uint32_t index = 0; index < 3; index++) {
        head.type = types[index];
        CHECK(test, parse_whole(&head, NULL, 0) == ICASH_LINES_OK && receipt.kind == index + 1);
    }
}

static void t_optional_receipt_fields_may_be_null(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    head.complete = "null";
    head.cash_register = "null";
    head.price = "null";
    CHECK_EQ_I64(test, parse_whole(&head, NULL, 0), 0);
    CHECK_EQ_I64(test, receipt.complete_utc, 0);
    CHECK_EQ_U64(test, receipt.cash_register, 0);
    CHECK(test, !receipt.total_known);
    CHECK_EQ_I64(test, receipt.total_cents, 0);
    head.complete = "'0000-00-00 00:00:00'";
    head.cash_register = "'7'";
    head.price = "0";
    CHECK_EQ_I64(test, parse_whole(&head, NULL, 0), 0);
    CHECK_EQ_I64(test, receipt.complete_utc, 0);
    CHECK_EQ_U64(test, receipt.cash_register, 7);
    CHECK(test, receipt.total_known);
}

static void t_a_status_zero_answer_is_refused_and_leaves_nothing(ctest_t *test) {
    CHECK_EQ_I64(test, parse_text("{'status':0,'error_message':'Wrong value for OperationID','data':[]}"), 2);
    CHECK(test, doc_all_zero(&receipt));
    CHECK_EQ_I64(test, parse_text("{'data':{'OperationID':1},'status':'0'}"), 2);
    CHECK(test, doc_all_zero(&receipt));
    CHECK_EQ_I64(test, parse_text("{'status':0}"), 2);
}

static void t_an_answer_that_is_not_one_receipt_is_bad(ctest_t *test) {
    static const char *const bodies[] = {
        "", "[]", "{}", "{'status':1}", "{'status':1,'data':[]}", "{'status':2,'data':{}}", "{'status':true,'data':{}}",
        "{'status':1,'status':1,'data':{}}", "{'status':1,'data':{'OperationID':1,'OperationStatus':'NORMAL','OperationType':'Sell'}} x",
        "{'status':1,'data':{'OperationID':1,'OperationStatus':'NORMAL','OperationType':'Sell'}",
        "{'status':1,'data':{'OperationID':1,'OperationStatus':'NORMAL','OperationType':'Sell'},'data':{}}",
    };
    for (uint32_t index = 0; index < sizeof bodies / sizeof bodies[0]; index++) {
        CHECK(test, parse_text(bodies[index]) == ICASH_LINES_BAD_ANSWER && doc_all_zero(&receipt));
    }
    CHECK_EQ_I64(test, parse_text("{'status':1,'data':{'OperationID':1,'OperationStatus':'NORMAL','OperationType':'Sell'}}"), 0);
}

static void t_a_receipt_without_its_identity_is_bad(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    head.operation = NULL;
    CHECK(test, bad_receipt(&head));
    head = doc_plain_receipt();
    head.operation = "0";
    CHECK(test, bad_receipt(&head));
    head.operation = "'12a'";
    CHECK(test, bad_receipt(&head));
    head = doc_plain_receipt();
    head.status = NULL;
    CHECK(test, bad_receipt(&head));
    head = doc_plain_receipt();
    head.type = "1";
    CHECK(test, bad_receipt(&head));
    head = doc_plain_receipt();
    head.extra = ",'OperationID':5001";
    CHECK(test, bad_receipt(&head));
}

static void t_bad_receipt_fields_make_the_answer_bad(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    head.complete = "'2026-01-09T23:01:12'";
    CHECK(test, bad_receipt(&head));
    head.complete = "'2026-02-30 23:01:12'";
    CHECK(test, bad_receipt(&head));
    head = doc_plain_receipt();
    head.cash_register = "-1";
    CHECK(test, bad_receipt(&head));
    head = doc_plain_receipt();
    head.price = "'9,50'";
    CHECK(test, bad_receipt(&head));
    head = doc_plain_receipt();
    head.extra = ",'OperationSaleItems':{}";
    CHECK(test, bad_receipt(&head));
}

static void t_bad_lines_make_the_answer_bad(ctest_t *test) {
    static const doc_line lines[] = {
        {"'NORMAL'", "'1001'", "'1,5'", "'1'"},       {"'NORMAL'", "'1001'", "'1'", "'4.75e0'"},
        {"'NORMAL'", "'1001'", "1e2", "'1'"},         {"'NORMAL'", "'1001'", "'1.0000001'", "'1'"},
        {"'NORMAL'", "''", "'1'", "'1'"},             {"'NORMAL'", "'a\\u0001b'", "'1'", "'1'"},
        {"'NORMAL'", "1001", "'1'", "'1'"},           {NULL, "'1001'", "'1'", "'1'"},
        {"'NORMAL'", NULL, "'1'", "'1'"},             {"'NORMAL'", "'1001'", NULL, "'1'"},
        {"'NORMAL'", "'1001'", "'1'", NULL},          {"1", "'1001'", "'1'", "'1'"},
        {"'NORMAL'", "'1001'", "'+1'", "'1'"},        {"'NORMAL'", "'1001'", "'1'", "'.5'"},
        {"'NORMAL'", "'1001'", "' 1'", "'1'"},        {"'NORMAL'", "'1001'", "null", "'1'"},
    };
    for (uint32_t index = 0; index < sizeof lines / sizeof lines[0]; index++) CHECK(test, bad_line(&lines[index]));
}

static void t_a_repeated_or_shapeless_line_is_bad(ctest_t *test) {
    doc_receipt head = doc_plain_receipt();
    head.extra = ",'OperationSaleItems':[1]";
    CHECK(test, bad_receipt(&head));
    head.extra = ",'OperationSaleItems':[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'1','OperationSaleItemPMUQuantity':1,"
                 "'OperationSaleItemPrice':1,'OperationSaleItemPrice':1}]";
    CHECK(test, bad_receipt(&head));
    head.extra = ",'OperationSaleItems':[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'1','OperationSaleItemPMUQuantity':1,"
                 "'OperationSaleItemPrice':1}]";
    CHECK_EQ_I64(test, parse_whole(&head, NULL, 0), 0);
    CHECK_EQ_I64(test, receipt.lines[0].line_cents, 100);
}

CTEST_SUITE("icash_lines_answer",
            {"a_stored_answer_gives_its_receipt_and_line", t_a_stored_answer_gives_its_receipt_and_line},
            {"no_sale_items_gives_no_lines", t_no_sale_items_gives_no_lines},
            {"a_hundred_and_twenty_eight_lines_are_all_kept", t_a_hundred_and_twenty_eight_lines_are_all_kept},
            {"one_line_more_keeps_the_first_ones_and_says_more", t_one_line_more_keeps_the_first_ones_and_says_more},
            {"a_bad_line_past_the_last_kept_still_makes_the_answer_bad",
             t_a_bad_line_past_the_last_kept_still_makes_the_answer_bad},
            {"a_refund_keeps_its_signs", t_a_refund_keeps_its_signs},
            {"a_deleted_line_is_kept_with_its_status", t_a_deleted_line_is_kept_with_its_status},
            {"receipt_words_map_to_their_values", t_receipt_words_map_to_their_values},
            {"optional_receipt_fields_may_be_null", t_optional_receipt_fields_may_be_null},
            {"a_status_zero_answer_is_refused_and_leaves_nothing", t_a_status_zero_answer_is_refused_and_leaves_nothing},
            {"an_answer_that_is_not_one_receipt_is_bad", t_an_answer_that_is_not_one_receipt_is_bad},
            {"a_receipt_without_its_identity_is_bad", t_a_receipt_without_its_identity_is_bad},
            {"bad_receipt_fields_make_the_answer_bad", t_bad_receipt_fields_make_the_answer_bad},
            {"bad_lines_make_the_answer_bad", t_bad_lines_make_the_answer_bad},
            {"a_repeated_or_shapeless_line_is_bad", t_a_repeated_or_shapeless_line_is_bad})
