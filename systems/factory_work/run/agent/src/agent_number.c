#include <stdbool.h>
#include <stdint.h>

#include "systems/factory_work/run/agent/src/agent_inner.h"

enum {
    AGENT_DECIMAL = 10,
    AGENT_MICRO_DIGITS = 6,
    AGENT_POWER_MAX = 400,
    AGENT_EXPONENT_MAX = 999,
    AGENT_STATUS_MAX = 65535
};

static const uint64_t agent_mantissa_cap = 100000000000000000u;

bool agent_number_open(agent_scan *scan, unsigned char byte) {
    scan->number = 0;
    scan->power = 0;
    scan->exponent = 0;
    scan->negative = byte == '-' ? 1u : 0u;
    scan->exp_negative = 0;
    scan->number_phase = AGENT_NUMBER_INT;
    scan->lex = AGENT_LEX_NUMBER;
    return byte == '-' ? true : agent_on_number(scan, byte);
}

static void agent_mantissa(agent_scan *scan, unsigned char byte) {
    bool fraction = scan->number_phase == AGENT_NUMBER_FRAC;
    if (scan->number < agent_mantissa_cap) {
        scan->number = scan->number * AGENT_DECIMAL + ((uint64_t)byte - '0');
        if (fraction && scan->power > -AGENT_POWER_MAX) scan->power--;
        return;
    }
    if (!fraction && scan->power < AGENT_POWER_MAX) scan->power++;
}

static void agent_exponent(agent_scan *scan, unsigned char byte) {
    uint32_t next = (uint32_t)scan->exponent * AGENT_DECIMAL + ((uint32_t)byte - '0');
    scan->exponent = (next > AGENT_EXPONENT_MAX ? AGENT_EXPONENT_MAX : next) & UINT16_MAX;
    scan->number_phase = AGENT_NUMBER_EXP;
}

static bool agent_number_mark(agent_scan *scan, unsigned char byte) {
    uint8_t phase = scan->number_phase;
    if (byte == '.' && phase == AGENT_NUMBER_INT) {
        scan->number_phase = AGENT_NUMBER_FRAC;
        return true;
    }
    if ((byte == 'e' || byte == 'E') && phase <= AGENT_NUMBER_FRAC) {
        scan->number_phase = AGENT_NUMBER_EXP_START;
        return true;
    }
    if ((byte != '+' && byte != '-') || phase != AGENT_NUMBER_EXP_START) return false;
    scan->exp_negative = byte == '-' ? 1u : 0u;
    scan->number_phase = AGENT_NUMBER_EXP;
    return true;
}

bool agent_on_number(agent_scan *scan, unsigned char byte) {
    if (agent_digit(byte)) {
        if (scan->number_phase >= AGENT_NUMBER_EXP_START) agent_exponent(scan, byte);
        else agent_mantissa(scan, byte);
        return true;
    }
    if (agent_number_mark(scan, byte)) return true;
    agent_number_end(scan);
    return false;
}

static uint64_t agent_scaled(uint64_t value, int32_t shift) {
    for (; shift < 0 && value != 0u; shift++) value /= AGENT_DECIMAL;
    for (; shift > 0 && value != 0u; shift--) {
        if (value > UINT64_MAX / AGENT_DECIMAL) return UINT64_MAX;
        value *= AGENT_DECIMAL;
    }
    return value;
}

static uint64_t agent_value(const agent_scan *scan, int32_t extra) {
    int32_t shift = scan->power + extra;
    if (scan->negative != 0u) return 0;
    shift += scan->exp_negative != 0u ? -(int32_t)scan->exponent : (int32_t)scan->exponent;
    return agent_scaled(scan->number, shift);
}

void agent_number_end(agent_scan *scan) {
    uint8_t target = scan->target;
    if (target >= AGENT_TARGET_INPUT && target <= AGENT_TARGET_CACHE_WRITE) {
        scan->tokens[target - AGENT_TARGET_INPUT] = agent_value(scan, 0);
    } else if (target == AGENT_TARGET_COST) {
        scan->cost_micro = agent_value(scan, AGENT_MICRO_DIGITS);
        scan->has_cost = 1;
    } else if (target == AGENT_TARGET_ERROR_STATUS) {
        uint64_t status = agent_value(scan, 0);
        scan->status = (status > AGENT_STATUS_MAX ? AGENT_STATUS_MAX : status) & UINT16_MAX;
    }
    agent_after_value(scan);
}

bool agent_on_word(agent_scan *scan, unsigned char byte) {
    if (byte >= 'a' && byte <= 'z') return true;
    agent_after_value(scan);
    return false;
}
