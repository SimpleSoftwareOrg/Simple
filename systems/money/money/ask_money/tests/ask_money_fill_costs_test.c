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
    FILL = MONEY_TOOL_FILL_COSTS,
    ARGUMENTS_MAX = 8192,
    SIXTY_FOUR = 64,
    DIRECT_BUF = 4200
};

static const int64_t call_time_us = 1801526400000000;
static const char gala_uuid[] = "11111111-1111-4111-8111-111111111111";
static const char early_uuid[] = "22222222-2222-4222-8222-222222222222";
static const char late_uuid[] = "33333333-3333-4333-8333-333333333333";

static char said[ASK_MONEY_TEXT_BYTES + 1];
static char whole[ARGUMENTS_MAX];
static uint8_t outcome;
static uint32_t facts;
static costs_book cap_book;
static money_venue_venue cap_venue;
static money_sales_shared_sales cap_sales;
static _Alignas(16) unsigned char cap_scratch[sizeof(ask_money_scratch)];
static unsigned char cap_buf[DIRECT_BUF];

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
        bool answer = ask_money_bench_output_kind(index) == MONEY_ANSWERED_MONEY;
        if (!answer) facts++;
        else if (index + 1u != outputs) return false;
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
    if (!ask_money_bench_event(gala_uuid, "2027-01-08", 23, 6) || !ask_money_bench_draft(gala_uuid, "Gala")) return false;
    if (!ask_money_bench_event(early_uuid, "2027-01-15", 20, 3) || !ask_money_bench_draft(early_uuid, "Early")) return false;
    if (!ask_money_bench_event(late_uuid, "2027-01-15", 23, 6) || !ask_money_bench_draft(late_uuid, "Late")) return false;
    return done(ADD, "\"name\":\"Cleaning\",\"how\":\"per_hour\"", 0) &&
           done(ADD, "\"name\":\"DJ\",\"how\":\"per_night\"", 1) &&
           done(ADD, "\"name\":\"Rent\",\"how\":\"per_month\"", 2) &&
           done(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"", 3) &&
           done(RATE, "\"line\":\"Cleaning\",\"from\":\"2027-01-10\",\"amount\":10,\"vat\":0,\"paid\":\"bank\"", 1);
}

static void t_two_steps_nearest_rate_and_same_call_twice(ctest_t *test) {
    const char *args = "\"month\":\"2027-01\",\"costs\":["
                       "{\"line\":\"Cleaning\",\"date\":\"2027-01-02\",\"number\":6},"
                       "{\"line\":\"Cleaning\",\"date\":\"2027-01-05\",\"number\":6},"
                       "{\"line\":\"Cleaning\",\"date\":\"2027-01-08\",\"number\":6}],\"reason\":\"sheet\"";
    CHECK(test, setup_base());
    CHECK(test, answers(FILL, args, MONEY_OUTCOME_READ,
                        "Cleaning on 3 nights: 6 hours, 60.00 EUR each, 180.00 EUR together"));
    CHECK(test, strstr(said, "nearest rate from 2027-01-10") != NULL);
    CHECK(test, strstr(said, "paid by bank") != NULL);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
    CHECK(test, done(FILL, args, 5));
    CHECK_EQ_U64(test, facts, 3);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 3);
    CHECK(test, answers(FILL, args, MONEY_OUTCOME_UNCHANGED, "Unchanged"));
}

static void t_any_change_in_costs_refuses_old_seen(ctest_t *test) {
    const char *args = "\"month\":\"2027-01\",\"costs\":[{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":4}]";
    const char *other = "\"line\":\"DJ\",\"date\":\"2027-01-12\",\"amount\":50,\"vat\":0";
    CHECK(test, setup_base());
    CHECK(test, answers(FILL, args, MONEY_OUTCOME_READ, "seen 5."));
    CHECK(test, done(COST, other, 2));
    CHECK(test, answers(FILL, "\"month\":\"2027-01\",\"costs\":[{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":4}],"
                              "\"confirm\":true", MONEY_OUTCOME_REFUSED, "confirm needs seen"));
    CHECK(test, answers(FILL, "\"month\":\"2027-01\",\"costs\":[{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":4}],"
                              "\"confirm\":true,\"seen\":5", MONEY_OUTCOME_REFUSED, "Something was stored in the costs meanwhile"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 1);
    CHECK(test, done(FILL, args, 6));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 2);
}

