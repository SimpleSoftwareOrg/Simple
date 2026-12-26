#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/alarmcause/alarmcause.h"

enum {
    ASCII_SPACE_FIRST = 0x20,
    ASCII_DELETE = 0x7F
};

static void set_reason(alarmcause_reason *reason, alarmcause_reason value) {
    if (reason != NULL) *reason = value;
}

static bool is_blank(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        if (text.ptr[index] != ' ') return false;
    }
    return true;
}

static bool has_ascii_control(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < ASCII_SPACE_FIRST || byte == ASCII_DELETE) return true;
    }
    return false;
}

static bool text_ok(core_str_t text, size_t least, size_t most) {
    if (text.len < least || text.len > most) return false;
    if (text.len > 0u && text.ptr == NULL) return false;
    return !has_ascii_control(text);
}

static bool starts_other_key(core_str_t text, core_str_t allowed) {
    static const char *const keys[] = {"value=", "limit=", "version=", "question="};
    size_t count = sizeof keys / sizeof keys[0];
    for (size_t index = 0; index < count; index++) {
        core_str_t key = core_str_from_cstr(keys[index]);
        if (!core_str_eq(key, allowed) && core_str_starts_with(text, key)) return true;
    }
    return false;
}

static bool parse_version(core_str_t text, uint64_t *version) {
    if (text.len == 0u) return false;
    if (text.len > 1u && text.ptr[0] == '0') return false;
    return core_parse_u64(text, version);
}

static bool consume_key(core_str_t *rest, core_str_t key, alarmcause_reason missing, alarmcause_reason *reason) {
    if (core_str_starts_with(*rest, key)) {
        rest->ptr += key.len;
        rest->len -= key.len;
        return true;
    }
    *reason = starts_other_key(*rest, key) ? ALARMCAUSE_BAD_ORDER : missing;
    return false;
}

static alarmcause_reason parse_value_and_limit(core_str_t *rest, alarmcause_report *report) {
    core_str_t sep = core_str_from_cstr("; ");
    alarmcause_reason fault = ALARMCAUSE_OK;
    bool has_sep = false;
    if (!consume_key(rest, core_str_from_cstr("value="), ALARMCAUSE_NO_VALUE, &fault)) return fault;
    has_sep = core_str_split_once(*rest, sep, &report->value, rest);
    if (is_blank(report->value)) return ALARMCAUSE_NO_VALUE;
    if (!has_sep) return ALARMCAUSE_BAD_LIMIT;
    if (!consume_key(rest, core_str_from_cstr("limit="), ALARMCAUSE_BAD_LIMIT, &fault)) return fault;
    if (!core_str_split_once(*rest, sep, &report->limit, rest)) return ALARMCAUSE_BAD_VERSION;
    return ALARMCAUSE_OK;
}

static alarmcause_reason parse_version_and_question(core_str_t *rest, alarmcause_report *report) {
    core_str_t sep = core_str_from_cstr("; ");
    core_str_t version_text = {NULL, 0};
    alarmcause_reason fault = ALARMCAUSE_OK;
    bool has_sep = false;
    if (!consume_key(rest, core_str_from_cstr("version="), ALARMCAUSE_BAD_VERSION, &fault)) return fault;
    has_sep = core_str_split_once(*rest, sep, &version_text, rest);
    if (!parse_version(version_text, &report->version)) return ALARMCAUSE_BAD_VERSION;
    if (!has_sep) return ALARMCAUSE_NO_QUESTION;
    if (!consume_key(rest, core_str_from_cstr("question="), ALARMCAUSE_NO_QUESTION, &fault)) return fault;
    (void)core_str_split_once(*rest, sep, &report->question, &report->note);
    if (is_blank(report->question)) return ALARMCAUSE_NO_QUESTION;
    return ALARMCAUSE_OK;
}

static alarmcause_reason parse_words(core_str_t words, alarmcause_report *report) {
    core_str_t rest = words;
    alarmcause_reason fault = ALARMCAUSE_OK;
    if (words.len == 0u || words.ptr == NULL) return ALARMCAUSE_NO_VALUE;
    fault = parse_value_and_limit(&rest, report);
    if (fault != ALARMCAUSE_OK) return fault;
    return parse_version_and_question(&rest, report);
}

static bool fail_report(alarmcause_report *report, alarmcause_reason *reason, alarmcause_reason fault) {
    memset(report, 0, sizeof *report);
    set_reason(reason, fault);
    return false;
}

static bool alarm_fields_ok(const alarmline *alarm, uint64_t *key) {
    return text_ok(alarm->title, 1u, ALARMLINE_TITLE_MOST)
        && text_ok(alarm->words, 0u, ALARMLINE_WORDS_MOST)
        && alarmcause_key(alarm->kind, alarm->subject, key);
}

static void fill_report_header(const alarmline *alarm, alarmcause_report *report) {
    report->since_ms = alarm->since_ms;
    report->action = alarmcause_action_of(alarm->kind);
    report->kind = alarm->kind;
    report->subject = alarm->subject;
    report->title = alarm->title;
}

bool alarmcause_from_alarm(const alarmline *alarm, alarmcause_report *report, alarmcause_reason *reason) {
    alarmcause_reason fault = ALARMCAUSE_OK;
    if (report == NULL) {
        set_reason(reason, ALARMCAUSE_BAD_INPUT);
        return false;
    }
    if (alarm == NULL) return fail_report(report, reason, ALARMCAUSE_BAD_INPUT);
    memset(report, 0, sizeof *report);
    if (!alarm_fields_ok(alarm, &report->key)) return fail_report(report, reason, ALARMCAUSE_BAD_LINE);
    fault = parse_words(alarm->words, report);
    if (fault != ALARMCAUSE_OK) return fail_report(report, reason, fault);
    fill_report_header(alarm, report);
    set_reason(reason, ALARMCAUSE_OK);
    return true;
}

bool alarmcause_read(core_str_t line, alarmcause_report *report, alarmcause_reason *reason) {
    alarmline alarm;
    if (report == NULL) {
        set_reason(reason, ALARMCAUSE_BAD_INPUT);
        return false;
    }
    memset(report, 0, sizeof *report);
    if (!alarmline_read(line, &alarm)) return fail_report(report, reason, ALARMCAUSE_BAD_LINE);
    return alarmcause_from_alarm(&alarm, report, reason);
}
