#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/tests/page_press_ask_kit.h"
#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/drv/pageserve/pageserve.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/sim/testfit/testfit.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/money/money/costs_rules/costs_rules.h"

enum {
    GAPS_EVENTS = 3,
    GAPS_SYNC_MS = 30000,
    GAPS_HTTP_BYTES = 20480,
    GAPS_MONTH_FIRST = 20605,
    GAPS_NIGHT_1 = 20610,
    GAPS_NIGHT_2 = 20617,
    GAPS_NIGHT_3 = 20624,
    GAPS_BAR_LINE = 3,
    GAPS_DOOR_LINE = 4,
    GAPS_CLEAN_LINE = 1,
    GAPS_POWER_LINE = 2,
    GAPS_ARENA_BYTES = 131072
};

static const char GAPS_ON[] = "PAGE_BLOCKS=on\nPAGE_PRESS=money\n";
static const char GAPS_LOOK[] = "/look?at=/money/2026-06/gaps&wide=412&line=38";
static const char *const gaps_days[GAPS_EVENTS] = {"2026-06-06", "2026-06-13", "2026-06-20"};
static const char *const gaps_nights[GAPS_EVENTS] = {"First June", "Second June", "Third June"};

static char gaps_http[GAPS_HTTP_BYTES];
static char gaps_body[PAGESERVE_PRESS_BODY_MAX + 64];
static unsigned char gaps_arena[GAPS_ARENA_BYTES];

static bool gaps_call(const char *arguments) {
    return keys_kit_call("caller01", "money", arguments);
}

static const char GAPS_POWER_RATE[] =
    "\"action\":\"set_cost_rate\",\"line\":\"Power\",\"from\":\"2026-06-01\",\"amount\":620,\"vat\":0,\"about\":true,"
    "\"paid\":\"bank\",\"confirm\":true,\"seen\":2";

