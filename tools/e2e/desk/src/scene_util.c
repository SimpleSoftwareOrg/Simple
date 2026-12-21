#include <string.h>

#include "tools/e2e/desk/src/scene_internal.h"

uint8_t desk_scene_u8_of(uint32_t value) {
    uint8_t out = 0u;
    uint32_t masked = value & 0xFFu;
    memcpy(&out, &masked, sizeof out);
    return out;
}

uint16_t desk_scene_u16_of(uint32_t value) {
    uint16_t out = 0u;
    uint32_t masked = value & 0xFFFFu;
    memcpy(&out, &masked, sizeof out);
    return out;
}

uint32_t desk_scene_u32_of(size_t value) {
    uint32_t out = 0u;
    size_t capped = value > UINT32_MAX ? UINT32_MAX : value;
    memcpy(&out, &capped, sizeof out);
    return out;
}

unsigned char desk_scene_byte_of(const char *text, size_t index) {
    unsigned char out = 0u;
    char raw = text[index];
    memcpy(&out, &raw, 1u);
    return out;
}

char desk_scene_char_of(unsigned char value) {
    char out = '\0';
    memcpy(&out, &value, 1u);
    return out;
}

bool desk_scene_has_raw(const void *hay, size_t hay_len, const void *needle, size_t needle_len) {
    const unsigned char *hay_bytes = hay;
    const unsigned char *needle_bytes = needle;
    if (hay_bytes == NULL || needle_bytes == NULL || needle_len == 0u || hay_len < needle_len) return false;
    for (size_t pos = 0u; pos + needle_len <= hay_len; pos++) {
        if (memcmp(hay_bytes + pos, needle_bytes, needle_len) == 0) return true;
    }
    return false;
}

bool desk_scene_has_text(const void *hay, size_t hay_len, const char *needle) {
    return needle != NULL && desk_scene_has_raw(hay, hay_len, needle, strlen(needle));
}

void desk_scene_hex_lower(const uint8_t *bytes, size_t count, char *out) {
    static const char digits[] = "0123456789abcdef";
    for (size_t idx = 0u; idx < count; idx++) {
        out[idx * 2u] = digits[(bytes[idx] >> 4u) & 0x0Fu];
        out[idx * 2u + 1u] = digits[bytes[idx] & 0x0Fu];
    }
}

bool desk_scene_parse_u64_span(core_str_t text, uint64_t *out_value) {
    uint64_t value = 0u;
    if (text.ptr == NULL || text.len == 0u || text.len > 20u) return false;
    for (size_t idx = 0u; idx < text.len; idx++) {
        unsigned char byte = desk_scene_byte_of(text.ptr, idx);
        if (byte < '0' || byte > '9') return false;
        uint64_t digit = (uint64_t)(byte - '0');
        if (value > (UINT64_MAX - digit) / 10u) return false;
        value = value * 10u + digit;
    }
    *out_value = value;
    return true;
}

static bool desk_scene_build_pattern(const char *key, const char *suffix, core_buf_t *out) {
    core_buf_put_char(out, '"');
    core_buf_put_str(out, core_str_from_cstr(key));
    core_buf_put_char(out, '"');
    core_buf_put_str(out, core_str_from_cstr(suffix));
    return !core_buf_overflow(out);
}

static bool desk_scene_find_after_key(core_str_t body, const char *key, const char *suffix, size_t *out_pos) {
    char pattern[96];
    core_buf_t built;
    size_t found;
    if (!core_buf_init(&built, pattern, sizeof pattern) || !desk_scene_build_pattern(key, suffix, &built)) return false;
    found = core_str_find(body, core_str_from_cstr(pattern));
    if (found == CORE_NPOS) return false;
    *out_pos = found + core_buf_len(&built);
    return true;
}

static bool desk_scene_json_string_char(core_str_t body, size_t *pos, unsigned char *out_byte,
                                        bool *out_quote) {
    unsigned char byte = 0u;
    if (*pos >= body.len) return false;
    byte = desk_scene_byte_of(body.ptr, (*pos)++);
    *out_quote = false;
    if (byte == '"') { *out_quote = true; return true; }
    if (byte == '\\') {
        if (*pos >= body.len) return false;
        byte = desk_scene_byte_of(body.ptr, (*pos)++);
    }
    if (byte < 0x20u || byte == 0x7Fu) return false;
    *out_byte = byte;
    return true;
}

bool desk_scene_extract_json_string(core_str_t body, const char *key, core_buf_t *out) {
    size_t pos = 0u;
    if (body.ptr == NULL || key == NULL || out == NULL) return false;
    if (!desk_scene_find_after_key(body, key, ":\"", &pos)) return false;
    while (pos < body.len) {
        unsigned char byte = 0u;
        bool quote = false;
        if (!desk_scene_json_string_char(body, &pos, &byte, &quote)) return false;
        if (quote) return true;
        core_buf_put_char(out, desk_scene_char_of(byte));
        if (core_buf_overflow(out)) return false;
    }
    return false;
}

