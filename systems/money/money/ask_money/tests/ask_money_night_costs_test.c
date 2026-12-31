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
    ARGUMENTS_MAX = 2048,
    TWELVE = 12
};

static const int64_t call_time_us = 1796227200000000;
static const char gala_uuid[] = "11111111-1111-4111-8111-111111111111";
static const char early_uuid[] = "22222222-2222-4222-8222-222222222222";
static const char late_uuid[] = "33333333-3333-4333-8333-333333333333";

static char said[ASK_MONEY_TEXT_BYTES + 1];
static char whole[ARGUMENTS_MAX];
static uint8_t outcome;
static uint32_t facts;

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

static bool setup_events(void) {
    if (!ask_money_bench_event(gala_uuid, "2026-11-06", 23, 6) || !ask_money_bench_draft(gala_uuid, "Gala")) return false;
    if (!ask_money_bench_event(early_uuid, "2026-11-20", 20, 3) || !ask_money_bench_draft(early_uuid, "Early")) return false;
    if (!ask_money_bench_event(late_uuid, "2026-11-20", 23, 6) || !ask_money_bench_draft(late_uuid, "Late")) return false;
    ask_money_bench_took("2026-11-06");
    return true;
}

static bool setup_base(void) {
    if (!ask_money_bench_reset() || !setup_events()) return false;
    return done(ADD, "\"name\":\"DJ\",\"how\":\"per_night\"", 0) &&
           done(ADD, "\"name\":\"Lights\",\"how\":\"per_night\"", 1) &&
           done(ADD, "\"name\":\"Rent\",\"how\":\"per_month\"", 2) &&
           done(ADD, "\"name\":\"Ushers\",\"how\":\"per_person_event\"", 3) &&
           done(ADD, "\"name\":\"Stage\",\"how\":\"per_night\",\"result\":\"investment\"", 4);
}

static void t_look_shows_each_row_and_sum(ctest_t *test) {
    const char *args = "\"date\":\"2026-11-06\",\"costs\":["
                       "{\"line\":\"DJ\",\"amount\":120,\"vat\":20,\"paid\":\"cash\"},"
                       "{\"line\":\"Lights\",\"amount\":80,\"vat\":0,\"estimated\":true},"
                       "{\"line\":\"Stage\",\"amount\":500,\"vat\":0}],"
                       "\"reason\":\"old sheet\"";
    CHECK(test, setup_base());
    CHECK(test, answers(NIGHT, args, MONEY_OUTCOME_READ, "Costs for 2026-11-06."));
    CHECK(test, strstr(said, "\n\"DJ\": nothing -> 120.00 EUR, VAT 20.00 %, paid in cash (+100.00 EUR).") != NULL);
    CHECK(test, strstr(said, "\n\"Lights\": nothing -> about 80.00 EUR, VAT 0.00 %, how it is paid: not known (+80.00 EUR).") != NULL);
    CHECK(test, strstr(said, "\n\"Stage\": nothing -> 500.00 EUR, VAT 0.00 %, how it is paid: not known (investment).") != NULL);
    CHECK(test, strstr(said, "\nTotal change: +180.00 EUR without VAT.\nInvestments not in total: 1.") != NULL);
    CHECK(test, strstr(said, "confirm true and seen 5.") != NULL);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_yes_writes_changed_and_skips_unchanged(ctest_t *test) {
    const char *first = "\"date\":\"2026-11-06\",\"costs\":["
                        "{\"line\":\"DJ\",\"amount\":150,\"vat\":0,\"paid\":\"cash\"},"
                        "{\"line\":\"Lights\",\"amount\":0,\"vat\":0}]";
    const char *second = "\"date\":\"2026-11-06\",\"costs\":["
                         "{\"line\":\"DJ\",\"amount\":150,\"vat\":0,\"paid\":\"cash\"},"
                         "{\"line\":\"Lights\",\"amount\":40,\"vat\":0,\"paid\":\"bank\"}]";
    CHECK(test, setup_base() && done(NIGHT, first, 2));
    CHECK_EQ_U64(test, facts, 2);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 2);
    CHECK(test, answers(NIGHT, first, MONEY_OUTCOME_UNCHANGED, "Unchanged"));
    CHECK(test, answers(NIGHT, second, MONEY_OUTCOME_READ, "\"DJ\": 150.00 EUR entered by an owner (entry 1) (unchanged)."));
    CHECK(test, done(NIGHT, second, 4));
    CHECK_EQ_U64(test, facts, 1);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[2].said.replaces, 2);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_refused, 0);
}

