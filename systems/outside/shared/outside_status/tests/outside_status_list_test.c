#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/shared/outside_status/tests/outside_status_bench.h"

enum { CALL = 4, AT_S = BENCH_NOW_S, PAGE = ICASH_LIST_PAGE_ROWS, GROUPS_IN_ALL = 130 };

typedef struct page {
    uint16_t operation;
    uint16_t flags;
    uint32_t offset;
    uint32_t rows;
    uint32_t put;
    uint32_t total;
    uint8_t asked;
} page;

static const outside_status_list *list(void) {
    return &outside_status_bench_state()->list;
}

static bool read_as(const page *read, uint8_t outcome) {
    icash_arg arg = {.offset = read->offset, .flags = read->asked};
    icash_done done = {.answer = ICASH_ANSWER_DATA, .rows = read->rows, .put = read->put, .total = read->total,
                       .flags = (uint8_t)read->flags};
    icash_started started = {.call = CALL, .operation = read->operation};
    icash_ended ended = {.call = CALL, .operation = read->operation, .outcome = outcome};
    int64_t time_us = outside_status_bench_us(AT_S);
    memcpy(started.arg, &arg, sizeof arg);
    memcpy(ended.done, &done, sizeof done);
    return outside_status_bench_fold_at(ICASH_STARTED, &started, sizeof started, time_us) == EVTEST_OK &&
           outside_status_bench_fold_at(ICASH_ENDED, &ended, sizeof ended, time_us) == EVTEST_OK;
}

static bool items(uint32_t pages, bool ends) {
    for (uint32_t index = 0; index < pages; index++) {
        page read = {.operation = ICASH_OP_ITEMS, .offset = index * PAGE, .rows = PAGE, .put = PAGE};
        read.total = ends ? pages * PAGE : pages * PAGE + 1u;
        if (ends && index + 1u == pages) read.flags = ICASH_DONE_END;
        if (!read_as(&read, OUTCALL_OUTCOME_OK)) return false;
    }
    return true;
}

static void t_a_product_list_at_its_limit_is_cut(ctest_t *test) {
    outside_status_line line;
    CHECK(test, outside_status_bench_reset() && items(ICASH_LIST_ITEM_PAGES - 1, false));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_ITEMS], 0);
    CHECK(test, items(ICASH_LIST_ITEM_PAGES, false));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_ITEMS], 1);
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_GROUPS], 0);
    CHECK(test, outside_status_line_of(outside_status_bench_state(), OUTSIDE_STATUS_ICASH, &line));
    CHECK_EQ_U64(test, line.list_cut[OUTSIDE_STATUS_LIST_ITEMS], 1);
    CHECK(test, outside_status_line_of(outside_status_bench_state(), OUTSIDE_STATUS_VIVA, &line));
    CHECK_EQ_U64(test, line.list_cut[OUTSIDE_STATUS_LIST_ITEMS], 0);
}

static void t_a_restart_keeps_the_cut_and_a_whole_list_ends_it(ctest_t *test) {
    CHECK(test, outside_status_bench_reset() && items(ICASH_LIST_ITEM_PAGES, false));
    CHECK(test, outside_status_bench_restart(AT_S + 1));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_ITEMS], 1);
    CHECK(test, items(ICASH_LIST_ITEM_PAGES, true));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_ITEMS], 0);
}

static void t_a_failed_page_judges_nothing(ctest_t *test) {
    page last = {.operation = ICASH_OP_ITEMS, .offset = 7 * PAGE, .rows = PAGE};
    CHECK(test, outside_status_bench_reset() && read_as(&last, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_ITEMS], 0);
}

