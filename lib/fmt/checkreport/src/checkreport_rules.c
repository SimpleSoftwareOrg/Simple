#include "lib/fmt/checkreport/src/checkreport_rules.h"

#include <stddef.h>

#include "lib/fmt/jutf8/jutf8.h"

enum { LAST_CONTROL = 0x1F, DELETE_SIGN = 0x7F, LAST_LONG_CONTROL = 0x9F };

const char *const checkreport_words[CHECKREPORT_WORDS] = {
    [CHECKREPORT_WORD_CHECK] = "check",       [CHECKREPORT_WORD_INPUT] = "input",     [CHECKREPORT_WORD_TOOL] = "tool",
    [CHECKREPORT_WORD_EXPECTED] = "expected", [CHECKREPORT_WORD_COVERED] = "covered", [CHECKREPORT_WORD_FINDS] = "finds",
    [CHECKREPORT_WORD_PROTECTED] = "protected",
    [CHECKREPORT_WORD_FIND] = "find",         [CHECKREPORT_WORD_EXAMPLE] = "example", [CHECKREPORT_WORD_RULE] = "rule",
    [CHECKREPORT_WORD_FILE] = "file",         [CHECKREPORT_WORD_END] = "end",
};

const char *const checkreport_results[CHECKREPORT_EXAMPLE_NOT_RUN + 1] = {
    [CHECKREPORT_EXAMPLE_PASSED] = "passed",
    [CHECKREPORT_EXAMPLE_FAILED] = "failed",
    [CHECKREPORT_EXAMPLE_NOT_RUN] = "not run",
};

const char *const checkreport_guards[CHECKREPORT_PROTECTED_JUDGE + 1] = {
    [CHECKREPORT_PROTECTED_NOT_SAID] = "",       [CHECKREPORT_PROTECTED_NOBODY] = "nobody",
    [CHECKREPORT_PROTECTED_READERS] = "readers", [CHECKREPORT_PROTECTED_OWNER] = "owner",
    [CHECKREPORT_PROTECTED_JUDGE] = "judge",
};

bool checkreport_is(core_str_t text, const char *wanted) {
    return core_str_eq(text, core_str_from_cstr(wanted));
}

static bool control(const unsigned char *sign) {
    if (*sign == UTF8_TWO_BYTE_LEAD_FIRST) return sign[1] <= LAST_LONG_CONTROL;
    return *sign <= LAST_CONTROL || *sign == DELETE_SIGN;
}

static bool shown(core_str_t text) {
    size_t place = 0;
    while (place < text.len) {
        const unsigned char *here = (const unsigned char *)text.ptr + place;
        size_t step = json_utf8_seq_len(here, text.len - place);
        if (step == 0 || control(here)) return false;
        place += step;
    }
    return true;
}

bool checkreport_is_text(core_str_t text) {
    return core_str_trim(text).len > 0 && shown(text);
}

bool checkreport_is_word(core_str_t text) {
    return checkreport_is_text(text) && core_str_find(text, core_str_from_cstr(" ")) == CORE_NPOS;
}

bool checkreport_is_path(core_str_t text) {
    return text.len > 0 && core_str_find(text, core_str_from_cstr("\n")) == CORE_NPOS;
}

bool checkreport_is_input(const uint8_t input[CHECKREPORT_HASH_BYTES]) {
    uint32_t any = 0;
    for (size_t place = 0; place < CHECKREPORT_HASH_BYTES; place++) any |= input[place];
    return any != 0;
}

static bool numbered(uint32_t number) {
    return number > 0 && number <= CHECKREPORT_NUMBER_MAX;
}

checkreport_reason checkreport_find_fits(const checkreport *report, uint32_t place) {
    const checkreport_find *find = &report->find[place];
    bool fits = checkreport_is_word(find->place) && checkreport_is_word(find->rule) && checkreport_is_text(find->text);
    return fits ? CHECKREPORT_FINE : CHECKREPORT_BAD_LINE;
}

checkreport_reason checkreport_example_fits(const checkreport *report, uint32_t place) {
    const checkreport_example *example = &report->example[place];
    bool known = example->result >= CHECKREPORT_EXAMPLE_PASSED && example->result <= CHECKREPORT_EXAMPLE_NOT_RUN;
    if (!known || !numbered(example->number)) return CHECKREPORT_BAD_LINE;
    for (uint32_t before = 0; before < place; before++) {
        if (report->example[before].number == example->number) return CHECKREPORT_TWICE;
    }
    return CHECKREPORT_FINE;
}

checkreport_reason checkreport_rule_fits(const checkreport *report, uint32_t place) {
    const checkreport_rule *rule = &report->rule[place];
    bool said = rule->checked ? checkreport_is_word(rule->text) : checkreport_is_text(rule->text);
    if (!said || !numbered(rule->number)) return CHECKREPORT_BAD_LINE;
    for (uint32_t before = 0; before < place; before++) {
        if (report->rule[before].number == rule->number) return CHECKREPORT_TWICE;
    }
    return CHECKREPORT_FINE;
}

checkreport_reason checkreport_file_fits(const checkreport *report, uint32_t place) {
    return checkreport_is_path(report->file[place].path) ? CHECKREPORT_FINE : CHECKREPORT_BAD_LINE;
}

checkreport_word checkreport_contradiction(const checkreport *report) {
    uint32_t lines = report->finds < CHECKREPORT_FIND_MAX ? report->finds : CHECKREPORT_FIND_MAX;
    if (report->find_count != lines) return CHECKREPORT_WORD_FINDS;
    for (uint32_t place = 0; place < report->example_count && report->finds == 0; place++) {
        if (report->example[place].result == CHECKREPORT_EXAMPLE_FAILED) return CHECKREPORT_WORD_FINDS;
    }
    return report->example_count > report->covered ? CHECKREPORT_WORD_COVERED : CHECKREPORT_WORDS;
}
