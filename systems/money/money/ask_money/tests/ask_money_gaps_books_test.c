#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "systems/money/money/ask_money/tests/ask_money_gaps_books_kit.h"
#include "systems/money/money/costs_words/costs_words.h"

typedef struct line_total {
    int64_t gross;
    uint64_t number;
} line_total;

static costs_gap book_picked_gap;

static void add_night_to_total(ctest_t *test, uint32_t line, uint32_t off, line_total *total) {
    costs_night_input one = {.book = &book_state, .venue = &book_venue, .sales = &book_sales,
                             .picked = &book_scratch.picked, .day = BOOK_JAN + (int32_t)off};
    costs_night_reckon(&one, &book_scratch.gathered, &book_scratch.reckoned);
    for (uint32_t idx = 0; idx < book_scratch.reckoned.n_rows; idx++) {
        const costs_night_row *row = &book_scratch.reckoned.row[idx];
        if (row->line != line) continue;
        CHECK(test, row->known);
        total->gross += row->cents + row->vat_cents;
        total->number += row->number;
    }
}

static void check_month_costs(ctest_t *test, const costs_gap *gap) {
    costs_month_input input = {.book = &book_state, .venue = &book_venue, .sales = &book_sales,
                               .goods = {.known = true}, .first = BOOK_JAN, .tonight = BOOK_FEB};
    costs_month_reckon(&input, &book_scratch, &book_month);
    for (uint32_t off = 0; off < book_month.n_nights; off++) {
        if ((gap->nights & (1u << off)) != 0u) CHECK(test, book_month.night[off].cost_cents >= 0);
    }
}

static bool check_month_total(ctest_t *test, const costs_gap *gap, uint32_t count) {
    line_total want = {.gross = gap->each_cents * (int64_t)count, .number = gap->each_number * (uint64_t)count};
    line_total total = {0};
    costs_pick(&book_state, BOOK_JAN, BOOK_FEB - 1, &book_scratch.picked);
    for (uint32_t off = 0; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        if ((gap->nights & (1u << off)) != 0u) add_night_to_total(test, gap->line[0], off, &total);
    }
    check_month_costs(test, gap);
    CHECK_EQ_I64(test, total.gross, want.gross);
    CHECK_EQ_U64(test, total.number, want.number);
    return total.gross == want.gross && total.number == want.number;
}

static bool read_gap_look(const costs_gap *gap, const char *each_words, char req[256], int64_t *seen_out) {
    if (snprintf(req, 256u, "{\"month\":\"2027-01\",\"gap\":\"%s\",\"usual\":true}", gap->key) <= 0) return false;
    if (!gaps_books_call_fill(MONEY_TOOL_ANSWER_COST_GAP, req) || book_plan.outcome != MONEY_OUTCOME_READ) return false;
    if (!gaps_books_says_each(each_words) || !book_plan.look.stands) return false;
    *seen_out = book_plan.look.seen;
    return true;
}

__attribute__((noinline)) static bool check_look_and_store(ctest_t *test, const costs_gap *gap, char *each_words) {
    char req[256];
    int64_t look_seen = 0;
    uint32_t before = book_state.n_entries;
    if (!read_gap_look(gap, each_words, req, &look_seen)) return false;
    if (snprintf(req, sizeof req, "{\"month\":\"2027-01\",\"gap\":\"%s\",\"usual\":true,\"confirm\":true,\"seen\":%lld}",
                 gap->key, (long long)look_seen) <= 0) return false;
    if (!gaps_books_call_fill(MONEY_TOOL_ANSWER_COST_GAP, req) || book_plan.outcome != MONEY_OUTCOME_CHANGED) return false;
    if (book_plan.count == 0u || before + book_plan.count > COSTS_ENTRIES_CAP) return false;
    for (uint32_t idx = 0; idx < book_plan.count; idx++) {
        const money_costs_entry_set *entry = &book_plan.entries[idx];
        CHECK_EQ_I64(test, entry->amount_cents, gap->each_cents);
        CHECK_EQ_U64(test, entry->number, gap->each_number);
        book_state.entry[book_state.n_entries++].said = *entry;
    }
    if (!check_month_total(test, gap, book_plan.count)) return false;
    gaps_books_find_gaps();
    return costs_gaps_named(&book_gaps, core_str_from_cstr(gap->key)) == NULL;
}

static int32_t first_gap_day(const costs_gap *gap) {
    for (uint32_t off = 0; off < COSTS_MONTH_NIGHTS_CAP; off++) {
        if ((gap->nights & (1u << off)) != 0u) return BOOK_JAN + (int32_t)off;
    }
    return BOOK_JAN;
}

