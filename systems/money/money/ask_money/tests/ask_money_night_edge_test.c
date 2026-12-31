#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum {
    ADD = MONEY_TOOL_ADD_COST_LINE,
    RATE = MONEY_TOOL_SET_COST_RATE,
    COST = MONEY_TOOL_SET_COST,
    NIGHT = MONEY_TOOL_SET_NIGHT_COSTS,
    ARGUMENTS_MAX = 4096,
    BIG_JSON_MAX = 65000,
    TWELVE = 12,
    BOOK_BYTES = 4200,
    FAIL_ON_SECOND = 2,
    MANY_ROWS = 650
};

static const int64_t call_time_us = 1796227200000000;
static const char early_uuid[] = "22222222-2222-4222-8222-222222222222";
static const char late_uuid[] = "33333333-3333-4333-8333-333333333333";
static const uint8_t series_a[MONEY_COSTS_ID_BYTES] = {1};
static const uint8_t series_b[MONEY_COSTS_ID_BYTES] = {2};

static char said[ASK_MONEY_TEXT_BYTES + 1];
static char whole[ARGUMENTS_MAX];
static char big_json[BIG_JSON_MAX];
static uint8_t outcome;
static uint32_t facts;
static money_costs_entry_set last_entry;
static costs_book direct_book;
static money_venue_venue direct_venue;
static money_sales_shared_sales direct_sales;
static _Alignas(16) unsigned char direct_scratch[sizeof(ask_money_scratch)];
static unsigned char direct_buf[BOOK_BYTES];

typedef struct direct_state {
    uint32_t reserves;
    uint32_t commits;
    uint32_t last_len;
    uint32_t fail_at;
    bool saw_answer;
} direct_state;

static direct_state direct_box;

static void keep(const unsigned char *payload, uint32_t bytes) {
    money_answered_money answered;
    uint32_t length = bytes - (uint32_t)sizeof answered;
    memcpy(&answered, payload, sizeof answered);
    outcome = answered.outcome;
    if (length > ASK_MONEY_TEXT_BYTES) length = 0;
    memcpy(said, payload + sizeof answered, length);
    said[length] = 0;
}

static bool read_outputs(void) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    uint32_t outputs = ask_money_bench_outputs();
    said[0] = 0;
    outcome = 0;
    facts = 0;
    for (uint32_t index = 0; index < outputs; index++) {
        uint16_t kind = ask_money_bench_output_kind(index);
        bool answer = kind == MONEY_ANSWERED_MONEY;
        if (!answer) facts++;
        else if (index + 1u != outputs) return false;
        if (kind == MONEY_COSTS_ENTRY_SET && ask_money_bench_output_payload(index, &payload, &bytes)) {
            memcpy(&last_entry, payload, sizeof last_entry);
        }
        if (answer && ask_money_bench_output_payload(index, &payload, &bytes)) keep(payload, bytes);
    }
    return outcome != 0;
}

static bool answers(uint16_t tool, const char *arguments, uint8_t wanted, const char *words) {
    (void)snprintf(whole, sizeof whole, "{%s}", arguments);
    if (ask_money_bench_step(tool, whole, call_time_us) != EVTEST_OK || !read_outputs()) return false;
    if (wanted != MONEY_OUTCOME_CHANGED && facts != 0) return false;
    return outcome == wanted && strstr(said, words) != NULL;
}

static bool done(uint16_t tool, const char *arguments, uint32_t seen) {
    static char yes[ARGUMENTS_MAX];
    (void)snprintf(yes, sizeof yes, "%s,\"confirm\":true,\"seen\":%u", arguments, seen);
    return answers(tool, yes, MONEY_OUTCOME_CHANGED, "\nDone");
}

static bool setup_base(void) {
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(early_uuid, "2026-11-20", 20, 3) || !ask_money_bench_draft(early_uuid, "Early")) return false;
    if (!ask_money_bench_event(late_uuid, "2026-11-20", 23, 6) || !ask_money_bench_draft(late_uuid, "Late")) return false;
    ask_money_bench_took("2026-11-06");
    return done(ADD, "\"name\":\"DJ\",\"how\":\"per_night\"", 0) &&
           done(ADD, "\"name\":\"Lights\",\"how\":\"per_night\"", 1) &&
           done(ADD, "\"name\":\"Stage\",\"how\":\"per_night\",\"result\":\"investment\"", 2);
}