static bool gaps_setup_lines(void) {
    static const char *const steps[] = {
        "\"action\":\"add_cost_line\",\"name\":\"Cleaning\",\"how\":\"per_hour\",\"confirm\":true,\"seen\":0",
        "\"action\":\"add_cost_line\",\"name\":\"Power\",\"how\":\"per_month\",\"confirm\":true,\"seen\":1",
        "\"action\":\"add_cost_line\",\"name\":\"Sound\",\"how\":\"per_person_night\",\"confirm\":true,\"seen\":2",
        "\"action\":\"add_cost_line\",\"name\":\"Light\",\"how\":\"per_person_night\",\"confirm\":true,\"seen\":3",
        "\"action\":\"set_cost_rate\",\"line\":\"Cleaning\",\"from\":\"2026-06-22\",\"amount\":10,\"vat\":0,\"paid\":\"cash\",\"confirm\":true,\"seen\":1",
        "\"action\":\"set_usual_crew\",\"from\":\"2026-06-22\",\"lines\":[{\"line\":\"Cleaning\",\"number\":6}],\"confirm\":true,\"seen\":5",
        GAPS_POWER_RATE,
        "\"action\":\"set_cost_rate\",\"line\":\"Sound\",\"from\":\"2026-06-01\",\"amount\":50,\"vat\":0,\"paid\":\"cash\",\"confirm\":true,\"seen\":3",
        "\"action\":\"set_cost_rate\",\"line\":\"Light\",\"from\":\"2026-06-01\",\"amount\":40,\"vat\":0,\"paid\":\"cash\",\"confirm\":true,\"seen\":4",
        "\"action\":\"set_cost_position\",\"line\":\"Sound\",\"position\":\"Sound\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":8",
        "\"action\":\"set_cost_position\",\"line\":\"Light\",\"position\":\"Light\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":9"};
    for (size_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        if (!gaps_call(steps[index])) return false;
    }
    return true;
}

static bool gaps_stage(void) {
    if (!page_ask_start(GAPS_ON)) return false;
    keys_kit_sent.days = gaps_days;
    keys_kit_sent.nights = gaps_nights;
    keys_kit_sent.events = GAPS_EVENTS;
    if (!keys_kit_call("caller01", "sync", "\"action\":\"run\"")) return false;
    if (hostsim_run_for(&clubd_kit_sim, GAPS_SYNC_MS) != HOSTSIM_RUNNING) return false;
    if (!keys_kit_call("caller01", "shifts", "\"action\":\"set_position\",\"name\":\"Sound\"")) return false;
    if (!keys_kit_call("caller01", "shifts", "\"action\":\"set_position\",\"name\":\"Light\"")) return false;
    if (!gaps_setup_lines()) return false;
    clubd_kit_sim.client_count = 0;
    return true;
}

static const costs_book *gaps_book(void) {
    uint32_t bytes = 0;
    const costs_book *book = hostsim_state(&clubd_kit_sim, CLUB_MONEY, "money.costs", &bytes);
    return bytes == sizeof *book ? book : NULL;
}

static uint16_t gaps_send_big(const char *body, size_t body_len, const char *token_name) {
    core_buf_t text;
    uint32_t client;
    if (!core_buf_init(&text, gaps_http, sizeof gaps_http)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("POST /press HTTP/1.1\r\nSec-Fetch-Site: same-origin\r\nOrigin: https://club.example.org\r\n"
                                               "Host: club.example.org\r\nContent-Type: application/json\r\nContent-Length: "));
    core_buf_put_u64(&text, body_len);
    if (token_name != NULL) core_buf_put_str(&text, core_str_from_cstr("\r\nCf-Access-Jwt-Assertion: "));
    if (token_name != NULL) core_buf_put_str(&text, hostsim_token(token_name));
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put(&text, body, body_len);
    if (core_buf_overflow(&text)) return 0;
    clubd_kit_sim.client_count = 0;
    client = hostsim_client_at(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), gaps_http, testfit_u32(core_buf_len(&text)));
    return hostsim_client_pages(&clubd_kit_sim, client) && page_kit_wait() ? page_kit_status(client) : 0;
}

static bool gaps_press_confirm(ctest_t *test, const char *body, const char *expect_ask) {
    CHECK_EQ_U64(test, page_ask_send(body, "page01"), 200);
    if (!page_kit_says("\"outcome\":\"ask\"") || !page_kit_says(expect_ask) || !page_kit_says("\"lines\":[]")) return false;
    if (!page_ask_read_number(page_ask_number)) return false;
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    return strcmp(page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}") == 0;
}

static uint32_t gaps_count_literal(const char *text, const char *needle) {
    uint32_t count = 0;
    size_t len = strlen(needle);
    const char *cursor = text;
    while ((cursor = strstr(cursor, needle)) != NULL) {
        count++;
        cursor += len;
    }
    return count;
}

static bool gaps_has_key(const char *key) {
    core_str_t text = {0};
    return clubd_screens_standard(SCREENBOOK_BLOCK, core_str_from_cstr("gap_question"), &text) &&
           core_str_find(text, core_str_from_cstr(key)) != CORE_NPOS;
}

static void gaps_fill_crew_for(ctest_t *test, const char *gap_key, const char *number_hex) {
    int written = snprintf(gaps_body, sizeof gaps_body,
                           "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"%s\","
                           "\"answers\":[{\"id\":1,\"label\":\"Sound\",\"unit\":\"people\",\"number\":\"2\",\"amount\":null},"
                           "{\"id\":2,\"label\":\"Light\",\"unit\":\"people\",\"number\":\"\",\"amount\":null}]},\"number\":\"%s\"}",
                           gap_key, number_hex);
    CHECK(test, written > 0 && (size_t)written < sizeof gaps_body);
    CHECK(test, gaps_press_confirm(test, gaps_body, "Sound on 3 nights: 2 people, 100.00 EUR each"));
}

typedef struct gaps_text_expect {
    const char *text;
    bool present;
} gaps_text_expect;

