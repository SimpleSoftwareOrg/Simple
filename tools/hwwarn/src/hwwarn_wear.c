#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "tools/hwwarn/src/hwwarn_parts.h"

enum { WORDS = 7, NUMBERS = 5, LABEL_MOST = 32 };
enum { AT_S = 0, USED, SPARE, SPARE_LEAST, ERRORS };

static bool is_label(core_str_t word) {
    if (word.len > LABEL_MOST) return false;
    for (size_t place = 0; place < word.len; place++) {
        char sign = word.ptr[place];
        if (!((sign >= 'a' && sign <= 'z') || (sign >= '0' && sign <= '9') || sign == '-')) return false;
    }
    return true;
}

static bool number_of(core_str_t word, int64_t *number) {
    uint64_t value = 0;
    *number = -1;
    if (core_str_eq(word, core_str_from_cstr("-"))) return true;
    if (!core_parse_u64(word, &value) || value > INT64_MAX) return false;
    *number = (int64_t)value;
    return true;
}

static bool read_values(core_str_t line, core_str_t *label, int64_t *values) {
    core_str_t words[WORDS];
    if (hwwarn_split(line, words, WORDS) != WORDS) return false;
    if (!core_str_eq(words[0], core_str_from_cstr("disk")) || !is_label(words[1])) return false;
    for (uint32_t place = 0; place < NUMBERS; place++) {
        if (!number_of(words[place + 2], &values[place])) return false;
    }
    *label = words[1];
    return values[AT_S] >= 0;
}

static hwwarn_wear *wear_of(hwwarn *warn, core_str_t label) {
    for (uint32_t place = 0; place < warn->wear_count; place++) {
        if (core_str_eq(warn->wears[place].label, label)) return &warn->wears[place];
    }
    if (warn->wear_count == HWWARN_WEARS) return NULL;
    warn->wears[warn->wear_count].label = label;
    return &warn->wears[warn->wear_count++];
}

static void look_at(hwwarn_wear *wear, const int64_t *values) {
    harmrule_wear_rule rule = harmrule_wear_usual();
    harmrule_wear_sample sample = {(uint64_t)values[AT_S], values[USED], values[SPARE], values[SPARE_LEAST], values[ERRORS]};
    harmrule_answer answer = harmrule_wear_look(&rule, &wear->state, &sample);
    if (answer.verdict != wear->answer.verdict) wear->since_ms = sample.at_s * HWWARN_SECOND_MS;
    wear->answer = answer;
    wear->at_s = sample.at_s;
    if (sample.used >= 0) wear->known_s = sample.at_s;
}

static bool take_wear(hwwarn *warn, core_str_t line) {
    int64_t values[NUMBERS];
    core_str_t label;
    hwwarn_wear *wear;
    if (line.ptr[line.len - 1] != '\n') return false;
    line.len--;
    if (!read_values(line, &label, values) || (uint64_t)values[AT_S] > warn->now_ms / HWWARN_SECOND_MS) return false;
    wear = wear_of(warn, label);
    if (wear == NULL) return false;
    if ((uint64_t)values[AT_S] < wear->at_s) return false;
    look_at(wear, values);
    return true;
}

bool hwwarn_wear_read(hwwarn *warn) {
    core_str_t rest = warn->wear_text;
    while (rest.len > 0) {
        if (!take_wear(warn, hwwarn_next_line(&rest))) warn->counts.odd_wear++;
    }
    return warn->wear_count > 0;
}