static bool link_series(const char *uuid, const uint8_t series[MONEY_COSTS_ID_BYTES]) {
    calendar_put_event_series link = {0};
    memcpy(link.series_id, series, MONEY_COSTS_ID_BYTES);
    return bench_identity(uuid, link.event_id) &&
           ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, true) == EVTEST_OK;
}

static void t_row_count_and_amount_boundaries(ctest_t *test) {
    CHECK(test, setup_base());
    CHECK(test, answers(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[]", MONEY_OUTCOME_BAD_ARGUMENTS, "1 to 12 rows"));
    CHECK(test, answers(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":10.123,\"vat\":0}]",
                        MONEY_OUTCOME_BAD_ARGUMENTS, "amount:"));
    CHECK(test, answers(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":10000000.01,\"vat\":0}]",
                        MONEY_OUTCOME_BAD_ARGUMENTS, "amount:"));
    CHECK(test, done(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":-50,\"vat\":0},"
                            "{\"line\":\"Lights\",\"amount\":10000000,\"vat\":0}]", 2));
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[0].said.amount_cents, -5000);
    CHECK_EQ_I64(test, ask_money_bench_costs()->entry[1].said.amount_cents, MONEY_COSTS_CENTS_MAX);
}

static void t_vat_date_and_substring_boundaries(ctest_t *test) {
    const char *sub_dup = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":0},{\"line\":\"D\",\"amount\":20,\"vat\":0}]";
    CHECK(test, setup_base());
    CHECK(test, answers(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":-1}]",
                        MONEY_OUTCOME_BAD_ARGUMENTS, "give a number"));
    CHECK(test, answers(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":null}]",
                        MONEY_OUTCOME_BAD_ARGUMENTS, "give a number"));
    CHECK(test, answers(NIGHT, "\"date\":\"1999-12-31\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":0}]",
                        MONEY_OUTCOME_BAD_ARGUMENTS, "between 2000-01-01"));
    CHECK(test, answers(NIGHT, "\"date\":\"2100-01-01\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":0}]",
                        MONEY_OUTCOME_BAD_ARGUMENTS, "between 2000-01-01"));
    CHECK(test, answers(NIGHT, "\"date\":\"2000-01-01\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":0}]", MONEY_OUTCOME_READ, "Costs for 2000-01-01."));
    CHECK(test, answers(NIGHT, "\"date\":\"2099-12-31\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":0}]", MONEY_OUTCOME_READ, "Costs for 2099-12-31."));
    CHECK(test, answers(NIGHT, sub_dup, MONEY_OUTCOME_REFUSED, "\"DJ\": is named twice."));
}

static void t_quiet_night_estimated_replacement_words(ctest_t *test) {
    const char *first = "\"date\":\"2026-11-13\",\"costs\":[{\"line\":\"DJ\",\"amount\":100,\"vat\":0,\"estimated\":true}]";
    const char *second = "\"date\":\"2026-11-13\",\"costs\":[{\"line\":\"DJ\",\"amount\":120,\"vat\":0}]";
    CHECK(test, setup_base() && done(NIGHT, first, 1));
    CHECK(test, answers(NIGHT, second, MONEY_OUTCOME_READ,
                        "about 100.00 EUR entered by an owner (entry 1), not counted on a night that does not take place -> 120.00 EUR"));
}

static void t_unknown_before_mixed_with_known_words(ctest_t *test) {
    const char *args = "\"date\":\"2026-11-20\",\"costs\":[{\"line\":\"DJ\",\"amount\":100,\"vat\":0},"
                       "{\"line\":\"Lights\",\"amount\":50,\"vat\":0}]";
    CHECK(test, setup_base() && link_series(early_uuid, series_a) && link_series(late_uuid, series_b));
    CHECK(test, done(RATE, "\"line\":\"DJ\",\"from\":\"2026-11-01\",\"kind\":\"01000000\",\"amount\":80,\"vat\":0", 1));
    CHECK(test, done(RATE, "\"line\":\"DJ\",\"from\":\"2026-11-01\",\"kind\":\"02000000\",\"amount\":120,\"vat\":0", 4));
    CHECK(test, answers(NIGHT, args, MONEY_OUTCOME_READ, "Total change: +50.00 EUR without VAT. (1 not known before)."));
}

static void t_investment_only_batch(ctest_t *test) {
    const char *args = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Stage\",\"amount\":500,\"vat\":0}]";
    CHECK(test, setup_base());
    CHECK(test, answers(NIGHT, args, MONEY_OUTCOME_READ, "\nInvestments do not change what is left of the night."));
    CHECK(test, strstr(said, "Total change:") == NULL);
}

