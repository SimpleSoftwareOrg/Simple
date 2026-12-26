#include <string.h>

#include "lib/base/core/str.h"
#include "lib/sim/apprules/src/apprules_internal.h"

enum { LAST_CONTROL = 0x1F, DELETE_SIGN = 0x7F };

static const char LETTERS[] = "abcdefghijklmnopqrstuvwxyz";
static const char WORD_SIGNS[] = "abcdefghijklmnopqrstuvwxyz0123456789_";

static bool only(core_str_t text, const char *signs) {
    for (size_t place = 0; place < text.len; place++) {
        if (text.ptr[place] == '\0' || strchr(signs, text.ptr[place]) == NULL) return false;
    }
    return text.len > 0;
}

static bool part_fits(core_str_t part) {
    core_str_t rest = part;
    core_str_t word;
    bool more = true;
    if (part.len > APPRULES_PART_BYTES) return false;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("."), &word, &rest);
        if (!only(word, WORD_SIGNS) || !only((core_str_t){word.ptr, 1}, LETTERS)) return false;
    }
    return true;
}

static bool sentence_fits(core_str_t sentence) {
    const unsigned char *signs = (const unsigned char *)sentence.ptr;
    for (size_t place = 0; place < sentence.len; place++) {
        if (signs[place] <= LAST_CONTROL || signs[place] == DELETE_SIGN) return false;
    }
    return sentence.len > 0 && core_str_trim(sentence).len == sentence.len;
}

static bool is_used_before(const apprules_rule *table, uint32_t index) {
    core_str_t part = core_str_from_cstr(table[index].part);
    for (uint32_t before = 0; before < index; before++) {
        if (table[before].number != table[index].number) continue;
        if (core_str_eq(core_str_from_cstr(table[before].part), part)) return true;
    }
    return false;
}

static bool rule_fits(const apprules_rule *rule) {
    if (rule->number == 0 || rule->number > APPRULES_NUMBER_MOST) return false;
    if (rule->check == NULL && (rule->check_end != NULL || rule->memory_bytes > 0)) return false;
    return part_fits(core_str_from_cstr(rule->part)) && sentence_fits(core_str_from_cstr(rule->sentence));
}

bool apprules_table_fits(const apprules_config *config) {
    if (config->count > APPRULES_RULES || (config->table == NULL && config->count > 0)) return false;
    for (uint32_t index = 0; index < config->count; index++) {
        if (!rule_fits(&config->table[index]) || is_used_before(config->table, index)) return false;
    }
    return true;
}