static void t_vat_and_paid_precedence_and_refusal(ctest_t *test) {
    const char *no_rate_no_vat = "\"month\":\"2027-01\",\"costs\":[{\"line\":\"DJ\",\"date\":\"2027-01-08\",\"amount\":80}]";
    const char *zero_only = "\"month\":\"2027-01\",\"costs\":[{\"line\":\"Cleaning\",\"date\":\"2027-01-02\",\"amount\":0}]";
    const char *from_entry = "\"month\":\"2027-01\",\"costs\":[{\"line\":\"DJ\",\"date\":\"2027-01-08\",\"amount\":90}]";
    CHECK(test, setup_base());
    CHECK(test, answers(FILL, no_rate_no_vat, MONEY_OUTCOME_REFUSED, "row 1 (\"DJ\"): vat is not known"));
    CHECK(test, done(FILL, zero_only, 5));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 0);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.amount_cents, 0);
    CHECK(test, done(COST, "\"line\":\"DJ\",\"date\":\"2027-01-08\",\"amount\":100,\"vat\":20,\"paid\":\"cash\"", 2));
    CHECK(test, done(FILL, from_entry, 7));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[2].said.vat, 2000);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[2].said.paid, MONEY_COSTS_PAID_CASH);
}

static void t_refused_middle_row_writes_nothing(ctest_t *test) {
    const char *outside = "\"month\":\"2027-01\",\"costs\":["
                          "{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":2},"
                          "{\"line\":\"Cleaning\",\"date\":\"2027-02-01\",\"number\":2}],\"confirm\":true,\"seen\":5";
    const char *twice = "\"month\":\"2027-01\",\"costs\":["
                        "{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":2},"
                        "{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":3}],\"confirm\":true,\"seen\":5";
    const char *two_events = "\"month\":\"2027-01\",\"costs\":["
                             "{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":2},"
                             "{\"line\":\"Ushers\",\"date\":\"2027-01-15\",\"amount\":40}],"
                             "\"confirm\":true,\"seen\":5";
    const char *monthly_date = "\"month\":\"2027-01\",\"costs\":["
                               "{\"line\":\"Cleaning\",\"date\":\"2027-01-12\",\"number\":2},"
                               "{\"line\":\"Rent\",\"date\":\"2027-01-01\",\"amount\":500}]";
    CHECK(test, setup_base());
    CHECK(test, answers(FILL, outside, MONEY_OUTCOME_REFUSED, "row 2 (\"Cleaning\"): date is outside"));
    CHECK(test, answers(FILL, twice, MONEY_OUTCOME_REFUSED, "row 2 (\"Cleaning\"): is named twice"));
    CHECK(test, answers(FILL, two_events, MONEY_OUTCOME_REFUSED, "row 2 (\"Ushers\"): has more than one fitting event"));
    CHECK(test, answers(FILL, monthly_date, MONEY_OUTCOME_REFUSED, "row 2 (\"Rent\"): is per month"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static size_t build_fill(char *buf, size_t cap, uint32_t count) {
    size_t used = (size_t)snprintf(buf, cap, "\"month\":\"2027-01\",\"costs\":[");
    for (uint32_t i = 0; i < count; i++) {
        uint32_t line = (i % 4u) + 1u;
        uint32_t day = (i / 4u) + 1u;
        used += (size_t)snprintf(buf + used, cap - used, "%s{\"line\":\"Line %02u\",\"date\":\"2027-01-%02u\",\"amount\":%u}",
                                 i == 0 ? "" : ",", line, day, i + 1u);
    }
    return used + (size_t)snprintf(buf + used, cap - used, "]");
}

static void t_sixty_four_rows_fit_and_sixty_five_refused(ctest_t *test) {
    static char sixty_four[ARGUMENTS_MAX];
    static char sixty_five[ARGUMENTS_MAX];
    char add[128];
    CHECK(test, ask_money_bench_reset());
    for (uint32_t i = 1; i <= 4; i++) {
        (void)snprintf(add, sizeof add, "\"name\":\"Line %02u\",\"how\":\"per_night\"", i);
        CHECK(test, done(ADD, add, i - 1u));
    }
    for (uint32_t i = 1; i <= 4; i++) {
        (void)snprintf(add, sizeof add, "\"line\":\"Line %02u\",\"from\":\"2027-01-01\",\"amount\":10,\"vat\":0", i);
        CHECK(test, done(RATE, add, i));
    }
    (void)build_fill(sixty_four, sizeof sixty_four, SIXTY_FOUR);
    (void)build_fill(sixty_five, sizeof sixty_five, SIXTY_FOUR + 1u);
    CHECK(test, answers(FILL, sixty_four, MONEY_OUTCOME_READ, "seen 8."));
    CHECK(test, strlen(said) <= ASK_MONEY_TEXT_BYTES);
    CHECK(test, done(FILL, sixty_four, 8));
    CHECK_EQ_U64(test, facts, SIXTY_FOUR);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, SIXTY_FOUR);
    CHECK(test, answers(FILL, sixty_five, MONEY_OUTCOME_BAD_ARGUMENTS, "at most 64 rows"));
}

static unsigned char *cap_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    (void)kind;
    return len <= sizeof cap_buf ? cap_buf : NULL;
}

