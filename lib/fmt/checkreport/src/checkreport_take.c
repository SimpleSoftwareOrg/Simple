#include "lib/fmt/checkreport/src/checkreport_take.h"

#include <stddef.h>

#include "lib/base/core/parse.h"

static bool split(core_str_t text, core_str_t *head, core_str_t *tail) {
    return core_str_split_once(text, core_str_from_cstr(" "), head, tail);
}

static bool split_last(core_str_t text, core_str_t *head, core_str_t *tail) {
    size_t place = text.len;
    while (place > 0 && text.ptr[place - 1u] != ' ') place--;
    if (place == 0) return false;
    *head = (core_str_t){text.ptr, place - 1u};
    *tail = (core_str_t){text.ptr + place, text.len - place};
    return true;
}

static bool take_nibble(char sign, uint32_t *nibble) {
    int value = core_parse_hex_nibble(sign);
    if (value < 0 || core_ascii_lower(sign) != sign) return false;
    *nibble = (uint32_t)value;
    return true;
}

bool checkreport_take_hash(core_str_t text, uint8_t hash[CHECKREPORT_HASH_BYTES]) {
    uint32_t high = 0;
    uint32_t low = 0;
    if (text.len != 2u * CHECKREPORT_HASH_BYTES) return false;
    for (size_t place = 0; place < CHECKREPORT_HASH_BYTES; place++) {
        if (!take_nibble(text.ptr[2u * place], &high) || !take_nibble(text.ptr[2u * place + 1u], &low)) return false;
        hash[place] = (high << 4u | low) & UINT8_MAX;
    }
    return true;
}

static bool take_number(core_str_t text, uint64_t *number) {
    return core_parse_u64(text, number) && (text.len == 1u || text.ptr[0] != '0');
}

static bool take_count(core_str_t text, uint32_t *count) {
    uint64_t number = 0;
    if (!take_number(text, &number) || number > UINT32_MAX) return false;
    *count = number & UINT32_MAX;
    return true;
}

static bool take_mark(core_str_t text, char letter, uint32_t *number) {
    return text.len > 1u && text.ptr[0] == letter && take_count((core_str_t){text.ptr + 1, text.len - 1u}, number);
}

static bool take_guard(core_str_t text, checkreport *report) {
    for (checkreport_protected guard = CHECKREPORT_PROTECTED_NOBODY; guard <= CHECKREPORT_PROTECTED_JUDGE; guard++) {
        if (checkreport_is(text, checkreport_guards[guard])) report->protected_by = guard;
    }
    return report->protected_by != CHECKREPORT_PROTECTED_NOT_SAID;
}

static bool single_fits(core_str_t rest, checkreport_word word, checkreport *report) {
    switch (word) {
    case CHECKREPORT_WORD_CHECK: report->check = rest; return checkreport_is_word(rest);
    case CHECKREPORT_WORD_TOOL: report->tool = rest; return checkreport_is_text(rest);
    case CHECKREPORT_WORD_INPUT: return checkreport_take_hash(rest, report->input) && checkreport_is_input(report->input);
    case CHECKREPORT_WORD_EXPECTED: return take_count(rest, &report->expected);
    case CHECKREPORT_WORD_COVERED: return take_count(rest, &report->covered);
    case CHECKREPORT_WORD_PROTECTED: return take_guard(rest, report);
    default: return take_count(rest, &report->finds);
    }
}

checkreport_reason checkreport_take_single(core_str_t rest, checkreport_word word, checkreport *report) {
    return single_fits(rest, word, report) ? CHECKREPORT_FINE : CHECKREPORT_BAD_LINE;
}

static checkreport_reason keep(checkreport_reason reason, uint32_t *count) {
    if (reason == CHECKREPORT_FINE) (*count)++;
    return reason;
}

static checkreport_reason take_find(core_str_t rest, checkreport *report, uint32_t line) {
    if (report->find_count == CHECKREPORT_FIND_MAX) return CHECKREPORT_TOO_MANY;
    checkreport_find *find = &report->find[report->find_count];
    find->line = line;
    if (!split(rest, &find->place, &rest) || !split(rest, &find->rule, &find->text)) return CHECKREPORT_BAD_LINE;
    return keep(checkreport_find_fits(report, report->find_count), &report->find_count);
}

static checkreport_reason take_example(core_str_t rest, checkreport *report, uint32_t line) {
    core_str_t mark;
    if (report->example_count == CHECKREPORT_EXAMPLE_MAX) return CHECKREPORT_TOO_MANY;
    checkreport_example *example = &report->example[report->example_count];
    example->line = line;
    if (!split(rest, &mark, &rest) || !take_mark(mark, 'X', &example->number)) return CHECKREPORT_BAD_LINE;
    for (checkreport_result result = CHECKREPORT_EXAMPLE_PASSED; result <= CHECKREPORT_EXAMPLE_NOT_RUN; result++) {
        if (checkreport_is(rest, checkreport_results[result])) example->result = result;
    }
    return keep(checkreport_example_fits(report, report->example_count), &report->example_count);
}

static checkreport_reason take_rule(core_str_t rest, checkreport *report, uint32_t line) {
    core_str_t mark;
    core_str_t word;
    if (report->rule_count == CHECKREPORT_RULE_MAX) return CHECKREPORT_TOO_MANY;
    checkreport_rule *rule = &report->rule[report->rule_count];
    rule->line = line;
    if (!split(rest, &mark, &rest) || !take_mark(mark, 'R', &rule->number)) return CHECKREPORT_BAD_LINE;
    if (!split(rest, &word, &rule->text)) return CHECKREPORT_BAD_LINE;
    rule->checked = checkreport_is(word, "checked");
    if (!rule->checked && (!checkreport_is(word, "not") || !split(rule->text, &word, &rule->text) || !checkreport_is(word, "checked"))) {
        return CHECKREPORT_BAD_LINE;
    }
    return keep(checkreport_rule_fits(report, report->rule_count), &report->rule_count);
}

static checkreport_reason take_file(core_str_t rest, checkreport *report, uint32_t line) {
    core_str_t part;
    if (report->file_count == CHECKREPORT_FILE_MAX) return CHECKREPORT_TOO_MANY;
    checkreport_file *file = &report->file[report->file_count];
    file->line = line;
    if (!split_last(rest, &rest, &part) || !take_number(part, &file->bytes)) return CHECKREPORT_BAD_LINE;
    if (!split_last(rest, &file->path, &part) || !checkreport_take_hash(part, file->hash)) return CHECKREPORT_BAD_LINE;
    return keep(checkreport_file_fits(report, report->file_count), &report->file_count);
}

checkreport_reason checkreport_take_listed(core_str_t rest, checkreport_word word, checkreport *report, uint32_t line) {
    switch (word) {
    case CHECKREPORT_WORD_FIND: return take_find(rest, report, line);
    case CHECKREPORT_WORD_EXAMPLE: return take_example(rest, report, line);
    case CHECKREPORT_WORD_RULE: return take_rule(rest, report, line);
    default: return take_file(rest, report, line);
    }
}
