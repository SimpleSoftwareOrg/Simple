#include <stddef.h>

#include "lib/fmt/checkreport/src/checkreport_rules.h"
#include "lib/fmt/sha256/sha256.h"

typedef checkreport_reason (*checkreport_fits)(const checkreport *report, uint32_t place);

static void put_word(core_buf_t *into, checkreport_word word) {
    core_buf_put_str(into, core_str_from_cstr(checkreport_words[word]));
    core_buf_put_char(into, ' ');
}

static void put_text(core_buf_t *into, core_str_t text, char after) {
    core_buf_put_str(into, text);
    core_buf_put_char(into, after);
}

static void put_number(core_buf_t *into, uint64_t number, char after) {
    core_buf_put_u64(into, number);
    core_buf_put_char(into, after);
}

static void put_hash(core_buf_t *into, const uint8_t hash[CHECKREPORT_HASH_BYTES], char after) {
    static const char signs[] = "0123456789abcdef";
    for (size_t place = 0; place < CHECKREPORT_HASH_BYTES; place++) {
        core_buf_put_char(into, signs[hash[place] >> 4]);
        core_buf_put_char(into, signs[hash[place] & 15u]);
    }
    core_buf_put_char(into, after);
}

static void put_head(core_buf_t *into, const checkreport *report) {
    core_buf_put_str(into, core_str_from_cstr("report 1\n"));
    put_word(into, CHECKREPORT_WORD_CHECK);
    put_text(into, report->check, '\n');
    put_word(into, CHECKREPORT_WORD_INPUT);
    put_hash(into, report->input, '\n');
    put_word(into, CHECKREPORT_WORD_TOOL);
    put_text(into, report->tool, '\n');
    put_word(into, CHECKREPORT_WORD_EXPECTED);
    put_number(into, report->expected, '\n');
    put_word(into, CHECKREPORT_WORD_COVERED);
    put_number(into, report->covered, '\n');
    put_word(into, CHECKREPORT_WORD_FINDS);
    put_number(into, report->finds, '\n');
    if (report->protected_by == CHECKREPORT_PROTECTED_NOT_SAID) return;
    put_word(into, CHECKREPORT_WORD_PROTECTED);
    put_text(into, core_str_from_cstr(checkreport_guards[report->protected_by]), '\n');
}

static void put_finds(core_buf_t *into, const checkreport *report) {
    for (uint32_t place = 0; place < report->find_count; place++) {
        put_word(into, CHECKREPORT_WORD_FIND);
        put_text(into, report->find[place].place, ' ');
        put_text(into, report->find[place].rule, ' ');
        put_text(into, report->find[place].text, '\n');
    }
}

static void put_examples(core_buf_t *into, const checkreport *report) {
    for (uint32_t place = 0; place < report->example_count; place++) {
        put_word(into, CHECKREPORT_WORD_EXAMPLE);
        core_buf_put_char(into, 'X');
        put_number(into, report->example[place].number, ' ');
        put_text(into, core_str_from_cstr(checkreport_results[report->example[place].result]), '\n');
    }
}

static void put_rules(core_buf_t *into, const checkreport *report) {
    for (uint32_t place = 0; place < report->rule_count; place++) {
        put_word(into, CHECKREPORT_WORD_RULE);
        core_buf_put_char(into, 'R');
        put_number(into, report->rule[place].number, ' ');
        core_buf_put_str(into, core_str_from_cstr(report->rule[place].checked ? "checked " : "not checked "));
        put_text(into, report->rule[place].text, '\n');
    }
}

static void put_files(core_buf_t *into, const checkreport *report) {
    for (uint32_t place = 0; place < report->file_count; place++) {
        put_word(into, CHECKREPORT_WORD_FILE);
        put_text(into, report->file[place].path, ' ');
        put_hash(into, report->file[place].hash, ' ');
        put_number(into, report->file[place].bytes, '\n');
    }
}

static checkreport_reason all_fit(const checkreport *report, uint32_t count, uint32_t most, checkreport_fits fits) {
    checkreport_reason reason = count > most ? CHECKREPORT_TOO_MANY : CHECKREPORT_FINE;
    for (uint32_t place = 0; place < count && reason == CHECKREPORT_FINE; place++) reason = fits(report, place);
    return reason;
}

static checkreport_reason lists_fit(const checkreport *report) {
    checkreport_reason reason = all_fit(report, report->find_count, CHECKREPORT_FIND_MAX, checkreport_find_fits);
    if (reason == CHECKREPORT_FINE) reason = all_fit(report, report->example_count, CHECKREPORT_EXAMPLE_MAX, checkreport_example_fits);
    if (reason == CHECKREPORT_FINE) reason = all_fit(report, report->rule_count, CHECKREPORT_RULE_MAX, checkreport_rule_fits);
    if (reason == CHECKREPORT_FINE) reason = all_fit(report, report->file_count, CHECKREPORT_FILE_MAX, checkreport_file_fits);
    return reason;
}

static checkreport_reason report_fits(const checkreport *report) {
    bool head = checkreport_is_word(report->check) && checkreport_is_text(report->tool) && checkreport_is_input(report->input);
    head = head && report->protected_by <= CHECKREPORT_PROTECTED_JUDGE;
    checkreport_reason reason = head ? lists_fit(report) : CHECKREPORT_BAD_LINE;
    if (reason != CHECKREPORT_FINE) return reason;
    return checkreport_contradiction(report) == CHECKREPORT_WORDS ? CHECKREPORT_FINE : CHECKREPORT_CONTRADICTION;
}

static checkreport_reason put_report(core_buf_t *into, const checkreport *report) {
    uint8_t hash[SHA256_BYTES] = {0};
    size_t before = core_buf_len(into);
    put_head(into, report);
    put_finds(into, report);
    put_examples(into, report);
    put_rules(into, report);
    put_files(into, report);
    if (core_buf_overflow(into) || !sha256_of(core_buf_cstr(into) + before, core_buf_len(into) - before, hash)) return CHECKREPORT_NO_ROOM;
    put_word(into, CHECKREPORT_WORD_END);
    put_hash(into, hash, '\n');
    if (core_buf_overflow(into)) return CHECKREPORT_NO_ROOM;
    return core_buf_len(into) - before > CHECKREPORT_BYTES ? CHECKREPORT_TOO_LONG : CHECKREPORT_FINE;
}

checkreport_reason checkreport_write(const checkreport *report, core_buf_t *into) {
    core_buf_t before = *into;
    checkreport_reason reason = report_fits(report);
    if (reason == CHECKREPORT_FINE) reason = put_report(into, report);
    if (reason == CHECKREPORT_FINE) return reason;
    core_buf_truncate(into, core_buf_len(&before));
    *into = before;
    return reason;
}