static bool format_fill_request(const costs_gap *gap, char req[256]) {
    char date[16];
    char number_words[32];
    core_buf_t date_buf;
    core_buf_t num_buf;
    CORE_BUF_START(&date_buf, date);
    CORE_BUF_START(&num_buf, number_words);
    costs_words_day(&date_buf, first_gap_day(gap));
    costs_words_quarters(&num_buf, (uint32_t)gap->each_number);
    date[core_buf_len(&date_buf)] = '\0';
    number_words[core_buf_len(&num_buf)] = '\0';
    return snprintf(req, 256u,
                    "{\"month\":\"2027-01\",\"rows\":[{\"line\":\"Line%u\",\"date\":\"%s\",\"number\":%s}]}",
                    gap->line[0], date, number_words) > 0;
}

__attribute__((noinline)) static void check_fill_matches_gap(ctest_t *test, const costs_gap *gap, const char *each_words) {
    char req[256];
    if (book_state.line[gap->line[0] - 1u].how == MONEY_COSTS_PER_PERSON_EVENT) return;
    CHECK(test, format_fill_request(gap, req));
    CHECK(test, gaps_books_call_fill(MONEY_TOOL_FILL_COSTS, req));
    CHECK_EQ_U64(test, book_plan.outcome, MONEY_OUTCOME_READ);
    CHECK(test, gaps_books_says_each(each_words));
}

static void note_gap_kind(const costs_gap *gap, uint32_t seen[4]) {
    if (gap->kind == COSTS_GAP_CREW) seen[0]++;
    else if (gap->kind == COSTS_GAP_LINE) seen[1]++;
    else seen[2]++;
    if (gap->kind == COSTS_GAP_LINE && strchr(gap->key + 5, '-') != NULL) seen[3]++;
}

static void answer_first_question(ctest_t *test, bool use_usual, uint32_t seen[4]) {
    char key[COSTS_GAP_KEY_BYTES] = {0};
    book_picked_gap = book_gaps.gap[0];
    note_gap_kind(&book_picked_gap, seen);
    CHECK(test, gaps_books_answer_via_view(use_usual, key));
    CHECK_EQ_STR(test, key, book_picked_gap.key);
    gaps_books_find_gaps();
    CHECK(test, costs_gaps_named(&book_gaps, core_str_from_cstr(key)) == NULL);
}

static void check_answerable_range(ctest_t *test, uint64_t first_seed, uint64_t last_seed) {
    uint32_t seen[4] = {0};
    for (uint64_t seed = first_seed; seed <= last_seed; seed++) {
        gaps_books_build_answerable_book(seed);
        gaps_books_reckon_month();
        gaps_books_find_gaps();
        for (uint32_t step = 0u; book_gaps.count > 0u && step < 64u; step++) {
            answer_first_question(test, (step & 1u) == 0u, seen);
        }
        CHECK_EQ_U64(test, book_gaps.count, 0u);
        CHECK_EQ_U64(test, book_gaps.left_out, 0u);
    }
    CHECK(test, seen[0] > 0u && seen[1] > 0u && seen[2] > 0u && seen[3] > 0u);
}

static void t_answerable_1_to_125(ctest_t *test) { check_answerable_range(test, 1u, 125u); }
static void t_answerable_126_to_250(ctest_t *test) { check_answerable_range(test, 126u, 250u); }
static void t_answerable_251_to_375(ctest_t *test) { check_answerable_range(test, 251u, 375u); }
static void t_answerable_376_to_500(ctest_t *test) { check_answerable_range(test, 376u, 500u); }
static void t_answerable_501_to_625(ctest_t *test) { check_answerable_range(test, 501u, 625u); }
static void t_answerable_626_to_750(ctest_t *test) { check_answerable_range(test, 626u, 750u); }
static void t_answerable_751_to_875(ctest_t *test) { check_answerable_range(test, 751u, 875u); }
static void t_answerable_876_to_1000(ctest_t *test) { check_answerable_range(test, 876u, 1000u); }
static void t_answerable_1001_to_1125(ctest_t *test) { check_answerable_range(test, 1001u, 1125u); }
static void t_answerable_1126_to_1250(ctest_t *test) { check_answerable_range(test, 1126u, 1250u); }
static void t_answerable_1251_to_1375(ctest_t *test) { check_answerable_range(test, 1251u, 1375u); }
static void t_answerable_1376_to_1500(ctest_t *test) { check_answerable_range(test, 1376u, 1500u); }
static void t_answerable_1501_to_1625(ctest_t *test) { check_answerable_range(test, 1501u, 1625u); }
static void t_answerable_1626_to_1750(ctest_t *test) { check_answerable_range(test, 1626u, 1750u); }
static void t_answerable_1751_to_1875(ctest_t *test) { check_answerable_range(test, 1751u, 1875u); }
static void t_answerable_1876_to_2000(ctest_t *test) { check_answerable_range(test, 1876u, 2000u); }

static bool pick_suggested_gap(void) {
    for (uint32_t pick = 0u; pick < book_gaps.count; pick++) {
        if (book_gaps.gap[pick].kind != COSTS_GAP_LINE || !book_gaps.gap[pick].suggested) continue;
        book_picked_gap = book_gaps.gap[pick];
        return true;
    }
    return false;
}