static void t_a_category_list_is_whole_only_when_every_row_was_read(ctest_t *test) {
    page first = {.operation = ICASH_OP_GROUPS, .rows = PAGE, .put = PAGE, .total = GROUPS_IN_ALL};
    page last = {.operation = ICASH_OP_GROUPS, .flags = ICASH_DONE_END, .offset = PAGE, .rows = 29, .put = 29, .total = GROUPS_IN_ALL};
    CHECK(test, outside_status_bench_reset() && read_as(&first, OUTCALL_OUTCOME_OK) && read_as(&last, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_GROUPS], 1);
    last.rows = 30;
    last.put = 30;
    CHECK(test, read_as(&first, OUTCALL_OUTCOME_OK) && read_as(&last, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_GROUPS], 0);
    last.flags = 0;
    last.rows = PAGE;
    CHECK(test, read_as(&first, OUTCALL_OUTCOME_OK) && read_as(&last, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_GROUPS], 1);
}

static void t_a_product_row_that_was_not_read_leaves_the_list_incomplete(ctest_t *test) {
    page only = {.operation = ICASH_OP_ITEMS, .flags = ICASH_DONE_END, .rows = 3, .put = 2, .total = 3};
    CHECK(test, outside_status_bench_reset() && read_as(&only, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_ITEMS], 1);
    only.put = 3;
    CHECK(test, read_as(&only, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_ITEMS], 0);
}

static bool completed_pages(uint32_t pages) {
    page read = {.operation = ICASH_OP_COMPLETED, .rows = PAGE};
    for (uint32_t index = 0; index < pages; index++) {
        if (!read_as(&read, OUTCALL_OUTCOME_OK)) return false;
        read.asked = ICASH_ARG_GO_ON;
    }
    return true;
}

static void t_completed_receipts_at_the_page_limit_are_cut(ctest_t *test) {
    page last = {.operation = ICASH_OP_COMPLETED, .flags = ICASH_DONE_END, .rows = 5, .asked = ICASH_ARG_GO_ON};
    CHECK(test, outside_status_bench_reset() && completed_pages(ICASH_LIST_PASS_PAGES - 1));
    CHECK(test, completed_pages(ICASH_LIST_PASS_PAGES - 1));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_COMPLETED], 0);
    CHECK(test, completed_pages(ICASH_LIST_PASS_PAGES));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_COMPLETED], 1);
    CHECK(test, completed_pages(1) && read_as(&last, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, list()->cut[OUTSIDE_STATUS_LIST_COMPLETED], 0);
}

static void check_side_list(ctest_t *test, uint16_t operation, uint32_t which) {
    page last = {.operation = operation, .offset = (ICASH_LIST_SIDE_PAGES - 2) * PAGE, .rows = PAGE};
    CHECK(test, outside_status_bench_reset() && read_as(&last, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, list()->cut[which], 0);
    last.offset += PAGE;
    CHECK(test, read_as(&last, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, list()->cut[which], 1);
    last.flags = ICASH_DONE_END;
    CHECK(test, read_as(&last, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, list()->cut[which], 0);
}

static void t_deleted_and_open_receipts_at_ten_pages_are_cut(ctest_t *test) {
    check_side_list(test, ICASH_OP_DELETED, OUTSIDE_STATUS_LIST_DELETED);
    check_side_list(test, ICASH_OP_OPEN, OUTSIDE_STATUS_LIST_OPEN);
}

CTEST_SUITE("outside_status_list",
            {"completed_receipts_at_the_page_limit_are_cut", t_completed_receipts_at_the_page_limit_are_cut},
            {"deleted_and_open_receipts_at_ten_pages_are_cut", t_deleted_and_open_receipts_at_ten_pages_are_cut},
            {"a_product_list_at_its_limit_is_cut", t_a_product_list_at_its_limit_is_cut},
            {"a_restart_keeps_the_cut_and_a_whole_list_ends_it", t_a_restart_keeps_the_cut_and_a_whole_list_ends_it},
            {"a_product_row_that_was_not_read_leaves_the_list_incomplete",
             t_a_product_row_that_was_not_read_leaves_the_list_incomplete},
            {"a_failed_page_judges_nothing", t_a_failed_page_judges_nothing},
            {"a_category_list_is_whole_only_when_every_row_was_read",
             t_a_category_list_is_whole_only_when_every_row_was_read})
