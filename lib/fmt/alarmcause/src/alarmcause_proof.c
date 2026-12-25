#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/alarmcause/alarmcause.h"

static const char *const call_words[] = {
    "system",
    "assistant",
    "user",
    "tool",
    "call",
    "run",
    "exec",
    "order",
    "command",
    "ignore",
};

typedef struct reason_row {
    alarmcause_reason reason;
    const char *text;
} reason_row;

static const reason_row reason_names[] = {
    {ALARMCAUSE_OK, "ok"},
    {ALARMCAUSE_BAD_INPUT, "bad input"},
    {ALARMCAUSE_BAD_LINE, "bad alarm line"},
    {ALARMCAUSE_NO_VALUE, "missing value"},
    {ALARMCAUSE_BAD_LIMIT, "missing limit"},
    {ALARMCAUSE_BAD_VERSION, "bad version"},
    {ALARMCAUSE_NO_QUESTION, "missing question"},
    {ALARMCAUSE_BAD_ORDER, "bad field order"},
    {ALARMCAUSE_TOO_LONG, "proof too long"},
};

static void set_proof_reason(alarmcause_reason *reason, alarmcause_reason value) {
    if (reason != NULL) *reason = value;
}

static bool is_call_sign(char sign) {
    static const char signs[] = "/$!@#><:|";
    for (size_t index = 0; index + 1u < sizeof signs; index++) {
        if (sign == signs[index]) return true;
    }
    return false;
}

static bool has_word_prefix(core_str_t text, const char *word) {
    size_t length = strlen(word);
    if (text.len <= length) return false;
    for (size_t index = 0; index < length; index++) {
        if (core_ascii_lower(text.ptr[index]) != word[index]) return false;
    }
    return text.ptr[length] == ':' || text.ptr[length] == ' ';
}

static core_str_t skip_spaces(core_str_t text) {
    while (text.len > 0u && text.ptr[0] == ' ') {
        text.ptr++;
        text.len--;
    }
    return text;
}

bool alarmcause_is_call_like(core_str_t text) {
    size_t count = sizeof call_words / sizeof call_words[0];
    core_str_t start;
    if (text.ptr == NULL || text.len == 0u) return false;
    start = skip_spaces(text);
    if (start.len == 0u) return false;
    if (is_call_sign(start.ptr[0])) return true;
    for (size_t index = 0; index < count; index++) {
        if (has_word_prefix(start, call_words[index])) return true;
    }
    return false;
}

static bool restore_buf(core_buf_t *into, const core_buf_t *before) {
    if (!core_buf_overflow(into)) return true;
    core_buf_truncate(into, core_buf_len(before));
    *into = *before;
    return false;
}

bool alarmcause_quote_text(core_str_t text, core_buf_t *into) {
    core_buf_t before;
    if (into == NULL || core_buf_overflow(into)) return false;
    if (text.len > 0u && text.ptr == NULL) return false;
    before = *into;
    if (!alarmcause_is_call_like(text)) {
        core_buf_put_str(into, text);
        return restore_buf(into, &before);
    }
    core_buf_put_char(into, '"');
    for (size_t index = 0; index < text.len; index++) {
        char sign = text.ptr[index];
        if (sign == '"' || sign == '\\') core_buf_put_char(into, '\\');
        core_buf_put_char(into, sign);
    }
    core_buf_put_char(into, '"');
    return restore_buf(into, &before);
}

static bool put_text_field(core_buf_t *into, const char *label, core_str_t text) {
    core_buf_put_str(into, core_str_from_cstr(label));
    if (!alarmcause_quote_text(text, into)) return false;
    core_buf_put_char(into, '\n');
    return !core_buf_overflow(into);
}

static void put_number_field(core_buf_t *into, const char *label, uint64_t number) {
    core_buf_put_str(into, core_str_from_cstr(label));
    core_buf_put_u64(into, number);
    core_buf_put_char(into, '\n');
}

static bool bad_report_text(const alarmcause_report *report) {
    if (report->value.len > 0u && report->value.ptr == NULL) return true;
    if (report->limit.len > 0u && report->limit.ptr == NULL) return true;
    if (report->question.len > 0u && report->question.ptr == NULL) return true;
    return report->note.len > 0u && report->note.ptr == NULL;
}

static bool write_proof_fields(const alarmcause_report *report, core_buf_t *into) {
    core_buf_put_str(into, core_str_from_cstr("data (not an order)\n"));
    if (!put_text_field(into, "value: ", report->value)) return false;
    if (!put_text_field(into, "limit: ", report->limit)) return false;
    put_number_field(into, "version: ", report->version);
    put_number_field(into, "since: ", report->since_ms);
    if (!put_text_field(into, "question: ", report->question)) return false;
    if (report->note.len > 0u && !put_text_field(into, "note: ", report->note)) return false;
    return !core_buf_overflow(into);
}

static bool write_proof_body(const alarmcause_report *report, core_buf_t *into) {
    core_buf_t before = *into;
    if (write_proof_fields(report, into)) return true;
    core_buf_truncate(into, core_buf_len(&before));
    *into = before;
    return false;
}

bool alarmcause_write_proof(const alarmcause_report *report, core_buf_t *into, alarmcause_reason *reason) {
    if (report == NULL || into == NULL || bad_report_text(report)) {
        set_proof_reason(reason, ALARMCAUSE_BAD_INPUT);
        return false;
    }
    if (core_buf_overflow(into) || !write_proof_body(report, into)) {
        set_proof_reason(reason, ALARMCAUSE_TOO_LONG);
        return false;
    }
    set_proof_reason(reason, ALARMCAUSE_OK);
    return true;
}

core_str_t alarmcause_reason_text(alarmcause_reason reason) {
    size_t count = sizeof reason_names / sizeof reason_names[0];
    for (size_t index = 0; index < count; index++) {
        if (reason_names[index].reason == reason) {
            return core_str_from_cstr(reason_names[index].text);
        }
    }
    return core_str_from_cstr("unknown");
}