static void t_reason_overwrite_and_number_cleared(ctest_t *test) {
    const char *first = "\"line\":\"DJ\",\"date\":\"2026-11-06\",\"number\":2,\"amount\":80,\"vat\":0,\"reason\":\"old reason\"";
    const char *second = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":90,\"vat\":0}]";
    CHECK(test, setup_base() && done(RATE, "\"line\":\"DJ\",\"from\":\"2026-11-01\",\"amount\":40,\"vat\":0", 1));
    CHECK(test, done(COST, first, 4) && done(NIGHT, second, 5));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.replaces, 1);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.has_number, 0);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.number, 0);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.reason_bytes, 0);
}

static void t_skip_writes_second_row_line(ctest_t *test) {
    const char *second = "\"date\":\"2026-11-06\",\"costs\":["
                         "{\"line\":\"DJ\",\"amount\":150,\"vat\":0},"
                         "{\"line\":\"Lights\",\"amount\":40,\"vat\":0}]";
    CHECK(test, setup_base() && done(COST, "\"line\":\"DJ\",\"date\":\"2026-11-06\",\"amount\":150,\"vat\":0", 1));
    CHECK(test, done(NIGHT, second, 3));
    CHECK_EQ_U64(test, facts, 1);
    CHECK_EQ_U64(test, last_entry.line, 2);
    CHECK_EQ_I64(test, last_entry.amount_cents, 4000);
}

static bool add_long_lines(char names[TWELVE][MONEY_COSTS_NAME_MAX + 1]) {
    char args[128];
    if (!ask_money_bench_reset()) return false;
    ask_money_bench_took("2026-11-06");
    for (uint32_t index = 0; index < TWELVE; index++) {
        memset(names[index], 'a', MONEY_COSTS_NAME_MAX);
        names[index][MONEY_COSTS_NAME_MAX - 2u] = (char)('A' + index);
        names[index][MONEY_COSTS_NAME_MAX - 1u] = (char)('a' + index);
        names[index][MONEY_COSTS_NAME_MAX] = 0;
        (void)snprintf(args, sizeof args, "\"name\":\"%s\",\"how\":\"per_night\"", names[index]);
        if (!done(ADD, args, index)) return false;
    }
    return true;
}

static void build_max_args(char names[TWELVE][MONEY_COSTS_NAME_MAX + 1], char *buffer, size_t cap) {
    char reason[MONEY_COSTS_REASON_MAX + 1];
    size_t used = (size_t)snprintf(buffer, cap, "\"date\":\"2026-11-06\",\"costs\":[");
    memset(reason, 'r', MONEY_COSTS_REASON_MAX);
    reason[MONEY_COSTS_REASON_MAX] = 0;
    for (uint32_t index = 0; index < TWELVE; index++) {
        used += (size_t)snprintf(buffer + used, cap - used, "%s{\"line\":\"%s\",\"amount\":10,\"vat\":0}",
                                 index == 0 ? "" : ",", names[index]);
    }
    (void)snprintf(buffer + used, cap - used, "],\"reason\":\"%s\"", reason);
}

static void t_twelve_max_names_and_max_reason(ctest_t *test) {
    static char names[TWELVE][MONEY_COSTS_NAME_MAX + 1];
    static char args[ARGUMENTS_MAX];
    CHECK(test, add_long_lines(names));
    build_max_args(names, args, sizeof args);
    CHECK(test, answers(NIGHT, args, MONEY_OUTCOME_READ, "Total change: +120.00 EUR without VAT."));
    CHECK(test, strlen(said) <= ASK_MONEY_TEXT_BYTES);
    CHECK(test, done(NIGHT, args, TWELVE));
    CHECK_EQ_U64(test, facts, TWELVE);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[TWELVE - 1u].said.reason_bytes, MONEY_COSTS_REASON_MAX);
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    direct_state *box = out->host;
    box->reserves++;
    if (kind == MONEY_ANSWERED_MONEY) box->saw_answer = true;
    if (box->reserves == box->fail_at || len > sizeof direct_buf) return NULL;
    box->last_len = len;
    return direct_buf;
}

static void direct_commit(ev_out *out) {
    direct_state *box = out->host;
    box->commits++;
}

static void *direct_scratch_fn(ev_out *out, uint32_t *bytes) {
    direct_state *box = out->host;
    *bytes = box != NULL ? (uint32_t)sizeof direct_scratch : 0u;
    return direct_scratch;
}