static void check_gap_document(ctest_t *test) {
    static const gaps_text_expect keys[] = {
        {"\"money.answer_cost_gap\"", true}, {"\"fields/id\"", true}, {"\"more\":\"Later\"", true},
        {"\"night_head\",\"ask_t\",\"when_t\",\"night_inc\",\"since_t\",\"about_bill\",\"suggest\",\"other_t\",\"fields\",\"zero_note\",\"save\"", true},
        {"\"field_label\"", false}, {"\"suggest_t\"", false}, {"\"text\":\"Save\"", true},
    };
    core_str_t block = {0};
    core_arena_t arena;
    const json_value_t *root = NULL;
    CHECK(test, clubd_screens_standard(SCREENBOOK_BLOCK, core_str_from_cstr("gap_question"), &block));
    CORE_ARENA_START(&arena, gaps_arena);
    CHECK(test, json_parse(&arena, block, NULL, (json_output_t){&root, NULL}) == JSON_OK);
    for (size_t index = 0; index < sizeof keys / sizeof keys[0]; index++) {
        CHECK_EQ_U64(test, gaps_has_key(keys[index].text), keys[index].present);
    }
}

static void check_gap_look(ctest_t *test) {
    static const gaps_text_expect replies[] = {
        {"\"money.answer_cost_gap\"", true}, {"\"month_day\":\"2026-06-01\"", true}, {"\"label\":\"Sound\",\"unit\":\"people\"", true},
        {"\"next\":[{\"id\":\"press\"", true}, {"\"note\":[]", true}, {"\"words\":\"Later\"", true},
        {"\"to_gaps\":\"/money/2026-06/gaps\"", false},
    };
    for (size_t index = 0; index < sizeof replies / sizeof replies[0]; index++) {
        CHECK_EQ_U64(test, page_kit_says(replies[index].text), replies[index].present);
    }
    CHECK_EQ_U64(test, gaps_count_literal(page_kit_reply, "\"next\":[{\"id\":\"press\""), 1);
}

static void t_document_draws_fields_suggestion_later_and_done(ctest_t *test) {
    check_gap_document(test);
    CHECK(test, gaps_stage());
    CHECK_EQ_U64(test, page_kit_get(GAPS_LOOK, "page01"), 200);
    check_gap_look(test);
}

static void check_clean_entry(ctest_t *test, int32_t day, int64_t cents, int64_t number) {
    const costs_entry *entry = costs_entered(gaps_book(), &(costs_place){.line = GAPS_CLEAN_LINE, .day = day});
    CHECK(test, entry != NULL);
    if (entry == NULL) return;
    CHECK_EQ_I64(test, entry->said.amount_cents, cents);
    CHECK_EQ_I64(test, entry->said.number, number);
}