static void t_old_or_missing_seen_is_refused(ctest_t *test) {
    const char *args = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":100,\"vat\":0}]";
    CHECK(test, setup_base() && done(COST, "\"line\":\"DJ\",\"date\":\"2026-11-06\",\"amount\":90,\"vat\":0", 1));
    CHECK(test, answers(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":100,\"vat\":0}],"
                               "\"confirm\":true", MONEY_OUTCOME_REFUSED, "confirm needs seen"));
    CHECK(test, answers(NIGHT, "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":100,\"vat\":0}],"
                               "\"confirm\":true,\"seen\":1", MONEY_OUTCOME_REFUSED, "not the newest state"));
    CHECK(test, strstr(said, "entry 1 is the newest entry of these lines") != NULL);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 1);
    CHECK(test, done(NIGHT, args, 2));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 2);
}

static void t_refusals_name_the_line_and_write_nothing(ctest_t *test) {
    const char *twice = "\"date\":\"2026-11-06\",\"costs\":["
                        "{\"line\":\"DJ\",\"amount\":10,\"vat\":0},{\"line\":\"dj\",\"amount\":20,\"vat\":0}],"
                        "\"confirm\":true,\"seen\":2";
    const char *unknown = "\"date\":\"2026-11-06\",\"costs\":["
                          "{\"line\":\"DJ\",\"amount\":10,\"vat\":0},{\"line\":\"Fog\",\"amount\":20,\"vat\":0}],"
                          "\"confirm\":true,\"seen\":2";
    const char *monthly = "\"date\":\"2026-11-06\",\"costs\":["
                          "{\"line\":\"DJ\",\"amount\":10,\"vat\":0},{\"line\":\"Rent\",\"amount\":900,\"vat\":0}],"
                          "\"confirm\":true,\"seen\":3";
    CHECK(test, setup_base());
    CHECK(test, answers(NIGHT, twice, MONEY_OUTCOME_REFUSED, "\"DJ\": is named twice."));
    CHECK(test, answers(NIGHT, unknown, MONEY_OUTCOME_REFUSED, "there is no cost line \"Fog\""));
    CHECK(test, answers(NIGHT, monthly, MONEY_OUTCOME_REFUSED, "\"Rent\": is per month"));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

static void t_night_without_income_and_reason_for_all(ctest_t *test) {
    const char *args = "\"date\":\"2026-11-13\",\"costs\":["
                       "{\"line\":\"DJ\",\"amount\":70,\"vat\":0},"
                       "{\"line\":\"Lights\",\"amount\":30,\"vat\":0}],\"reason\":\"paper list\"";
    CHECK(test, setup_base());
    CHECK(test, answers(NIGHT, args, MONEY_OUTCOME_READ, "That night has neither an event nor sales; they are entered all the same."));
    CHECK(test, done(NIGHT, args, 2));
    CHECK_EQ_U64(test, facts, 2);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.reason_bytes, 10);
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.reason_bytes, 10);
    CHECK_EQ_MEM(test, ask_money_bench_costs()->entry[1].reason, 10, "paper list", 10);
}

static void t_two_events_refuse_per_event_and_name_set_cost(ctest_t *test) {
    const char *two = "\"date\":\"2026-11-20\",\"costs\":["
                      "{\"line\":\"DJ\",\"amount\":50,\"vat\":0},"
                      "{\"line\":\"Ushers\",\"amount\":40,\"vat\":0}],\"confirm\":true,\"seen\":4";
    const char *one = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Ushers\",\"amount\":40,\"vat\":0}]";
    const char *one_yes = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Ushers\",\"event\":\"11111111\",\"amount\":40,\"vat\":0}]";
    const char *none = "\"date\":\"2026-11-13\",\"costs\":[{\"line\":\"Ushers\",\"amount\":40,\"vat\":0}]";
    CHECK(test, setup_base());
    CHECK(test, answers(NIGHT, two, MONEY_OUTCOME_REFUSED, "use set_cost for it."));
    CHECK(test, strstr(said, "\"Ushers\": is per person and event and that night has more than one event") != NULL);
    CHECK(test, answers(NIGHT, none, MONEY_OUTCOME_REFUSED, "use set_cost for it."));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
    CHECK(test, answers(NIGHT, one, MONEY_OUTCOME_READ, "\"Ushers\", event \"Gala\" (11111111):"));
    CHECK(test, done(NIGHT, one_yes, 4));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 1);
}

static void t_optional_vat_uses_entry_or_rate_never_zero(ctest_t *test) {
    const char *missing = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"Lights\",\"amount\":20}]";
    const char *from_rate = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":60}]";
    const char *from_entry = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":72}]";
    CHECK(test, setup_base());
    CHECK(test, answers(NIGHT, missing, MONEY_OUTCOME_REFUSED, "\"Lights\": vat is not known"));
    CHECK(test, done(RATE, "\"line\":\"DJ\",\"from\":\"2026-11-01\",\"amount\":50,\"vat\":20", 1));
    CHECK(test, answers(NIGHT, from_rate, MONEY_OUTCOME_READ, "VAT 20.00 %"));
    CHECK(test, done(NIGHT, from_rate, 6));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[0].said.vat, 2000);
    CHECK(test, done(NIGHT, from_entry, 7));
    CHECK_EQ_U64(test, ask_money_bench_costs()->entry[1].said.vat, 2000);
}

