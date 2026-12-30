#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/harmrule/harmrule.h"

enum { LOOKS = 32, FIRST_S = 100, BACK_S = 2 };

typedef struct fuzz_look {
    uint64_t time;
    uint64_t degrees;
    uint64_t used;
    uint64_t spare;
    uint64_t least;
    uint64_t errors;
} fuzz_look;

typedef struct fuzz_input {
    uint32_t bits;
    uint32_t limit;
    uint32_t back;
    uint32_t length_s;
    uint32_t gap_s;
    fuzz_look looks[LOOKS];
} fuzz_input;

static fuzz_input g_input;
static harmrule_heat_sample g_heats[LOOKS];
static harmrule_wear_sample g_wears[LOOKS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool is_near(void) {
    return g_input.bits / 2 % 2 == 1;
}

static uint64_t next_time(uint64_t before_s, uint64_t raw) {
    if (!is_near()) return raw;
    return raw % 11 == 10 ? before_s - BACK_S : before_s + raw % 11;
}

static int64_t value_of(uint64_t raw, uint64_t most) {
    return is_near() ? (int64_t)(raw % most) - 1 : (int64_t)raw;
}

static void fill_looks(void) {
    uint64_t at_s = FIRST_S;
    for (uint32_t index = 0; index < LOOKS; index++) {
        const fuzz_look *raw = &g_input.looks[index];
        at_s = next_time(at_s, raw->time);
        g_heats[index] = (harmrule_heat_sample){at_s, value_of(raw->degrees, 11)};
        g_wears[index] = (harmrule_wear_sample){at_s, value_of(raw->used, 6), value_of(raw->spare, 16), value_of(raw->least, 2),
                                                value_of(raw->errors, 9)};
    }
}

static harmrule_heat_rule heat_rule(void) {
    harmrule_heat_rule rule = {HARMRULE_DISK_HEAT, g_input.limit, g_input.back, g_input.length_s, g_input.gap_s};
    if (!is_near()) return rule;
    rule.limit %= 8;
    rule.back %= 6;
    rule.length_s %= 12;
    rule.gap_s %= 8;
    return rule;
}

static harmrule_side plain_side(const harmrule_heat_rule *rule, int64_t degrees) {
    if (degrees > rule->limit) return HARMRULE_HOT_SIDE;
    return degrees == 0 || degrees + rule->back <= rule->limit ? HARMRULE_COOL_SIDE : HARMRULE_BETWEEN;
}

static uint64_t plain_step(const harmrule_heat_rule *rule, uint32_t index) {
    const harmrule_heat_sample *later = &g_heats[index];
    const harmrule_heat_sample *earlier = later - 1;
    if (later->degrees < 0 || earlier->degrees < 0 || later->at_s < earlier->at_s) return 0;
    return later->at_s - earlier->at_s <= rule->gap_s ? later->at_s - earlier->at_s : 0;
}

static uint64_t plain_run(const harmrule_heat_rule *rule, uint32_t newest) {
    harmrule_side side = plain_side(rule, g_heats[newest].degrees);
    uint64_t sum = 0;
    for (uint32_t index = newest; index > 0; index--) {
        int64_t before = g_heats[index - 1].degrees;
        if (before >= 0 && plain_side(rule, before) != side) break;
        sum += plain_step(rule, index);
    }
    return sum;
}

static harmrule_answer plain_heat(const harmrule_heat_rule *rule, uint32_t looks) {
    harmrule_answer answer = {HARMRULE_UNKNOWN, HARMRULE_NO_CAUSE};
    for (uint32_t index = looks; index > 0; index--) {
        if (g_heats[index - 1].degrees < 0) continue;
        harmrule_side side = plain_side(rule, g_heats[index - 1].degrees);
        bool enough = plain_run(rule, index - 1) >= rule->length_s;
        answer.verdict = HARMRULE_FINE;
        if (enough && side == HARMRULE_HOT_SIDE) return (harmrule_answer){HARMRULE_HOT, rule->cause};
        if (enough && side == HARMRULE_COOL_SIDE) return answer;
    }
    return answer;
}

static bool plain_grows(uint32_t index) {
    for (uint32_t before = index; before > 0; before--) {
        if (g_wears[before - 1].errors >= 0) return g_wears[index].errors > g_wears[before - 1].errors;
    }
    return false;
}

static bool plain_again(const harmrule_wear_rule *rule, uint32_t index) {
    if (!plain_grows(index)) return false;
    for (uint32_t before = index; before > 0; before--) {
        uint64_t now_s = g_wears[index].at_s;
        uint64_t then_s = g_wears[before - 1].at_s;
        if (plain_grows(before - 1)) return now_s <= then_s || now_s - then_s <= rule->again_s;
    }
    return false;
}

static harmrule_answer plain_wear(const harmrule_wear_rule *rule, uint32_t looks) {
    harmrule_answer answer = {HARMRULE_UNKNOWN, HARMRULE_NO_CAUSE};
    for (uint32_t index = 0; index < looks; index++) {
        const harmrule_wear_sample *sample = &g_wears[index];
        bool gone = sample->spare >= 0 && sample->spare_least >= 0 && sample->spare_least >= sample->spare;
        if (gone) return (harmrule_answer){HARMRULE_FAILING, HARMRULE_SPARE};
        if (plain_again(rule, index)) return (harmrule_answer){HARMRULE_FAILING, HARMRULE_ERRORS};
        if (sample->used < 0) continue;
        answer = (harmrule_answer){HARMRULE_FINE, HARMRULE_NO_CAUSE};
        if (sample->used >= rule->used_most) answer = (harmrule_answer){HARMRULE_WEARS_OUT, HARMRULE_USED_LIFE};
    }
    return answer;
}

static void require_same(harmrule_answer answer, harmrule_answer plain) {
    require(answer.verdict == plain.verdict);
    require(answer.cause == plain.cause);
}

static void check_heat(void) {
    harmrule_heat_rule rule = heat_rule();
    harmrule_heat heat = {0};
    for (uint32_t index = 0; index < LOOKS; index++) {
        harmrule_answer answer = harmrule_heat_look(&rule, &heat, &g_heats[index]);
        require_same(answer, plain_heat(&rule, index + 1));
    }
}

static void check_wear(void) {
    harmrule_wear_rule rule = {g_input.limit, g_input.length_s};
    harmrule_wear wear = {0};
    if (is_near()) rule = (harmrule_wear_rule){g_input.limit % 6, g_input.length_s % 12};
    for (uint32_t index = 0; index < LOOKS; index++) {
        harmrule_answer answer = harmrule_wear_look(&rule, &wear, &g_wears[index]);
        require_same(answer, plain_wear(&rule, index + 1));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    fill_looks();
    if (g_input.bits % 2 == 0) check_heat();
    else check_wear();
    return 0;
}
