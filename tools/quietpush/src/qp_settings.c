#include "tools/quietpush/quietpush.h"
#include <string.h>
static const char *const qp_default_hosts[] = {
    "fcm\\.googleapis\\.com", "updates\\.push\\.services\\.mozilla\\.com",
    "[a-z0-9-]+\\.push\\.apple\\.com", "[a-z0-9-]+\\.notify\\.windows\\.com"
};
static const char qp_bad_line[] = "a line of the settings is two words, and the first is one of home, file, line, contact, least, host";
static bool is_space(unsigned char byte) { return byte == ' ' || byte == '\t' || byte == '\r' || byte == '\v' || byte == '\f'; }
static bool scan_quoted(core_str_t line, size_t *pos, core_buf_t *word, char quote) {
    *pos += 1;
    while (*pos < line.len && line.ptr[*pos] != quote) {
        if (quote == '"' && line.ptr[*pos] == '\\' && *pos + 1 < line.len) {
            char next = line.ptr[*pos + 1];
            if (next == '"' || next == '\\') { core_buf_put_char(word, next); *pos += 2; continue; }
        }
        core_buf_put_char(word, line.ptr[*pos]);
        *pos += 1;
    }
    if (*pos >= line.len) return false;
    *pos += 1;
    return true;
}
static bool scan_word(core_str_t line, size_t *pos, core_buf_t *word) {
    while (*pos < line.len && !is_space((unsigned char)line.ptr[*pos])) {
        char curr = line.ptr[*pos];
        if (curr == '\'' || curr == '"') { if (!scan_quoted(line, pos, word, curr)) return false; }
        else if (curr == '\\') {
            if (*pos + 1 >= line.len) return false;
            core_buf_put_char(word, line.ptr[*pos + 1]);
            *pos += 2;
        } else { core_buf_put_char(word, curr); *pos += 1; }
    }
    return !core_buf_overflow(word);
}
static bool split_words(core_str_t line, char storage[2][QP_TEXT_BYTES], uint32_t *count) {
    size_t pos = 0;
    *count = 0;
    while (pos < line.len) {
        while (pos < line.len && is_space((unsigned char)line.ptr[pos])) pos += 1;
        if (pos >= line.len || line.ptr[pos] == '#') return true;
        if (*count >= 2) return false;
        core_buf_t word;
        core_buf_start(&word, storage[*count], QP_TEXT_BYTES);
        if (!scan_word(line, &pos, &word)) return false;
        *count += 1;
    }
    return true;
}
static bool compile_rule(qp_rule_list *list, core_str_t pattern, bool is_host) {
    linematch_options opts = {.spelling = LINEMATCH_EXTENDED, .whole_line = is_host};
    if (list->count >= QP_RULES_MOST || linematch_compile(pattern, &opts, &list->rules[list->count]) != LINEMATCH_GOOD) return false;
    list->count += 1;
    return true;
}
static bool copy_field(char dst[QP_PATH_BYTES], core_str_t src, bool *flag) {
    if (src.len >= QP_PATH_BYTES) return false;
    memcpy(dst, src.ptr, src.len);
    dst[src.len] = '\0';
    *flag = true;
    return true;
}
static bool fail_msg(core_buf_t *err, const char *msg) { core_buf_put_str(err, core_str_from_cstr(msg)); return false; }
static bool apply_pair(qp_settings *out, core_str_t key, core_str_t val, core_buf_t *err) {
    if (core_str_eq(key, core_str_from_cstr("home"))) return copy_field(out->home, val, &out->has_home);
    if (core_str_eq(key, core_str_from_cstr("file"))) return copy_field(out->file, val, &out->has_file);
    if (core_str_eq(key, core_str_from_cstr("contact"))) return copy_field(out->contact, val, &out->has_contact);
    if (core_str_eq(key, core_str_from_cstr("least"))) return qp_parse_float(val, &out->least);
    if (core_str_eq(key, core_str_from_cstr("line"))) return compile_rule(&out->lines, val, false) || fail_msg(err, "bad line pattern");
    if (core_str_eq(key, core_str_from_cstr("host"))) return compile_rule(&out->hosts, val, true) || fail_msg(err, "bad host pattern");
    return fail_msg(err, qp_bad_line);
}
static bool finish_settings(qp_settings *out, core_buf_t *err) {
    size_t idx;
    if (!out->has_home) return fail_msg(err, "the settings need a line home");
    if (!out->has_contact) return fail_msg(err, "the settings need a line contact");
    if (out->lines.count == 0) return fail_msg(err, "the settings need a line `line`");
    if (out->hosts.count == 0) {
        for (idx = 0; idx < sizeof qp_default_hosts / sizeof qp_default_hosts[0]; idx += 1) {
            if (!compile_rule(&out->hosts, core_str_from_cstr(qp_default_hosts[idx]), true)) return false;
        }
    }
    return true;
}
bool qp_parse_settings(core_str_t text, qp_state *state, core_buf_t *err) {
    core_str_t rest = text;
    memset(&state->settings, 0, sizeof state->settings);
    state->settings.least = QP_LEAST_SECONDS;
    if (!qp_utf8_valid(text)) return fail_msg(err, "settings are not valid UTF-8");
    while (rest.len > 0) {
        core_str_t line;
        uint32_t count = 0;
        core_str_halve(rest, core_str_from_cstr("\n"), &line, &rest);
        if (line.len > 0 && line.ptr[line.len - 1] == '\r') line.len -= 1;
        if (!split_words(line, state->word_buf, &count)) return fail_msg(err, qp_bad_line);
        if (count == 0) continue;
        if (count != 2 || !apply_pair(&state->settings, core_str_from_cstr(state->word_buf[0]), core_str_from_cstr(state->word_buf[1]), err)) {
            return core_buf_len(err) > 0 ? false : fail_msg(err, qp_bad_line);
        }
    }
    return finish_settings(&state->settings, err);
}
bool qp_match_line(const qp_rule_list *list, core_str_t line, linematch_memory *mem) {
    uint32_t idx;
    linematch_line item = {.text = line, .from = 0};
    for (idx = 0; idx < list->count; idx += 1) { if (linematch_find(&list->rules[idx], item, mem)) return true; }
    return false;
}