static void t_line_suggestion_and_hours_are_asked_and_saved(ctest_t *test) {
    static const char usual_body[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"line-1\",\"usual\":true},"
        "\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\"}";
    static const char hours_body[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"line-1\","
        "\"answers\":[{\"id\":1,\"label\":\"Cleaning\",\"unit\":\"hours\",\"number\":\"3.5\",\"amount\":null}]},"
        "\"number\":\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\"}";
    CHECK(test, gaps_stage());
    CHECK(test, gaps_press_confirm(test, usual_body, "Cleaning on 3 nights: 6 hours, 60.00 EUR each, 180.00 EUR together"));
    check_clean_entry(test, GAPS_NIGHT_1, 6000, 24);
    CHECK(test, gaps_stage());
    CHECK(test, gaps_press_confirm(test, hours_body, "Cleaning on 3 nights: 3.5 hours, 35.00 EUR each, 105.00 EUR together"));
    check_clean_entry(test, GAPS_NIGHT_2, 3500, 14);
}

static void check_crew_entries(ctest_t *test) {
    const costs_entry *bar = costs_entered(gaps_book(), &(costs_place){.line = GAPS_BAR_LINE, .day = GAPS_NIGHT_1});
    const costs_entry *door = costs_entered(gaps_book(), &(costs_place){.line = GAPS_DOOR_LINE, .day = GAPS_NIGHT_1});
    CHECK(test, bar != NULL && bar->said.amount_cents == 10000);
    CHECK(test, door != NULL && door->said.amount_cents == 0);
}

static void check_bill_entry(ctest_t *test) {
    const costs_entry *bill = costs_entered(gaps_book(), &(costs_place){.line = GAPS_POWER_LINE, .day = GAPS_MONTH_FIRST});
    CHECK(test, bill != NULL && bill->said.amount_cents == 61540);
    CHECK_EQ_U64(test, page_kit_get(GAPS_LOOK, "page01"), 200);
    CHECK(test, page_kit_says("\"kind\":\"done\"") && page_kit_says("\"to_month\":\"/money/2026-06\""));
}

static void t_crew_bill_last_later_and_done_page_work_end_to_end(ctest_t *test) {
    static const char usual_line[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"line-1\",\"usual\":true},"
        "\"number\":\"11111111111111111111111111111111\"}";
    static const char bill_body[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"bill-2\","
        "\"answers\":[{\"id\":1,\"label\":\"Power\",\"unit\":\"money\",\"number\":null,\"amount\":61540}]},"
        "\"number\":\"22222222222222222222222222222222\"}";
    CHECK(test, gaps_stage());
    gaps_fill_crew_for(test, "crew-06", "33333333333333333333333333333333");
    check_crew_entries(test);
    CHECK(test, gaps_press_confirm(test, usual_line, "180.00 EUR together"));
    CHECK_EQ_U64(test, page_kit_get(GAPS_LOOK, "page01"), 200);
    CHECK(test, page_kit_says("\"kind\":\"bill\"") && !page_kit_says("\"to_gaps\":\"/money/2026-06/gaps\""));
    CHECK(test, gaps_press_confirm(test, bill_body, "Power for 2026-06: 615.40 EUR"));
    check_bill_entry(test);
}

static int64_t gaps_read_seen(void) {
    const char *mark = strstr(keys_kit_reply, "seen ");
    int64_t value = 0;
    if (mark == NULL) return -1;
    mark += 5;
    if (*mark < '0' || *mark > '9') return -1;
    while (*mark >= '0' && *mark <= '9') {
        if (value > (INT64_MAX - 9) / 10) return -1;
        value = value * 10 + (int64_t)(*mark - '0');
        mark++;
    }
    return value;
}

static bool gaps_confirm_usual_line(void) {
    static const char look[] = "\"action\":\"answer_cost_gap\",\"month\":\"2026-06\",\"gap\":\"line-1\",\"usual\":true";
    char confirm[192];
    int64_t seen;
    int written;
    if (!gaps_call(look)) return false;
    seen = gaps_read_seen();
    if (seen < 0) return false;
    written = snprintf(confirm, sizeof confirm, "%s,\"confirm\":true,\"seen\":%lld", look, (long long)seen);
    return written > 0 && (size_t)written < sizeof confirm && gaps_call(confirm);
}

static void t_filled_meanwhile_and_double_yes_are_refused(ctest_t *test) {
    static const char line_body[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"line-1\",\"usual\":true},"
        "\"number\":\"66666666666666666666666666666666\"}";
    static const char second_body[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"bill-2\","
        "\"answers\":[{\"id\":1,\"label\":\"Power\",\"unit\":\"money\",\"number\":null,\"amount\":61540}]},"
        "\"number\":\"77777777777777777777777777777777\"}";
    CHECK(test, gaps_stage());
    CHECK_EQ_U64(test, page_ask_send(line_body, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"ask\"") && page_ask_read_number(page_ask_number));
    CHECK(test, gaps_confirm_usual_line());
    page_ask_pass(PAGE_ASK_WAIT_MS);
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("not_done") && page_kit_says("This is filled in already."));
    CHECK(test, gaps_press_confirm(test, second_body, "Power for 2026-06: 615.40 EUR"));
    CHECK_EQ_U64(test, page_ask_yes(page_ask_number, "page01"), 200);
    CHECK(test, page_kit_says("This question is no longer open"));
}

static void t_non_owner_and_unsigned_change_nothing(ctest_t *test) {
    static const char line_body[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"line-1\",\"usual\":true},"
        "\"number\":\"88888888888888888888888888888888\"}";
    CHECK(test, gaps_stage());
    CHECK_EQ_U64(test, page_ask_send(line_body, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"Refused: only an owner can do this. Nothing changed.\"}");
    CHECK_EQ_U64(test, page_ask_send(line_body, NULL), 401);
    CHECK_EQ_U64(test, gaps_book()->n_entries, 0);
    CHECK_EQ_U64(test, page_ask_in_log(MCP_PRESS_ASKED), 0);
}

static void t_faults_blank_and_oversized_press_are_refused_and_zero_is_asked(ctest_t *test) {
    static const char bad_cell[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"line-1\","
        "\"answers\":[{\"id\":1,\"label\":\"Cleaning\",\"unit\":\"hours\",\"number\":\"abc\",\"amount\":null}]},"
        "\"number\":\"99999999999999999999999999999999\"}";
    static const char blank_crew[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"crew-06\","
        "\"answers\":[{\"id\":1,\"label\":\"Bar\",\"unit\":\"people\",\"number\":\"\",\"amount\":null}]},"
        "\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa1\"}";
    static const char zero_crew[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"crew-06\","
        "\"answers\":[{\"id\":1,\"label\":\"Bar\",\"unit\":\"people\",\"number\":\"0\",\"amount\":null}]},"
        "\"number\":\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa2\"}";
    CHECK(test, gaps_stage());
    CHECK_EQ_U64(test, page_ask_send(bad_cell, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"faults\"") && page_kit_says("\"Row 1, number\""));
    CHECK_EQ_U64(test, page_ask_send(blank_crew, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"faults\"") && page_kit_says("\"words\":\"Nothing changed yet. Please fill this in.\",\"faults\":{}"));
    CHECK_EQ_U64(test, page_ask_send(zero_crew, "page01"), 200);
    CHECK(test, page_kit_says("\"outcome\":\"ask\"") && page_kit_says("0.00 EUR"));
    memset(gaps_body, ' ', PAGESERVE_PRESS_BODY_MAX + 1u);
    gaps_body[0] = '{';
    gaps_body[PAGESERVE_PRESS_BODY_MAX] = '}';
    gaps_body[PAGESERVE_PRESS_BODY_MAX + 1u] = '\0';
    CHECK_EQ_U64(test, gaps_send_big(gaps_body, PAGESERVE_PRESS_BODY_MAX + 1u, "page01"), 413);
    CHECK_EQ_U64(test, gaps_book()->n_entries, 0);
}

static bool gaps_step_url(char out[128]) {
    const char *list_at = strstr(page_kit_reply, "\"list\":\"");
    const char *after_at = strstr(page_kit_reply, "\"after\":\"");
    if (list_at == NULL || after_at == NULL) return false;
    list_at += strlen("\"list\":\"");
    after_at += strlen("\"after\":\"");
    size_t list_len = strcspn(list_at, "\"");
    size_t after_len = strcspn(after_at, "\"");
    int written = snprintf(out, 128, "/look?at=/money/2026-06/gaps?after=%.*s.%.*s&wide=412&line=38",
                           (int)list_len, list_at, (int)after_len, after_at);
    return written > 0 && (size_t)written < 128;
}

static void check_next_gap_step(ctest_t *test, const char *url, const char *id_text, char step_url[128]) {
    CHECK_EQ_U64(test, page_kit_get(url, "page01"), 200);
    CHECK(test, page_kit_says(id_text));
    CHECK(test, page_kit_says("\"next\":[{\"id\":\"press\""));
    CHECK(test, gaps_step_url(step_url));
}

static void t_last_question_shows_to_gaps_link_without_next_button(ctest_t *test) {
    char step_url[128];
    CHECK(test, gaps_stage());
    check_next_gap_step(test, GAPS_LOOK, "\"id\":\"night-06\"", step_url);
    CHECK(test, page_kit_says("First June") && page_kit_says("\"first_day\":\"2026-06-06\""));
    check_next_gap_step(test, step_url, "\"id\":\"night-13\"", step_url);
    check_next_gap_step(test, step_url, "\"id\":\"night-20\"", step_url);
    CHECK_EQ_U64(test, page_kit_get(step_url, "page01"), 200);
    CHECK(test, page_kit_says("\"id\":\"bill-2\"") && page_kit_says("\"more\":[]"));
    CHECK(test, page_kit_says("\"to_gaps\":\"/money/2026-06/gaps\""));
}

static const costs_entry *gaps_night_entry(uint32_t line) {
    return costs_entered(gaps_book(), &(costs_place){.line = line, .day = GAPS_NIGHT_1});
}

static void t_one_night_takes_a_zero_and_keeps_an_empty_field_open(ctest_t *test) {
    static const char night_press[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"night-06\","
        "\"answers\":[{\"id\":1,\"label\":\"Sound\",\"unit\":\"people\",\"number\":\"0\",\"amount\":null},"
        "{\"id\":2,\"label\":\"Light\",\"unit\":\"people\",\"number\":\"\",\"amount\":null}]},"
        "\"number\":\"eeeeeeeeeeeeeeeeeeeeeeeeeeeeeee1\"}";
    CHECK(test, gaps_stage());
    CHECK(test, gaps_press_confirm(test, night_press, "First June"));
    CHECK(test, gaps_night_entry(GAPS_BAR_LINE) != NULL && gaps_night_entry(GAPS_BAR_LINE)->said.amount_cents == 0);
    CHECK(test, gaps_night_entry(GAPS_DOOR_LINE) == NULL);
    CHECK_EQ_U64(test, gaps_book()->n_entries, 1);
    CHECK_EQ_U64(test, page_kit_get(GAPS_LOOK, "page01"), 200);
    CHECK(test, page_kit_says("\"id\":\"night-06\"") && page_kit_says("\"label\":\"Light\""));
    CHECK(test, !page_kit_says("\"label\":\"Sound\""));
}

static bool gaps_stage_mixed_vat(void) {
    if (!page_ask_start(GAPS_ON)) return false;
    keys_kit_sent.days = gaps_days;
    keys_kit_sent.nights = gaps_nights;
    keys_kit_sent.events = 1;
    if (!keys_kit_call("caller01", "sync", "\"action\":\"run\"")) return false;
    if (hostsim_run_for(&clubd_kit_sim, GAPS_SYNC_MS) != HOSTSIM_RUNNING) return false;
    if (!keys_kit_call("caller01", "shifts", "\"action\":\"set_position\",\"name\":\"Sound\"")) return false;
    if (!keys_kit_call("caller01", "shifts", "\"action\":\"set_position\",\"name\":\"Light\"")) return false;
    return gaps_call("\"action\":\"add_cost_line\",\"name\":\"Sound\",\"how\":\"per_person_night\",\"confirm\":true,\"seen\":0") &&
           gaps_call("\"action\":\"add_cost_line\",\"name\":\"Light\",\"how\":\"per_person_night\",\"confirm\":true,\"seen\":1") &&
           gaps_call("\"action\":\"set_cost_rate\",\"line\":\"Sound\",\"from\":\"2026-06-01\",\"amount\":50,\"vat\":20,"
                     "\"paid\":\"cash\",\"confirm\":true,\"seen\":1") &&
           gaps_call("\"action\":\"set_cost_position\",\"line\":\"Sound\",\"position\":\"Sound\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":3") &&
           gaps_call("\"action\":\"set_cost_position\",\"line\":\"Light\",\"position\":\"Light\",\"from\":\"2026-06-01\",\"confirm\":true,\"seen\":2");
}

static void check_vat_entry(ctest_t *test, uint32_t line, int32_t expected_vat) {
    const costs_entry *entry = costs_entered(gaps_book(), &(costs_place){.line = line, .day = GAPS_NIGHT_1});
    CHECK(test, entry != NULL);
    if (entry != NULL) CHECK_EQ_I64(test, entry->said.vat, expected_vat);
}

static void check_crew_keeps_known_vat(ctest_t *test) {
    static const char crew_press[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"crew-06\","
        "\"answers\":[{\"id\":1,\"label\":\"Sound\",\"unit\":\"people\",\"asks_vat\":false,\"number\":\"2\",\"amount\":null,\"vat\":[]}]},"
        "\"number\":\"ddddddddddddddddddddddddddddddd1\"}";
    CHECK(test, gaps_press_confirm(test, crew_press, "VAT 20.00 %"));
    check_vat_entry(test, 1, 2000);
}

static void check_line_without_price_takes_vat(ctest_t *test) {
    static const char line_press[] =
        "{\"tap\":\"money.answer_cost_gap\",\"fields\":{\"month\":\"2026-06-01\",\"gap\":\"line-2\","
        "\"answers\":[{\"id\":1,\"label\":\"Light\",\"unit\":\"money\",\"asks_vat\":true,\"number\":null,\"amount\":4000,\"vat\":[\"9\"]}]},"
        "\"number\":\"ddddddddddddddddddddddddddddddd2\"}";
    CHECK(test, page_kit_says("\"label\":\"Light\",\"unit\":\"money\",\"asks_vat\":true"));
    CHECK(test, gaps_press_confirm(test, line_press, "VAT 9.00 %"));
    check_vat_entry(test, 2, 900);
}

static void t_row_vat_reaches_entry_and_a_line_without_price_asks(ctest_t *test) {
    CHECK(test, gaps_stage_mixed_vat());
    CHECK_EQ_U64(test, page_kit_get(GAPS_LOOK, "page01"), 200);
    CHECK(test, page_kit_says("\"id\":\"night-06\""));
    CHECK(test, page_kit_says("\"label\":\"Sound\",\"unit\":\"people\",\"asks_vat\":false"));
    CHECK(test, page_kit_says("\"@path\":\"vat\"") && !page_kit_says("/form/vat"));
    check_line_without_price_takes_vat(test);
    check_crew_keeps_known_vat(test);
}

CTEST_SUITE("page_press_gaps",
            {"document_draws_fields_suggestion_later_and_done", t_document_draws_fields_suggestion_later_and_done},
            {"line_suggestion_and_hours_are_asked_and_saved", t_line_suggestion_and_hours_are_asked_and_saved},
            {"crew_bill_last_later_and_done_page_work_end_to_end", t_crew_bill_last_later_and_done_page_work_end_to_end},
            {"filled_meanwhile_and_double_yes_are_refused", t_filled_meanwhile_and_double_yes_are_refused},
            {"non_owner_and_unsigned_change_nothing", t_non_owner_and_unsigned_change_nothing},
            {"faults_blank_and_oversized_press_are_refused_and_zero_is_asked", t_faults_blank_and_oversized_press_are_refused_and_zero_is_asked},
            {"one_night_takes_a_zero_and_keeps_an_empty_field_open", t_one_night_takes_a_zero_and_keeps_an_empty_field_open},
            {"last_question_shows_to_gaps_link_without_next_button", t_last_question_shows_to_gaps_link_without_next_button},
            {"row_vat_reaches_entry_and_a_line_without_price_asks", t_row_vat_reaches_entry_and_a_line_without_price_asks})
