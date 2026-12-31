#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"

enum {
    ADD = MONEY_TOOL_ADD_COST_LINE,
    RENAME = MONEY_TOOL_RENAME_COST_LINE,
    RATE = MONEY_TOOL_SET_COST_RATE,
    COST = MONEY_TOOL_SET_COST,
    NIGHT = MONEY_TOOL_SET_NIGHT_COSTS,
    ARGUMENTS_MAX = 2048,
    EVENT_CANCELLED = 3,
    BOOK_BYTES = 1024
};

static const int64_t call_time_us = 1796227200000000;
static const char gala_uuid[] = "11111111-1111-4111-8111-111111111111";
static const char early_uuid[] = "22222222-2222-4222-8222-222222222222";
static const char late_uuid[] = "33333333-3333-4333-8333-333333333333";
static const char backup_uuid[] = "44444444-4444-4444-8444-444444444444";
static const char deleted_uuid[] = "55555555-5555-4555-8555-555555555555";
static const uint8_t series_a[MONEY_COSTS_ID_BYTES] = {1};
static const uint8_t series_b[MONEY_COSTS_ID_BYTES] = {2};

static char said[ASK_MONEY_TEXT_BYTES + 1];
static char whole[ARGUMENTS_MAX];
static uint8_t outcome;
static uint32_t facts;
static costs_book cap_book;
static money_venue_venue cap_venue;
static money_sales_shared_sales cap_sales;
static _Alignas(16) unsigned char direct_scratch[sizeof(ask_money_scratch)];
static unsigned char direct_buf[BOOK_BYTES];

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

static bool link_series(const char *uuid, const uint8_t series[MONEY_COSTS_ID_BYTES]) {
    calendar_put_event_series link = {0};
    memcpy(link.series_id, series, MONEY_COSTS_ID_BYTES);
    return bench_identity(uuid, link.event_id) &&
           ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, true) == EVTEST_OK;
}

static bool event_status(const char *uuid, const char *date, uint8_t status) {
    int64_t start = ask_money_bench_local(date, 20, 0);
    calendar_event_set core = {.brand = 1, .status = status, .kind = 1, .start_utc = start, .end_utc = start + BENCH_HOUR_S};
    return bench_identity(uuid, core.event_id) && ask_money_bench_core(&core);
}

static bool setup_base(void) {
    if (!ask_money_bench_reset()) return false;
    if (!ask_money_bench_event(gala_uuid, "2026-11-06", 23, 6) || !ask_money_bench_draft(gala_uuid, "Gala")) return false;
    if (!ask_money_bench_event(early_uuid, "2026-11-20", 20, 3) || !ask_money_bench_draft(early_uuid, "Early")) return false;
    if (!ask_money_bench_event(late_uuid, "2026-11-20", 23, 6) || !ask_money_bench_draft(late_uuid, "Late")) return false;
    ask_money_bench_took("2026-11-06");
    return done(ADD, "\"name\":\"DJ\",\"how\":\"per_night\"", 0) &&
           done(ADD, "\"name\":\"Lights\",\"how\":\"per_night\"", 1) &&
           done(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"", 2);
}

static bool two_rates(uint32_t amount) {
    char rate_a[160];
    char rate_b[160];
    if (!setup_base() || !link_series(early_uuid, series_a) || !link_series(late_uuid, series_b)) return false;
    (void)snprintf(rate_a, sizeof rate_a, "\"line\":\"DJ\",\"from\":\"2026-11-01\",\"kind\":\"01000000\",\"amount\":%u,\"vat\":0", amount);
    (void)snprintf(rate_b, sizeof rate_b, "\"line\":\"DJ\",\"from\":\"2026-11-01\",\"kind\":\"02000000\",\"amount\":%u,\"vat\":20", amount);
    return done(RATE, rate_a, 1) && done(RATE, rate_b, 4);
}

static void t_two_rates_same_amount_diff_vat_refused(ctest_t *test) {
    const char *omit = "\"date\":\"2026-11-20\",\"costs\":[{\"line\":\"DJ\",\"amount\":100}]";
    const char *cost_look = "\"line\":\"DJ\",\"date\":\"2026-11-20\",\"number\":2,\"vat\":20";
    const char *cost_yes = "\"line\":\"DJ\",\"date\":\"2026-11-20\",\"number\":2,\"vat\":20,\"amount\":200";
    CHECK(test, two_rates(100));
    CHECK(test, answers(NIGHT, omit, MONEY_OUTCOME_REFUSED, "\"DJ\": vat is not known"));
    CHECK(test, answers(COST, cost_look, MONEY_OUTCOME_READ, "With this: 200.00 EUR"));
    CHECK(test, done(COST, cost_yes, 5));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.amount_cents, 20000);
}

