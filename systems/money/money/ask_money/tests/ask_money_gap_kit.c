#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "systems/money/money/ask_money/tests/ask_money_gap_kit.h"

enum { GAP_KIT_ARGUMENTS_MAX = 2048, GAP_KIT_DECIMAL_BASE = 10 };

static const int64_t kit_call_time_us = 1801526400000000;
static char kit_said[ASK_MONEY_TEXT_BYTES + 1];
static char kit_whole[GAP_KIT_ARGUMENTS_MAX];
static uint8_t kit_outcome;
static uint32_t kit_facts;

static bool kit_format_ok(int wrote, size_t capacity) {
    return wrote >= 0 && (size_t)wrote < capacity;
}

static bool kit_is_digit(unsigned char byte) {
    return byte >= (unsigned char)'0' && byte <= (unsigned char)'9';
}

static void kit_keep(const unsigned char *payload, uint32_t bytes) {
    money_answered_money answered;
    size_t length = bytes > sizeof answered ? (size_t)bytes - sizeof answered : 0u;
    memcpy(&answered, payload, sizeof answered);
    kit_outcome = answered.outcome;
    if (length > ASK_MONEY_TEXT_BYTES) length = 0u;
    if (length > 0u) memcpy(kit_said, payload + sizeof answered, length);
    kit_said[length] = '\0';
}

static bool kit_read_outputs(void) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0u;
    uint32_t outputs = ask_money_bench_outputs();
    kit_said[0] = '\0';
    kit_outcome = 0u;
    kit_facts = 0u;
    for (uint32_t index = 0u; index < outputs; index++) {
        bool answer = ask_money_bench_output_kind(index) == MONEY_ANSWERED_MONEY;
        if (!answer) kit_facts++;
        else if (index + 1u != outputs) return false;
        if (answer && ask_money_bench_output_payload(index, &payload, &bytes)) kit_keep(payload, bytes);
    }
    return kit_outcome != 0u;
}

const char *gap_kit_said(void) {
    return kit_said;
}

uint32_t gap_kit_facts(void) {
    return kit_facts;
}

bool gap_kit_answers(uint16_t tool, const char *arguments, uint8_t wanted, const char *words) {
    int wrote = snprintf(kit_whole, sizeof kit_whole, "{%s}", arguments);
    if (!kit_format_ok(wrote, sizeof kit_whole)) return false;
    if (ask_money_bench_step(tool, kit_whole, kit_call_time_us) != EVTEST_OK || !kit_read_outputs()) return false;
    if (wanted != MONEY_OUTCOME_CHANGED && kit_facts != 0u) return false;
    return kit_outcome == wanted && strstr(kit_said, words) != NULL;
}

bool gap_kit_done(uint16_t tool, const char *arguments, uint32_t seen) {
    static char yes[GAP_KIT_ARGUMENTS_MAX];
    int wrote = snprintf(yes, sizeof yes, "%s,\"confirm\":true,\"seen\":%u", arguments, seen);
    if (!kit_format_ok(wrote, sizeof yes)) return false;
    return gap_kit_answers(tool, yes, MONEY_OUTCOME_CHANGED, "\nDone");
}

int64_t gap_kit_read_seen(void) {
    static const char prefix[] = "seen ";
    const char *mark = strstr(kit_said, prefix);
    int64_t value = 0;
    if (mark == NULL) return -1;
    mark += sizeof prefix - 1u;
    if (!kit_is_digit((unsigned char)*mark)) return -1;
    while (kit_is_digit((unsigned char)*mark)) {
        value = value * GAP_KIT_DECIMAL_BASE + (int64_t)((unsigned char)*mark - (unsigned char)'0');
        mark++;
    }
    return value;
}

bool gap_kit_done_seen(uint16_t tool, const char *arguments, int64_t seen) {
    static char yes[GAP_KIT_ARGUMENTS_MAX];
    int wrote = snprintf(yes, sizeof yes, "%s,\"confirm\":true,\"seen\":%lld", arguments, (long long)seen);
    if (!kit_format_ok(wrote, sizeof yes)) return false;
    return gap_kit_answers(tool, yes, MONEY_OUTCOME_CHANGED, "\nDone");
}

bool gap_kit_done_tool(uint16_t tool, const char *arguments) {
    if (!gap_kit_answers(tool, arguments, MONEY_OUTCOME_READ, "seen ")) return false;
    return gap_kit_done_seen(tool, arguments, gap_kit_read_seen());
}