static size_t build_many(char *buffer, size_t cap, uint32_t count) {
    size_t used = (size_t)snprintf(buffer, cap, "\"date\":\"2026-11-06\",\"costs\":[");
    for (uint32_t index = 0; index < count; index++) {
        used += (size_t)snprintf(buffer + used, cap - used, "%s{\"line\":\"Line %02u\",\"amount\":%u,\"vat\":0}",
                                 index == 0 ? "" : ",", index, index + 1u);
    }
    return used + (size_t)snprintf(buffer + used, cap - used, "]");
}

static bool add_twelve_lines(void) {
    char args[128];
    if (!ask_money_bench_reset()) return false;
    ask_money_bench_took("2026-11-06");
    for (uint32_t index = 0; index < TWELVE; index++) {
        (void)snprintf(args, sizeof args, "\"name\":\"Line %02u\",\"how\":\"per_night\"", index);
        if (!done(ADD, args, index)) return false;
    }
    return true;
}

static void t_twelve_rows_fit_and_thirteen_are_refused(ctest_t *test) {
    static char twelve[ARGUMENTS_MAX];
    static char thirteen[ARGUMENTS_MAX];
    CHECK(test, add_twelve_lines());
    (void)build_many(twelve, sizeof twelve, TWELVE);
    (void)build_many(thirteen, sizeof thirteen, TWELVE + 1u);
    CHECK(test, answers(NIGHT, twelve, MONEY_OUTCOME_READ, "Total change: +78.00 EUR without VAT."));
    CHECK(test, strlen(said) <= ASK_MONEY_TEXT_BYTES);
    CHECK(test, done(NIGHT, twelve, TWELVE));
    CHECK_EQ_U64(test, facts, TWELVE);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, TWELVE);
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_refused, 0);
    CHECK(test, answers(NIGHT, thirteen, MONEY_OUTCOME_BAD_ARGUMENTS, "at most 12 rows"));
}

static void t_all_or_none_when_one_row_is_bad(ctest_t *test) {
    const char *bad_arg = "\"date\":\"2026-11-06\",\"costs\":["
                          "{\"line\":\"DJ\",\"amount\":10,\"vat\":0},"
                          "{\"line\":\"Lights\",\"amount\":20,\"vat\":101}],\"confirm\":true,\"seen\":2";
    const char *missing_amount = "\"date\":\"2026-11-06\",\"costs\":["
                                 "{\"line\":\"DJ\",\"amount\":10,\"vat\":0},"
                                 "{\"line\":\"Lights\",\"vat\":0}],\"confirm\":true,\"seen\":2";
    const char *bad_key = "\"date\":\"2026-11-06\",\"costs\":[{\"line\":\"DJ\",\"amount\":10,\"vat\":0,\"part\":1}]";
    CHECK(test, setup_base());
    CHECK(test, answers(NIGHT, bad_arg, MONEY_OUTCOME_BAD_ARGUMENTS, "give a number"));
    CHECK(test, answers(NIGHT, missing_amount, MONEY_OUTCOME_BAD_ARGUMENTS, "amount: required."));
    CHECK(test, answers(NIGHT, bad_key, MONEY_OUTCOME_BAD_ARGUMENTS, "unknown argument: part."));
    CHECK_EQ_U64(test, ask_money_bench_costs()->n_entries, 0);
}

CTEST_SUITE("ask_money_night_costs",
            {"look_shows_each_row_and_sum", t_look_shows_each_row_and_sum},
            {"yes_writes_changed_and_skips_unchanged", t_yes_writes_changed_and_skips_unchanged},
            {"old_or_missing_seen_is_refused", t_old_or_missing_seen_is_refused},
            {"refusals_name_the_line_and_write_nothing", t_refusals_name_the_line_and_write_nothing},
            {"night_without_income_and_reason_for_all", t_night_without_income_and_reason_for_all},
            {"two_events_refuse_per_event_and_name_set_cost", t_two_events_refuse_per_event_and_name_set_cost},
            {"optional_vat_uses_entry_or_rate_never_zero", t_optional_vat_uses_entry_or_rate_never_zero},
            {"twelve_rows_fit_and_thirteen_are_refused", t_twelve_rows_fit_and_thirteen_are_refused},
            {"all_or_none_when_one_row_is_bad", t_all_or_none_when_one_row_is_bad})