static void t_two_rates_zero_amount_diff_vat_refused(ctest_t *test) {
    const char *omit = "\"date\":\"2026-11-20\",\"costs\":[{\"line\":\"DJ\",\"amount\":0}]";
    CHECK(test, two_rates(0));
    CHECK(test, answers(NIGHT, omit, MONEY_OUTCOME_REFUSED, "\"DJ\": vat is not known"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_old_entry_vat_wins_over_newer_rate(ctest_t *test) {
    const char *row = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":60}]";
    CHECK(test, setup_base() && done(RATE, "\"line\":\"DJ\",\"from\":\"2026-11-01\",\"amount\":50,\"vat\":10", 1));
    CHECK(test, done(NIGHT, row, 4));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 1000);
    CHECK(test, done(RATE, "\"line\":\"DJ\",\"from\":\"2026-11-05\",\"amount\":50,\"vat\":20", 4));
    CHECK(test, answers(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":72}]", MONEY_OUTCOME_READ, "VAT 10.00 %"));
    CHECK(test, done(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":72}]", 6));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 1000);
}

static void t_line_change_bumps_max_line_seen(ctest_t *test) {
    const char *args = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":50,\"vat\":0}]";
    CHECK(test, setup_base() && answers(NIGHT, args, MONEY_OUTCOME_READ, "seen 1."));
    CHECK(test, done(RENAME, "\"line\":\"DJ\",\"name\":\"Sound\"", 1));
    CHECK(test, answers(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Sound\",\"amount\":50,\"vat\":0}],"
                               "\"confirm\":true,\"seen\":1", MONEY_OUTCOME_REFUSED, "not the newest state"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_event_swap_between_look_and_yes(ctest_t *test) {
    const char *look_args = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Ushers\",\"amount\":40,\"vat\":0}]";
    const char *with_old = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Ushers\",\"event\":\"11111111\",\"amount\":40,\"vat\":0}],"
                           "\"confirm\":true,\"seen\":3";
    const char *without = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Ushers\",\"amount\":40,\"vat\":0}],"
                          "\"confirm\":true,\"seen\":3";
    CHECK(test, setup_base() && answers(NIGHT, look_args, MONEY_OUTCOME_READ, "\"Ushers\", event \"Gala\" (11111111):"));
    CHECK(test, ask_money_bench_event(gala_uuid, "2026-11-20", 23, 6) && ask_money_bench_event(late_uuid, "2026-11-06", 23, 6));
    CHECK(test, answers(NIGHT, with_old, MONEY_OUTCOME_REFUSED, "no such event"));
    CHECK(test, answers(NIGHT, without, MONEY_OUTCOME_REFUSED, "33333333 Late"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_event_move_leaving_cancelled_refused(ctest_t *test) {
    const char *with_old = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Ushers\",\"event\":\"11111111\",\"amount\":40,\"vat\":0}],"
                           "\"confirm\":true,\"seen\":3";
    const char *without = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Ushers\",\"amount\":40,\"vat\":0}],"
                          "\"confirm\":true,\"seen\":3";
    CHECK(test, setup_base() && event_status(backup_uuid, "2026-11-06", EVENT_CANCELLED) && ask_money_bench_draft(backup_uuid, "Backup"));
    CHECK(test, answers(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Ushers\",\"amount\":40,\"vat\":0}]",
                        MONEY_OUTCOME_READ, "11111111"));
    CHECK(test, ask_money_bench_event(gala_uuid, "2026-11-12", 23, 6));
    CHECK(test, answers(NIGHT, with_old, MONEY_OUTCOME_REFUSED, "no such event"));
    CHECK(test, answers(NIGHT, without, MONEY_OUTCOME_REFUSED, "44444444 Backup"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static bool deleted_event_with_entry(void) {
    calendar_drop_event drop = {0};
    if (!setup_base() || !event_status(deleted_uuid, "2026-11-06", 1)) return false;
    if (!done(COST, "\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"55555555\",\"amount\":25,\"vat\":0", 3)) return false;
    return bench_identity(deleted_uuid, drop.event_id) &&
           ask_money_bench_fold(MONEY_FOREIGN_CALENDAR_EVENT_REMOVED, &drop, sizeof drop, true) == EVTEST_OK;
}

static void t_event_removed_leaving_deleted_entry(ctest_t *test) {
    const char *without = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Ushers\",\"amount\":40,\"vat\":0}],"
                          "\"confirm\":true,\"seen\":4";
    const char *with_old = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Ushers\",\"event\":\"11111111\",\"amount\":40,\"vat\":0}],"
                           "\"confirm\":true,\"seen\":4";
    CHECK(test, deleted_event_with_entry() && ask_money_bench_event(gala_uuid, "2026-11-12", 23, 6));
    CHECK(test, answers(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Ushers\",\"amount\":40,\"vat\":0}]",
                        MONEY_OUTCOME_READ, "event no longer in the calendar (55555555)"));
    CHECK(test, answers(NIGHT, with_old, MONEY_OUTCOME_REFUSED, "no such event"));
    CHECK(test, answers(NIGHT, without, MONEY_OUTCOME_REFUSED, "55555555 an event no longer in the calendar"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 1);
}

static void t_row_event_selects_and_requires_digits(ctest_t *test) {
    const char *by_name = "\"date\":\"2026-11-20\",\"costs\":[{\"line\":\"Ushers\",\"event\":\"Late\",\"amount\":30,\"vat\":0}]";
    const char *by_digits = "\"date\":\"2026-11-20\",\"costs\":[{\"line\":\"Ushers\",\"event\":\"33333333\",\"amount\":30,\"vat\":0}]";
    const char *unwanted = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"event\":\"Gala\",\"amount\":30,\"vat\":0}]";
    CHECK(test, setup_base());
    CHECK(test, answers(NIGHT, by_name, MONEY_OUTCOME_READ, "\"Ushers\", event \"Late\" (33333333):"));
    CHECK(test, strstr(said, "event digits for each per-event row") != NULL);
    CHECK(test, answers(NIGHT, "\"date\":\"2026-11-20\",\"costs\":[{\"line\":\"Ushers\",\"event\":\"Late\",\"amount\":30,\"vat\":0}],"
                               "\"confirm\":true,\"seen\":3", MONEY_OUTCOME_REFUSED, "confirm needs event"));
    CHECK(test, done(NIGHT, by_digits, 3));
    CHECK(test, answers(NIGHT, unwanted, MONEY_OUTCOME_REFUSED, "event is only for a line per person and event"));
}

static void t_unchanged_event_row_still_needs_digits(ctest_t *test) {
    const char *mixed = "\"date\":\"2026-11-06\",\"costs\":["
                        "{\"line\":\"DJ\",\"amount\":50,\"vat\":0},"
                        "{\"line\":\"Ushers\",\"amount\":40,\"vat\":0}],\"confirm\":true,\"seen\":4";
    CHECK(test, setup_base() && done(COST, "\"line\":\"Ushers\",\"date\":\"2026-11-06\",\"event\":\"11111111\",\"amount\":40,\"vat\":0", 3));
    CHECK(test, answers(NIGHT, mixed, MONEY_OUTCOME_REFUSED, "\"Ushers\": confirm needs event"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 1);
}

typedef struct direct_state {
    uint32_t commits;
    uint16_t last_kind;
    uint32_t last_len;
} direct_state;

static direct_state direct_box;

static unsigned char *cap_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    direct_state *box = out->host;
    if (len > sizeof direct_buf) return NULL;
    box->last_kind = kind;
    box->last_len = len;
    return direct_buf;
}

static void cap_commit(ev_out *out) {
    direct_state *box = out->host;
    box->commits++;
}

static void *cap_scratch(ev_out *out, uint32_t *bytes) {
    direct_state *box = out->host;
    *bytes = box != NULL ? (uint32_t)sizeof direct_scratch : 0u;
    return direct_scratch;
}

static void init_cap_book(uint32_t n_entries, uint32_t last_fact) {
    static const char email[] = "owner@example.org";
    memset(&cap_book, 0, sizeof cap_book);
    memset(&cap_venue, 0, sizeof cap_venue);
    memset(&cap_sales, 0, sizeof cap_sales);
    cap_venue.people.person[0].number = BENCH_OWNER;
    cap_venue.people.person[0].active = 1;
    memcpy(cap_venue.people.person[0].email, email, sizeof email - 1u);
    cap_venue.people.n_people = 1;
    cap_venue.owners.held = 1;
    cap_venue.owners.count = 1;
    cap_venue.owners.length[0] = (uint8_t)(sizeof email - 1u);
    memcpy(cap_venue.owners.email[0], email, sizeof email - 1u);
    cap_book.n_lines = 2;
    cap_book.line[0] = (costs_line){.fact = 1, .how = MONEY_COSTS_PER_NIGHT, .result = MONEY_COSTS_IS_COST, .name_bytes = 2, .name = "DJ"};
    cap_book.line[1] = (costs_line){.fact = 2, .how = MONEY_COSTS_PER_NIGHT, .result = MONEY_COSTS_IS_COST, .name_bytes = 6, .name = "Lights"};
    cap_book.n_entries = n_entries;
    if (n_entries > 0) cap_book.entry[n_entries - 1].said.fact = last_fact;
}

static const ev_out_ops cap_out_ops = {.reserve = cap_reserve, .commit = cap_commit, .scratch = cap_scratch};

static void run_direct(const char *args) {
    uint32_t len = (uint32_t)strlen(args);
    call_request call = ask_money_bench_call(NIGHT, len);
    const ev_view_read reads[3] = {{&cap_venue, sizeof cap_venue, 0}, {&cap_book, sizeof cap_book, 0}, {&cap_sales, sizeof cap_sales, 0}};
    ev_view view = {.reads = reads, .read_count = 3, .tail = (const unsigned char *)args, .tail_bytes = len};
    ev_out out = {.ops = &cap_out_ops, .host = &direct_box};
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = MONEY_CALL_ASKED, .seq = 1, .time_us = call_time_us};
    memset(&direct_box, 0, sizeof direct_box);
    ask_money_module.handlers[0].handle(&view, &head, (const unsigned char *)&call, &out);
    if (direct_box.last_kind == MONEY_ANSWERED_MONEY) keep(direct_buf, direct_box.last_len);
}

static void t_has_room_at_entries_cap_minus_one(ctest_t *test) {
    const char *one = "{\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":0}],\"confirm\":true,\"seen\":1}";
    const char *two = "{\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":0},"
                      "{\"line\":\"Lights\",\"amount\":20,\"vat\":0}],\"confirm\":true,\"seen\":2}";
    init_cap_book(COSTS_ENTRIES_CAP - 1u, 5);
    run_direct(two);
    CHECK_EQ_U64(test, direct_box.commits, 1);
    CHECK_EQ_U64(test, outcome, MONEY_OUTCOME_REFUSED);
    CHECK(test, strstr(said, "book of the costs is full") != NULL);
    run_direct(one);
    CHECK_EQ_U64(test, direct_box.commits, 2);
    CHECK_EQ_U64(test, outcome, MONEY_OUTCOME_CHANGED);
}

static void t_has_room_at_fact_max_minus_one(ctest_t *test) {
    const char *one = "{\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":0}],\"confirm\":true,\"seen\":1}";
    const char *two = "{\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":0},"
                      "{\"line\":\"Lights\",\"amount\":20,\"vat\":0}],\"confirm\":true,\"seen\":2}";
    init_cap_book(1u, MONEY_COSTS_FACT_MAX - 1u);
    run_direct(two);
    CHECK_EQ_U64(test, direct_box.commits, 1);
    CHECK_EQ_U64(test, outcome, MONEY_OUTCOME_REFUSED);
    CHECK(test, strstr(said, "book of the costs is full") != NULL);
    run_direct(one);
    CHECK_EQ_U64(test, direct_box.commits, 2);
    CHECK_EQ_U64(test, outcome, MONEY_OUTCOME_CHANGED);
}

CTEST_SUITE("ask_money_night_more",
            {"two_rates_same_amount_diff_vat_refused", t_two_rates_same_amount_diff_vat_refused},
            {"two_rates_zero_amount_diff_vat_refused", t_two_rates_zero_amount_diff_vat_refused},
            {"old_entry_vat_wins_over_newer_rate", t_old_entry_vat_wins_over_newer_rate},
            {"line_change_bumps_max_line_seen", t_line_change_bumps_max_line_seen},
            {"event_swap_between_look_and_yes", t_event_swap_between_look_and_yes},
            {"event_move_leaving_cancelled_refused", t_event_move_leaving_cancelled_refused},
            {"event_removed_leaving_deleted_entry", t_event_removed_leaving_deleted_entry},
            {"row_event_selects_and_requires_digits", t_row_event_selects_and_requires_digits},
            {"unchanged_event_row_still_needs_digits", t_unchanged_event_row_still_needs_digits},
            {"has_room_at_entries_cap_minus_one", t_has_room_at_entries_cap_minus_one},
            {"has_room_at_fact_max_minus_one", t_has_room_at_fact_max_minus_one})
