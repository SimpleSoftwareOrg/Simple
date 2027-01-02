#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/money/money/ask_money/tests/ask_money_bench.h"
#include "systems/money/money/costs_ask_shared/costs_ask_shared.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { ARGUMENTS_MAX = 2048, MAX_TURNS = 8, TURN_BYTES = 8 };

static const int64_t call_time_us = 1801526400000000;
static const char night_uuid[] = "11111111-1111-4111-8111-111111111111";
static const char *const line_names[] = {"Clean", "DJ", "Power", "Ghost"};
static const char *const gap_keys[] = {"line-1", "line-2", "bill-3", "crew-02", "nope"};
static char arguments[ARGUMENTS_MAX];

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t written(void) {
    return ask_money_bench_costs()->last_fact + ask_money_bench_costs()->n_entries;
}

static void check_step(uint32_t before) {
    const unsigned char *payload = NULL;
    money_answered_money answered;
    uint32_t bytes = 0;
    uint32_t outputs = ask_money_bench_outputs();
    require(outputs >= 1u && outputs <= COSTS_ASK_FILL_MAX + 1u);
    require(ask_money_bench_output_kind(outputs - 1u) == MONEY_ANSWERED_MONEY);
    require(ask_money_bench_output_payload(outputs - 1u, &payload, &bytes) && bytes >= sizeof answered);
    memcpy(&answered, payload, sizeof answered);
    require(answered.text_bytes == bytes - sizeof answered && answered.text_bytes <= ASK_MONEY_TEXT_BYTES);
    require(answered.outcome >= MONEY_OUTCOME_READ && answered.outcome <= MONEY_OUTCOME_BROKEN);
    require((outputs > 1u) == (answered.outcome == MONEY_OUTCOME_CHANGED));
    require(ask_money_bench_costs()->n_refused == 0u);
    require(written() == before + outputs - 1u);
}

static void compose_fill(const uint8_t *bytes) {
    uint32_t rows = (uint32_t)(bytes[1] % 5u);
    size_t used = (size_t)snprintf(arguments, sizeof arguments, "{\"month\":\"2027-%02u\",\"costs\":[", (bytes[2] % 3u) + 1u);
    for (uint32_t index = 0; index < rows && used + 128u < sizeof arguments; index++) {
        uint8_t sel = bytes[3u + (index % 5u)];
        const char *name = line_names[sel % 4u];
        uint32_t day = (sel % 32u) + 1u;
        const char *val = (sel & 64u) != 0u ? "\"number\":2.5" : "\"amount\":15.25";
        used += (size_t)snprintf(arguments + used, sizeof arguments - used, "%s{\"line\":\"%s\"", index == 0 ? "" : ",", name);
        if ((sel & 32u) != 0u && day <= 31u)
            used += (size_t)snprintf(arguments + used, sizeof arguments - used, ",\"date\":\"2027-01-%02u\"", day);
        used += (size_t)snprintf(arguments + used, sizeof arguments - used, ",%s}", val);
    }
    (void)snprintf(arguments + used, sizeof arguments - used, "]%s%s}",
                   (bytes[0] & 64u) != 0u ? ",\"confirm\":true" : "",
                   (bytes[0] & 128u) != 0u ? ",\"seen\":0" : "");
}

static void compose_gap(const uint8_t *bytes) {
    const char *key = gap_keys[bytes[1] % 5u];
    const char *ans = (bytes[2] % 4u == 0u) ? "\"usual\":true"
                      : (bytes[2] % 4u == 1u) ? "\"answers\":[{\"place\":1,\"number\":4}]"
                      : (bytes[2] % 4u == 2u) ? "\"answers\":[{\"place\":1,\"amount\":50}]"
                                              : "\"answers\":[{\"place\":1,\"number\":0}]";
    uint32_t seen = written();
    (void)snprintf(arguments, sizeof arguments, "{\"month\":\"2027-01\",\"gap\":\"%s\",%s%s%s}", key, ans,
                   (bytes[0] & 64u) != 0u ? ",\"confirm\":true" : "",
                   (bytes[0] & 128u) != 0u ? ",\"seen\":" : "");
    if ((bytes[0] & 128u) != 0u) {
        size_t len = strlen(arguments);
        (void)snprintf(arguments + len - 1u, sizeof arguments - len + 1u, "%u}", (bytes[3] & 1u) != 0u ? seen : 0u);
    }
}

static void setup(void) {
    static const char clean[] = "{\"name\":\"Clean\",\"how\":\"per_hour\",\"confirm\":true,\"seen\":0}";
    static const char dj_args[] = "{\"name\":\"DJ\",\"how\":\"per_night\",\"confirm\":true,\"seen\":1}";
    static const char power[] = "{\"name\":\"Power\",\"how\":\"per_month\",\"confirm\":true,\"seen\":2}";
    static const char rate[] =
        "{\"line\":\"Clean\",\"from\":\"2027-01-10\",\"amount\":10,\"vat\":0,\"confirm\":true,\"seen\":1}";
    static const char crew[] =
        "{\"from\":\"2027-01-10\",\"lines\":[{\"line\":\"Clean\",\"number\":4}],\"confirm\":true,\"seen\":4}";
    require(ask_money_bench_reset());
    require(ask_money_bench_event(night_uuid, "2027-01-02", 23, 6) && ask_money_bench_draft(night_uuid, "One"));
    require(ask_money_bench_step(MONEY_TOOL_ADD_COST_LINE, clean, call_time_us) == EVTEST_OK);
    require(ask_money_bench_step(MONEY_TOOL_ADD_COST_LINE, dj_args, call_time_us) == EVTEST_OK);
    require(ask_money_bench_step(MONEY_TOOL_ADD_COST_LINE, power, call_time_us) == EVTEST_OK);
    require(ask_money_bench_step(MONEY_TOOL_SET_COST_RATE, rate, call_time_us) == EVTEST_OK);
    require(ask_money_bench_step(MONEY_TOOL_SET_USUAL_CREW, crew, call_time_us) == EVTEST_OK);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    setup();
    for (uint32_t turn = 0; turn < MAX_TURNS && (turn + 1u) * TURN_BYTES <= size; turn++) {
        const uint8_t *bytes = data + turn * TURN_BYTES;
        uint32_t before = written();
        uint16_t tool = (bytes[0] & 1u) != 0u ? MONEY_TOOL_FILL_COSTS : MONEY_TOOL_ANSWER_COST_GAP;
        if (tool == MONEY_TOOL_FILL_COSTS) compose_fill(bytes);
        else compose_gap(bytes);
        require(ask_money_bench_step(tool, arguments, call_time_us) == EVTEST_OK);
        check_step(before);
    }
    return 0;
}
