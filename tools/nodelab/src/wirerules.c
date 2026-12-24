#include "tools/nodelab/wirerules.h"

#include <stdbool.h>
#include <string.h>

#include "lib/base/core/parse.h"

enum { WIRE_LAST_NODE = 254, WIRE_MOST = 1000000000 };

const char *const wirerules_words[] = {"none", "hold", "late", "break"};
const char *const wirerules_ways[] = {"into", "from", "both"};

static bool number_of(core_str_t text, uint32_t most, uint32_t *number) {
    uint64_t value;
    if (!core_parse_u64(text, &value) || value == 0 || value > most) return false;
    *number = (uint32_t)value;
    return true;
}

static bool one_of(core_str_t text, const char *const *words, uint32_t *place) {
    for (uint32_t index = 0; index < 3; index++) {
        if (core_str_eq(text, core_str_from_cstr(words[index]))) {
            *place = index;
            return true;
        }
    }
    return false;
}

static bool rule_of(core_str_t text, wirerule *rule) {
    core_str_t word;
    core_str_t amount;
    uint32_t place;
    bool longer = core_str_split_once(text, core_str_from_cstr(" "), &word, &amount);
    if (!one_of(word, wirerules_words + WIRE_HOLD, &place)) return false;
    *rule = (wirerule){.mode = (wiremode)(place + WIRE_HOLD)};
    return rule->mode == WIRE_HOLD ? !longer : longer && number_of(amount, WIRE_MOST, &rule->amount);
}

static bool is_ruled(const wirerule *ways) {
    return ways[WIRE_INTO].mode != WIRE_NONE || ways[WIRE_FROM].mode != WIRE_NONE;
}

static bool line_of(core_str_t line, wirerules *rules) {
    core_str_t node;
    core_str_t way;
    core_str_t rest;
    uint32_t number;
    uint32_t place;
    wirerule rule;
    if (!core_str_split_once(line, core_str_from_cstr(" "), &node, &rest) || !number_of(node, WIRE_LAST_NODE, &number)) return false;
    if (!core_str_split_once(rest, core_str_from_cstr(" "), &way, &rest) || !one_of(way, wirerules_ways, &place)) return false;
    if (is_ruled(rules->table[number]) || !rule_of(rest, &rule)) return false;
    for (uint32_t index = 0; index < WIRE_WAYS; index++) {
        rules->table[number][index] = place == index || place == WIRE_WAYS ? rule : (wirerule){.mode = WIRE_NONE};
    }
    return true;
}

uint32_t wirerules_read(wirerules *rules, core_str_t text) {
    core_str_t line;
    uint32_t number = 0;
    memset(rules, 0, sizeof *rules);
    while (text.len > 0) {
        number++;
        if (!core_str_split_once(text, core_str_from_cstr("\n"), &line, &text) || !line_of(line, rules)) return number;
    }
    return 0;
}
