#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"
#include "systems/money/money/costs_rules/costs_rules.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { CALL_BYTES = 6, CALLS_MOST = 24, ARGUMENTS_MAX = 512, TOOLS = MONEY_TOOLS - MONEY_TOOL_ADD_COST_LINE };

static const int64_t call_time_us = 1796227200000000;

static const char *const pieces[] = {
    "\"name\":\"Lamp crew\"",         "\"name\":\"Hall\"",           "\"name\":\"\"",
    "\"line\":\"Lamp crew\"",         "\"line\":\"a\"",              "\"how\":\"per_person_night\"",
    "\"how\":\"per_month\"",          "\"how\":\"share_of_door\"",   "\"result\":\"once\"",
    "\"from\":\"2026-03-01\"",        "\"from\":\"2026-03-14\"",     "\"from\":\"1999-12-31\"",
    "\"amount\":7",                   "\"amount\":-1",               "\"amount\":1000000.01",
    "\"vat\":0",                      "\"vat\":100",                 "\"none\":true",
    "\"ends\":true",                  "\"about\":true",              "\"days\":\"fri,sat\"",
    "\"days\":\"fri,\"",              "\"kind\":\"all\"",            "\"kind\":\"Gala\"",
    "\"position\":\"Door\"",          "\"ended\":true",              "\"bar_vat\":7",
    "\"door_vat\":3.5",                   "\"reason\":\"agreed\"",       "\"paid\":\"cash\"",
    "\"lines\":[{\"line\":\"Lamp crew\",\"number\":2}]",             "\"lines\":[{}]",
    "\"lines\":[{\"line\":\"a\",\"number\":0.25},{\"line\":\"Hall\",\"number\":250000}]",
    "\"lines\":7",                    "\"person\":\"1\"",            "\"person\":\"Alex Example\"",
    "\"monthly\":true",             "\"monthly\":false",           "\"replaces\":1",                    "\"confirm\":true",            "\"confirm\":true",
    "\"date\":\"2026-03-14\"",        "\"date\":\"2026-03-13\"",       "\"month\":\"2026-03\"",
    "\"moved_from\":\"2026-03-13\"",  "\"number\":2",                "\"part\":1",
    "\"take_back\":true",            "\"estimated\":true",          "\"only_till\":true",
    "\"only_till\":false",
};

static char arguments[ARGUMENTS_MAX];

static void require(bool holds) {
    if (!holds) abort();
}

static void compose(const uint8_t *bytes, uint32_t seen) {
    size_t length = 1;
    arguments[0] = '{';
    for (uint32_t index = 1; index < CALL_BYTES; index++) {
        const char *piece = pieces[bytes[index] % (sizeof pieces / sizeof pieces[0])];
        if (strstr(arguments, piece) != NULL || length + strlen(piece) + 32u > sizeof arguments) continue;
        length += (size_t)snprintf(arguments + length, sizeof arguments - length, "%s%s", length > 1u ? "," : "", piece);
        arguments[length] = 0;
    }
    if ((bytes[0] & 128u) != 0u)
        length += (size_t)snprintf(arguments + length, sizeof arguments - length, "%s\"seen\":%u", length > 1u ? "," : "",
                                   seen);
    (void)snprintf(arguments + length, sizeof arguments - length, "}");
}

static uint32_t written(void) {
    return ask_money_bench_costs()->last_fact + ask_money_bench_costs()->n_entries;
}

static uint32_t seen_of_entries(void) {
    const costs_book *book = ask_money_bench_costs();
    return (book->n_lines != 0 ? book->line[0].fact : 0) + costs_entry_newest(book, 1);
}

static void compose_entry(const uint8_t *bytes) {
    static const char *const nights[] = {"2026-03-13", "2026-03-14"};
    (void)snprintf(arguments, sizeof arguments,
                   "{\"line\":\"Lamp crew\",\"date\":\"%s\",\"part\":%u,%s,\"confirm\":true,\"seen\":%u}",
                   nights[bytes[1] % 2u], bytes[2] % 2u,
                   bytes[3] % 4u == 0 ? "\"take_back\":true" : "\"amount\":7,\"vat\":0",
                   seen_of_entries());
}

static void check_answer(uint32_t facts_before) {
    const unsigned char *payload = NULL;
    money_answered_money answered;
    uint32_t bytes = 0;
    uint32_t outputs = ask_money_bench_outputs();
    require(outputs >= 1u && outputs <= COSTS_LINES_CAP + 1u);
    require(ask_money_bench_output_kind(outputs - 1u) == MONEY_ANSWERED_MONEY);
    require(ask_money_bench_output_payload(outputs - 1u, &payload, &bytes) && bytes >= sizeof answered);
    memcpy(&answered, payload, sizeof answered);
    require(answered.text_bytes == bytes - sizeof answered && answered.text_bytes <= ASK_MONEY_TEXT_BYTES);
    require(answered.outcome >= MONEY_OUTCOME_READ && answered.outcome <= MONEY_OUTCOME_BROKEN);
    require((outputs > 1u) == (answered.outcome == MONEY_OUTCOME_CHANGED));
    require(ask_money_bench_costs()->n_refused == 0u);
    require(written() == facts_before + outputs - 1u);
}

static void take_on(void) {
    static const char texts[] = "Alex Exampleowner@example.org";
    money_sales_night_totals totals = {.night = ask_money_bench_night("2026-03-14"), .bar_cents = 1600, .door_cents = 0};
    unsigned char bytes[sizeof(people_added) + sizeof texts - 1u];
    people_added added = {.person = BENCH_OWNER, .name_bytes = 12, .email_bytes = sizeof texts - 13u};
    memcpy(bytes, &added, sizeof added);
    memcpy(bytes + sizeof added, texts, sizeof texts - 1u);
    require(ask_money_bench_fold(MONEY_FOREIGN_PEOPLE_ADDED, bytes, sizeof bytes, true) == EVTEST_OK);
    require(ask_money_bench_fold(MONEY_SALES_NIGHT_TOTALS_SET, &totals, sizeof totals, true) == EVTEST_OK);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    require(ask_money_bench_reset());
    take_on();
    ask_money_bench_took("2026-03-13");
    ask_money_bench_took("2026-03-14");
    require(ask_money_bench_step(MONEY_TOOL_ADD_COST_LINE,
                                 "{\"name\":\"Lamp crew\",\"how\":\"per_night\",\"confirm\":true,\"seen\":0}",
                                 call_time_us) == EVTEST_OK);
    for (uint32_t turn = 0; turn < CALLS_MOST && (turn + 1u) * CALL_BYTES <= size; turn++) {
        const uint8_t *bytes = data + turn * CALL_BYTES;
        uint32_t before = written();
        uint16_t tool = (uint16_t)(MONEY_TOOL_ADD_COST_LINE + bytes[0] % TOOLS);
        compose(bytes, (bytes[0] & 64u) != 0u ? ask_money_bench_costs()->last_fact : bytes[1] % 8u);
        if (tool == MONEY_TOOL_SET_COST && (bytes[4] & 1u) != 0u) compose_entry(bytes);
        require(ask_money_bench_step(tool, arguments, call_time_us) == EVTEST_OK);
        check_answer(before);
    }
    return 0;
}