bool desk_scene_extract_json_u64(core_str_t body, const char *key, uint64_t *out_value) {
    size_t pos = 0u;
    size_t start;
    if (body.ptr == NULL || key == NULL || out_value == NULL) return false;
    if (!desk_scene_find_after_key(body, key, ":", &pos)) return false;
    start = pos;
    while (pos < body.len) {
        unsigned char byte = desk_scene_byte_of(body.ptr, pos);
        if (byte < '0' || byte > '9') break;
        pos++;
    }
    return desk_scene_parse_u64_span((core_str_t){body.ptr + start, pos - start}, out_value);
}

bool desk_scene_extract_json_bool(core_str_t body, const char *key, bool *out_value) {
    size_t pos = 0u;
    if (body.ptr == NULL || key == NULL || out_value == NULL) return false;
    if (!desk_scene_find_after_key(body, key, ":", &pos)) return false;
    if (body.len - pos >= 4u && memcmp(body.ptr + pos, "true", 4u) == 0) {
        *out_value = true;
        return true;
    }
    if (body.len - pos >= 5u && memcmp(body.ptr + pos, "false", 5u) == 0) {
        *out_value = false;
        return true;
    }
    return false;
}

uint32_t desk_scene_request_id(core_str_t body) {
    uint64_t value = 0u;
    if (!desk_scene_extract_json_u64(body, "id", &value) || value > UINT32_MAX) return 1u;
    return desk_scene_u32_of((size_t)value);
}

static bool desk_scene_qcode_bounds(core_str_t line, size_t *out_start, size_t *out_end) {
    static const char marker[] = "\"type\":\"qcode\",\"data\":\"";
    size_t found = core_str_find(line, core_str_from_cstr(marker));
    size_t start;
    size_t end;
    if (found == CORE_NPOS) return false;
    start = found + sizeof marker - 1u;
    end = start;
    while (end < line.len && desk_scene_byte_of(line.ptr, end) != '"') end++;
    if (end == start || end >= line.len) return false;
    *out_start = start;
    *out_end = end;
    return true;
}

static bool desk_scene_down_flag(core_str_t line, size_t end, unsigned char *out_flag) {
    static const char marker[] = "\"down\":";
    size_t found = core_str_find((core_str_t){line.ptr + end, line.len - end},
                                 core_str_from_cstr(marker));
    size_t pos;
    unsigned char flag;
    if (found == CORE_NPOS) return false;
    pos = end + found + sizeof marker - 1u;
    if (pos >= line.len) return false;
    flag = desk_scene_byte_of(line.ptr, pos);
    if (flag != 't' && flag != 'f') return false;
    *out_flag = flag;
    return true;
}

static bool desk_scene_append_key_token(core_str_t line, core_buf_t *out) {
    size_t start = 0u;
    size_t end = 0u;
    unsigned char flag = 0u;
    if (!desk_scene_qcode_bounds(line, &start, &end)) return false;
    if (!desk_scene_down_flag(line, end, &flag)) return false;
    core_buf_put(out, line.ptr + start, end - start);
    core_buf_put_char(out, ':');
    core_buf_put_char(out, flag == 't' ? '1' : '0');
    core_buf_put_char(out, ';');
    return !core_buf_overflow(out);
}

typedef struct desk_scene_key_walk {
    uint32_t current;
    bool inside;
    bool active;
} desk_scene_key_walk;

static bool desk_scene_line_is_key(core_str_t line) {
    return core_str_find(line, core_str_from_cstr("\"type\":\"qcode\",\"data\":\"")) != CORE_NPOS;
}

static void desk_scene_take_record_line(core_str_t record, size_t *pos, core_str_t *out_line) {
    size_t start = *pos;
    size_t end;
    while (*pos < record.len && desk_scene_byte_of(record.ptr, *pos) != '\n') (*pos)++;
    end = *pos;
    if (*pos < record.len) (*pos)++;
    *out_line = (core_str_t){record.ptr + start, end - start};
}

static bool desk_scene_note_key_line(desk_scene_key_walk *walk, bool is_key, uint32_t run_index) {
    if (is_key && !walk->inside) {
        walk->inside = true;
        walk->active = walk->current == run_index;
    } else if (!is_key && walk->inside) {
        if (walk->active) return true;
        walk->inside = false;
        walk->active = false;
        walk->current++;
    }
    return false;
}

bool desk_scene_extract_key_run(core_str_t record, uint32_t run_index, core_buf_t *out) {
    desk_scene_key_walk walk = {0};
    size_t pos = 0u;
    if (record.ptr == NULL || out == NULL) return false;
    while (pos < record.len) {
        core_str_t line;
        bool is_key;
        desk_scene_take_record_line(record, &pos, &line);
        is_key = desk_scene_line_is_key(line);
        if (desk_scene_note_key_line(&walk, is_key, run_index)) return true;
        if (is_key && walk.active && !desk_scene_append_key_token(line, out)) return false;
    }
    return walk.inside && walk.active;
}

bool desk_scene_build_renew_reply(core_str_t request_body, core_buf_t *out) {
    static const char inner[] = "{\"status\":\"ok\",\"lease_end_utc\":1800100000}";
    if (out == NULL) return false;
    return desk_scene_build_club_reply(desk_scene_request_id(request_body),
                                       core_str_from_cstr(inner), false, out);
}