static void check_agree_range(ctest_t *test, uint64_t first_seed, uint64_t last_seed) {
    uint32_t answered = 0u;
    for (uint64_t seed = first_seed; seed <= last_seed; seed++) {
        char each_words[48];
        core_buf_t each_buf;
        gaps_books_build_book(seed);
        gaps_books_reckon_month();
        gaps_books_find_gaps();
        if (!pick_suggested_gap()) continue;
        CORE_BUF_START(&each_buf, each_words);
        costs_words_cents(&each_buf, book_picked_gap.each_cents);
        each_words[core_buf_len(&each_buf)] = '\0';
        check_fill_matches_gap(test, &book_picked_gap, each_words);
        CHECK(test, check_look_and_store(test, &book_picked_gap, each_words));
        answered++;
    }
    CHECK(test, answered > 25u);
}

static void t_agree_1_to_500(ctest_t *test) { check_agree_range(test, 1u, 500u); }
static void t_agree_501_to_1000(ctest_t *test) { check_agree_range(test, 501u, 1000u); }
static void t_agree_1001_to_1500(ctest_t *test) { check_agree_range(test, 1001u, 1500u); }
static void t_agree_1501_to_2000(ctest_t *test) { check_agree_range(test, 1501u, 2000u); }

static void check_original_range(ctest_t *test, uint64_t first_seed, uint64_t last_seed) {
    uint32_t answered = 0u;
    for (uint64_t seed = first_seed; seed <= last_seed; seed++) {
        uint32_t steps = 0u;
        gaps_books_build_book(seed);
        gaps_books_reckon_month();
        gaps_books_find_gaps();
        while (book_gaps.count > 0u && steps < 64u) {
            char key[COSTS_GAP_KEY_BYTES] = {0};
            CHECK(test, gaps_books_answer_via_view((steps & 1u) == 0u, key));
            gaps_books_find_gaps();
            CHECK(test, costs_gaps_named(&book_gaps, core_str_from_cstr(key)) == NULL);
            answered++;
            steps++;
        }
        CHECK_EQ_U64(test, book_gaps.count, 0u);
        CHECK_EQ_U64(test, book_gaps.left_out, 0u);
    }
    CHECK(test, answered > 0u);
}

static void t_original_1_to_250(ctest_t *test) { check_original_range(test, 1u, 250u); }
static void t_original_251_to_500(ctest_t *test) { check_original_range(test, 251u, 500u); }
static void t_original_501_to_750(ctest_t *test) { check_original_range(test, 501u, 750u); }
static void t_original_751_to_1000(ctest_t *test) { check_original_range(test, 751u, 1000u); }
static void t_original_1001_to_1250(ctest_t *test) { check_original_range(test, 1001u, 1250u); }
static void t_original_1251_to_1500(ctest_t *test) { check_original_range(test, 1251u, 1500u); }
static void t_original_1501_to_1750(ctest_t *test) { check_original_range(test, 1501u, 1750u); }
static void t_original_1751_to_2000(ctest_t *test) { check_original_range(test, 1751u, 2000u); }

CTEST_SUITE("ask_money_gaps_books",
            {"agree_1_to_500", t_agree_1_to_500}, {"agree_501_to_1000", t_agree_501_to_1000},
            {"agree_1001_to_1500", t_agree_1001_to_1500}, {"agree_1501_to_2000", t_agree_1501_to_2000},
            {"original_1_to_250", t_original_1_to_250}, {"original_251_to_500", t_original_251_to_500},
            {"original_501_to_750", t_original_501_to_750}, {"original_751_to_1000", t_original_751_to_1000},
            {"original_1001_to_1250", t_original_1001_to_1250}, {"original_1251_to_1500", t_original_1251_to_1500},
            {"original_1501_to_1750", t_original_1501_to_1750}, {"original_1751_to_2000", t_original_1751_to_2000},
            {"answerable_1_to_125", t_answerable_1_to_125}, {"answerable_126_to_250", t_answerable_126_to_250},
            {"answerable_251_to_375", t_answerable_251_to_375}, {"answerable_376_to_500", t_answerable_376_to_500},
            {"answerable_501_to_625", t_answerable_501_to_625}, {"answerable_626_to_750", t_answerable_626_to_750},
            {"answerable_751_to_875", t_answerable_751_to_875}, {"answerable_876_to_1000", t_answerable_876_to_1000},
            {"answerable_1001_to_1125", t_answerable_1001_to_1125}, {"answerable_1126_to_1250", t_answerable_1126_to_1250},
            {"answerable_1251_to_1375", t_answerable_1251_to_1375}, {"answerable_1376_to_1500", t_answerable_1376_to_1500},
            {"answerable_1501_to_1625", t_answerable_1501_to_1625}, {"answerable_1626_to_1750", t_answerable_1626_to_1750},
            {"answerable_1751_to_1875", t_answerable_1751_to_1875}, {"answerable_1876_to_2000", t_answerable_1876_to_2000})