static void cap_commit(ev_out *out) {
    (void)out;
}

static void *cap_get_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof cap_scratch;
    return cap_scratch;
}

static void t_full_book_refuses_and_writes_nothing(ctest_t *test) {
    static const ev_out_ops ops = {.reserve = cap_reserve, .commit = cap_commit, .scratch = cap_get_scratch};
    static const char body[] = "{\"month\":\"2027-01\",\"costs\":["
                               "{\"line\":\"A\",\"date\":\"2027-01-02\",\"amount\":10},"
                               "{\"line\":\"A\",\"date\":\"2027-01-03\",\"amount\":10}],\"confirm\":true,\"seen\":2}";
    ev_view_read reads[3] = {{.state = &cap_venue, .bytes = sizeof cap_venue},
                             {.state = &cap_book, .bytes = sizeof cap_book},
                             {.state = &cap_sales, .bytes = sizeof cap_sales}};
    ev_view view = {.reads = reads, .read_count = 3, .tail = (const unsigned char *)body, .tail_bytes = (uint32_t)strlen(body)};
    ev_out out = {.ops = &ops};
    ev_head head = {.kind = MONEY_CALL_ASKED, .time_us = call_time_us};
    call_request call = ask_money_bench_call(FILL, view.tail_bytes);
    money_answered_money answered;
    memset(&cap_book, 0, sizeof cap_book);
    memset(&cap_venue, 0, sizeof cap_venue);
    memset(&cap_sales, 0, sizeof cap_sales);
    cap_venue.people.person[0] = (money_venue_person){.number = BENCH_OWNER, .active = 1, .email = "owner@example.org"};
    cap_venue.people.n_people = 1;
    cap_venue.owners = (money_venue_owners){.held = 1, .count = 1, .length = {17}, .email = {"owner@example.org"}};
    cap_book.n_lines = 1;
    cap_book.line[0] = (costs_line){.fact = 1, .how = MONEY_COSTS_PER_NIGHT, .result = MONEY_COSTS_IS_COST,
                                    .name_bytes = 1, .name = "A"};
    cap_book.n_rates = 1;
    cap_book.rate[0].said = (money_costs_rate_set){.fact = 2, .line = 1, .since_day = 20700, .amount_days = 127,
                                                   .state = MONEY_COSTS_RATE_IS_SET};
    cap_book.last_fact = 2;
    cap_book.n_entries = COSTS_ENTRIES_CAP - 1u;
    ask_money_module.handlers[0].handle(&view, &head, (const unsigned char *)&call, &out);
    memcpy(&answered, cap_buf, sizeof answered);
    CHECK_EQ_U64(test, answered.outcome, MONEY_OUTCOME_REFUSED);
    CHECK(test, strstr((const char *)cap_buf + sizeof answered, "is full") != NULL);
}

CTEST_SUITE("ask_money_fill_costs",
            {"two_steps_nearest_rate_and_same_call_twice", t_two_steps_nearest_rate_and_same_call_twice},
            {"any_change_in_costs_refuses_old_seen", t_any_change_in_costs_refuses_old_seen},
            {"vat_and_paid_precedence_and_refusal", t_vat_and_paid_precedence_and_refusal},
            {"refused_middle_row_writes_nothing", t_refused_middle_row_writes_nothing},
            {"sixty_four_rows_fit_and_sixty_five_refused", t_sixty_four_rows_fit_and_sixty_five_refused},
            {"full_book_refuses_and_writes_nothing", t_full_book_refuses_and_writes_nothing})