static void setup_direct_book(void) {
    static const char email[] = "owner@example.org";
    memset(&direct_book, 0, sizeof direct_book);
    memset(&direct_venue, 0, sizeof direct_venue);
    memset(&direct_sales, 0, sizeof direct_sales);
    direct_venue.people.person[0].number = BENCH_OWNER;
    direct_venue.people.person[0].active = 1;
    memcpy(direct_venue.people.person[0].email, email, sizeof email - 1u);
    direct_venue.people.n_people = 1;
    direct_venue.owners.held = 1;
    direct_venue.owners.count = 1;
    direct_venue.owners.length[0] = (uint8_t)(sizeof email - 1u);
    memcpy(direct_venue.owners.email[0], email, sizeof email - 1u);
    direct_book.n_lines = 2;
    direct_book.line[0] = (costs_line){.fact = 1, .how = MONEY_COSTS_PER_NIGHT, .result = MONEY_COSTS_IS_COST, .name_bytes = 2, .name = "DJ"};
    direct_book.line[1] = (costs_line){.fact = 2, .how = MONEY_COSTS_PER_NIGHT, .result = MONEY_COSTS_IS_COST, .name_bytes = 6, .name = "Lights"};
}

static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_scratch_fn};

static void run_direct(const char *args, uint32_t fail_at) {
    uint32_t len = (uint32_t)strlen(args);
    call_request call = ask_money_bench_call(NIGHT, len);
    const ev_view_read reads[3] = {{&direct_venue, sizeof direct_venue, 0}, {&direct_book, sizeof direct_book, 0}, {&direct_sales, sizeof direct_sales, 0}};
    ev_view view = {.reads = reads, .read_count = 3, .tail = (const unsigned char *)args, .tail_bytes = len};
    ev_out out = {.ops = &direct_out_ops, .host = &direct_box};
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = MONEY_CALL_ASKED, .seq = 1, .time_us = call_time_us};
    direct_box = (direct_state){.fail_at = fail_at};
    said[0] = 0;
    outcome = 0;
    ask_money_module.handlers[0].handle(&view, &head, (const unsigned char *)&call, &out);
    if (direct_box.saw_answer) keep(direct_buf, direct_box.last_len);
}

static void t_arena_exhaustion_refuses_cleanly(ctest_t *test) {
    size_t used = (size_t)snprintf(big_json, sizeof big_json, "{\"date\":\"2026-11-06\",\"costs\":[");
    for (uint32_t index = 0; index < MANY_ROWS; index++) {
        used += (size_t)snprintf(big_json + used, sizeof big_json - used, "%s{\"line\":\"DJ\",\"amount\":1}", index == 0 ? "" : ",");
    }
    (void)snprintf(big_json + used, sizeof big_json - used, "]}");
    setup_direct_book();
    run_direct(big_json, 0);
    CHECK_EQ_U64(test, direct_box.commits, 1);
    CHECK_EQ_U64(test, outcome, MONEY_OUTCOME_REFUSED);
    CHECK(test, strstr(said, "this cannot be worked out now") != NULL);
}

static void t_reserve_null_mid_loop_claims_nothing(ctest_t *test) {
    const char *two = "{\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":0},"
                      "{\"line\":\"Lights\",\"amount\":20,\"vat\":0}],\"confirm\":true,\"seen\":2}";
    setup_direct_book();
    run_direct(two, FAIL_ON_SECOND);
    CHECK_EQ_U64(test, direct_box.reserves, FAIL_ON_SECOND);
    CHECK_EQ_U64(test, direct_box.commits, 1);
    CHECK(test, !direct_box.saw_answer);
}

CTEST_SUITE("ask_money_night_edge",
            {"row_count_and_amount_boundaries", t_row_count_and_amount_boundaries},
            {"vat_date_and_substring_boundaries", t_vat_date_and_substring_boundaries},
            {"quiet_night_estimated_replacement_words", t_quiet_night_estimated_replacement_words},
            {"unknown_before_mixed_with_known_words", t_unknown_before_mixed_with_known_words},
            {"investment_only_batch", t_investment_only_batch},
            {"reason_overwrite_and_number_cleared", t_reason_overwrite_and_number_cleared},
            {"skip_writes_second_row_line", t_skip_writes_second_row_line},
            {"twelve_max_names_and_max_reason", t_twelve_max_names_and_max_reason},
            {"arena_exhaustion_refuses_cleanly", t_arena_exhaustion_refuses_cleanly},
            {"reserve_null_mid_loop_claims_nothing", t_reserve_null_mid_loop_claims_nothing})
