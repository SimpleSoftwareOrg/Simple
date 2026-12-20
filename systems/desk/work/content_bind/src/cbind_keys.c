#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "systems/desk/work/content_bind/src/cbind_internal.h"

typedef struct cbind_ascii_row {
    uint8_t char_code;
    uint8_t key_code;
    uint8_t shift;
    uint8_t reserved;
} cbind_ascii_row;

typedef struct cbind_name_row {
    const char *name;
    uint8_t code;
} cbind_name_row;

static const cbind_ascii_row cbind_punct_rows[] = {
    {' ', GUEST_KEY_SPACE, 0, 0},       {'\n', GUEST_KEY_ENTER, 0, 0},     {'\t', GUEST_KEY_TAB, 0, 0},
    {'-', GUEST_KEY_MINUS, 0, 0},       {'_', GUEST_KEY_MINUS, 1, 0},      {'=', GUEST_KEY_EQUAL, 0, 0},
    {'+', GUEST_KEY_EQUAL, 1, 0},       {'[', GUEST_KEY_LBRACKET, 0, 0},   {'{', GUEST_KEY_LBRACKET, 1, 0},
    {']', GUEST_KEY_RBRACKET, 0, 0},    {'}', GUEST_KEY_RBRACKET, 1, 0},   {'\\', GUEST_KEY_BACKSLASH, 0, 0},
    {'|', GUEST_KEY_BACKSLASH, 1, 0},   {';', GUEST_KEY_SEMICOLON, 0, 0},  {':', GUEST_KEY_SEMICOLON, 1, 0},
    {'\'', GUEST_KEY_APOSTROPHE, 0, 0}, {'"', GUEST_KEY_APOSTROPHE, 1, 0}, {'`', GUEST_KEY_GRAVE, 0, 0},
    {'~', GUEST_KEY_GRAVE, 1, 0},       {',', GUEST_KEY_COMMA, 0, 0},      {'<', GUEST_KEY_COMMA, 1, 0},
    {'.', GUEST_KEY_PERIOD, 0, 0},      {'>', GUEST_KEY_PERIOD, 1, 0},     {'/', GUEST_KEY_SLASH, 0, 0},
    {'?', GUEST_KEY_SLASH, 1, 0},       {'!', GUEST_KEY_1, 1, 0},          {'@', GUEST_KEY_2, 1, 0},
    {'#', GUEST_KEY_3, 1, 0},           {'$', GUEST_KEY_4, 1, 0},          {'%', GUEST_KEY_5, 1, 0},
    {'^', GUEST_KEY_6, 1, 0},           {'&', GUEST_KEY_7, 1, 0},          {'*', GUEST_KEY_8, 1, 0},
    {'(', GUEST_KEY_9, 1, 0},           {')', GUEST_KEY_0, 1, 0},
};

static const cbind_name_row cbind_field_rows[] = {
    {"title", WORK_FIELD_TITLE}, {"short_text", WORK_FIELD_SHORT_TEXT}, {"body_text", WORK_FIELD_BODY_TEXT},
    {"event_date", WORK_FIELD_EVENT_DATE}, {"event_time", WORK_FIELD_EVENT_TIME}, {"lineup", WORK_FIELD_LINEUP},
    {"dress_code", WORK_FIELD_DRESS_CODE}, {"ticket_note", WORK_FIELD_TICKET_NOTE}, {"event_url", WORK_FIELD_EVENT_URL},
};

static const cbind_name_row cbind_media_rows[] = {
    {"image_1", 1u}, {"image_2", 2u}, {"image_3", 3u}, {"image_4", 4u},
};

static uint8_t cbind_find_name(const cbind_name_row *rows, size_t count, core_str_t name) {
    if (name.ptr == NULL || name.len == 0u) return 0u;
    for (size_t idx = 0u; idx < count; idx++) {
        size_t rlen = strlen(rows[idx].name);
        if (rlen == name.len && memcmp(name.ptr, rows[idx].name, rlen) == 0) return rows[idx].code;
    }
    return 0u;
}

uint8_t cbind_field_code_of(core_str_t name) {
    return cbind_find_name(cbind_field_rows, sizeof cbind_field_rows / sizeof cbind_field_rows[0], name);
}

uint8_t cbind_media_slot_of(core_str_t name) {
    return cbind_find_name(cbind_media_rows, sizeof cbind_media_rows / sizeof cbind_media_rows[0], name);
}

static bool cbind_alpha_or_digit(uint32_t code_point, uint16_t *out_key_code, bool *out_shift) {
    if (code_point >= (uint32_t)'a' && code_point <= (uint32_t)'z') {
        *out_key_code = cbind_u16_of((uint32_t)GUEST_KEY_A + (code_point - (uint32_t)'a'));
        *out_shift = false;
        return true;
    }
    if (code_point >= (uint32_t)'A' && code_point <= (uint32_t)'Z') {
        *out_key_code = cbind_u16_of((uint32_t)GUEST_KEY_A + (code_point - (uint32_t)'A'));
        *out_shift = true;
        return true;
    }
    if (code_point >= (uint32_t)'0' && code_point <= (uint32_t)'9') {
        *out_key_code = cbind_u16_of((uint32_t)GUEST_KEY_0 + (code_point - (uint32_t)'0'));
        *out_shift = false;
        return true;
    }
    return false;
}

bool cbind_ascii_key(uint32_t code_point, uint16_t *out_key_code, bool *out_shift) {
    size_t count = sizeof cbind_punct_rows / sizeof cbind_punct_rows[0];
    if (out_key_code == NULL || out_shift == NULL) return false;
    if (cbind_alpha_or_digit(code_point, out_key_code, out_shift)) return true;
    for (size_t idx = 0u; idx < count; idx++) {
        if (cbind_punct_rows[idx].char_code == code_point) {
            *out_key_code = cbind_punct_rows[idx].key_code;
            *out_shift = cbind_punct_rows[idx].shift != 0u;
            return true;
        }
    }
    return false;
}

static bool cbind_cont_byte(unsigned char byte_val) {
    return (byte_val & 0xC0u) == 0x80u;
}

static uint32_t cbind_utf8_three(const unsigned char *bytes, uint32_t *out_cp) {
    uint32_t val;
    if (!cbind_cont_byte(bytes[1]) || !cbind_cont_byte(bytes[2])) return 0u;
    val = ((uint32_t)(bytes[0] & 0x0Fu) << 12u) | ((uint32_t)(bytes[1] & 0x3Fu) << 6u) | (uint32_t)(bytes[2] & 0x3Fu);
    if (val < 0x0800u || (val >= 0xD800u && val <= 0xDFFFu)) return 0u;
    *out_cp = val;
    return 3u;
}

static uint32_t cbind_utf8_four(const unsigned char *bytes, uint32_t *out_cp) {
    uint32_t val;
    if (!cbind_cont_byte(bytes[1]) || !cbind_cont_byte(bytes[2]) || !cbind_cont_byte(bytes[3])) return 0u;
    val = ((uint32_t)(bytes[0] & 0x07u) << 18u) | ((uint32_t)(bytes[1] & 0x3Fu) << 12u) |
          ((uint32_t)(bytes[2] & 0x3Fu) << 6u) | (uint32_t)(bytes[3] & 0x3Fu);
    if (val < 0x10000u || val > 0x10FFFFu) return 0u;
    *out_cp = val;
    return 4u;
}

static uint32_t cbind_utf8_two(const unsigned char *bytes, size_t left, uint32_t *out_cp) {
    if (left < 2u || !cbind_cont_byte(bytes[1])) return 0u;
    *out_cp = ((uint32_t)(bytes[0] & 0x1Fu) << 6u) | (uint32_t)(bytes[1] & 0x3Fu);
    return 2u;
}

static uint32_t cbind_utf8_step(const unsigned char *bytes, size_t left, uint32_t *out_cp) {
    unsigned char lead = bytes[0];
    if (lead < 0x80u) { *out_cp = lead; return 1u; }
    if (lead >= 0xC2u && lead <= 0xDFu) return cbind_utf8_two(bytes, left, out_cp);
    if (lead >= 0xE0u && lead <= 0xEFu && left >= 3u) return cbind_utf8_three(bytes, out_cp);
    if (lead >= 0xF0u && lead <= 0xF4u && left >= 4u) return cbind_utf8_four(bytes, out_cp);
    return 0u;
}

static uint32_t cbind_advance_char(const unsigned char *ptr, size_t left, uint32_t *events, uint32_t *bad) {
    uint32_t code_point = 0u;
    uint32_t step = cbind_utf8_step(ptr, left, &code_point);
    uint16_t key_code = 0u;
    bool shift = false;
    if (step == 0u) { *bad += 1u; return 1u; }
    if (!cbind_ascii_key(code_point, &key_code, &shift)) { *bad += 1u; return step; }
    *events += shift ? 4u : 2u;
    return step;
}

bool cbind_check_text(core_str_t text, uint32_t *out_key_events, uint32_t *out_untypeable) {
    size_t pos = 0u;
    uint32_t events = 0u;
    uint32_t bad = 0u;
    if (out_key_events == NULL || out_untypeable == NULL || (text.ptr == NULL && text.len > 0u)) return false;
    while (pos < text.len) {
        pos += cbind_advance_char((const unsigned char *)text.ptr + pos, text.len - pos, &events, &bad);
    }
    *out_key_events = events;
    *out_untypeable = bad;
    return bad == 0u;
}

typedef struct cbind_key_spec {
    uint16_t key_code;
    uint8_t shift;
    uint8_t pad;
    uint32_t local;
} cbind_key_spec;

static bool cbind_pick_event(const cbind_key_spec *spec, uint16_t *out_key_code, uint8_t *out_pressed) {
    if (spec->shift == 0u) {
        *out_key_code = spec->key_code;
        *out_pressed = spec->local == 0u ? 1u : 0u;
        return true;
    }
    *out_key_code = (spec->local == 0u || spec->local == 3u) ? GUEST_KEY_SHIFT : spec->key_code;
    *out_pressed = (spec->local == 0u || spec->local == 1u) ? 1u : 0u;
    return true;
}

static bool cbind_decoded_key_at(core_str_t decoded, uint32_t key_index,
                                 uint16_t *out_key_code, uint8_t *out_pressed) {
    uint32_t cursor = 0u;
    for (size_t pos = 0u; pos < decoded.len; pos++) {
        unsigned char byte_val = (unsigned char)decoded.ptr[pos];
        uint16_t key_code = 0u;
        bool shift = false;
        uint32_t span;
        if (!cbind_ascii_key(byte_val, &key_code, &shift)) return false;
        span = shift ? 4u : 2u;
        if (key_index < cursor + span) {
            cbind_key_spec spec = {key_code, shift ? 1u : 0u, 0u, key_index - cursor};
            return cbind_pick_event(&spec, out_key_code, out_pressed);
        }
        cursor += span;
    }
    return false;
}

static bool cbind_key_query_ok(const cbind_key_query *query) {
    if (query == NULL || query->slice == NULL || query->scratch == NULL) return false;
    if (query->scratch_cap < WORK_CONTENT_TEXT_MAX) return false;
    if (query->slice_len < 2u || query->slice_len > WORK_CONTENT_TEXT_MAX) return false;
    return query->slice[0] == '"' && query->slice[query->slice_len - 1u] == '"';
}

bool cbind_blob_key_at(const cbind_key_query *query, uint16_t *out_key_code, uint8_t *out_pressed) {
    jpull_t parser;
    jpull_tok_t tok;
    jpull_tok_t end_tok;
    jpull_limits_t limits = {2u, WORK_CONTENT_TEXT_MAX, false};
    if (out_key_code == NULL || out_pressed == NULL || !cbind_key_query_ok(query)) return false;
    if (!jpull_init(&parser, query->scratch, query->scratch_cap, &limits)) return false;
    if (!jpull_feed(&parser, (core_str_t){(const char *)query->slice, query->slice_len}, true)) return false;
    if (jpull_next(&parser, &tok) != JP_STRING) return false;
    if (!cbind_decoded_key_at(tok.text, query->key_index, out_key_code, out_pressed)) return false;
    return jpull_next(&parser, &end_tok) == JP_END;
}

const char *cbind_fail_reason_text(uint8_t fail_code) {
    static const char *const texts[WORK_FAIL_MAX + 1] = {
        "",
        "blob missing",
        "blob hash mismatch",
        "blob length mismatch",
        "blob too large",
        "blob fetch failed",
        "text not typeable",
        "bad content",
        "media stage failed",
        "lease lost",
    };
    return fail_code <= WORK_FAIL_MAX ? texts[fail_code] : "bad content";
}

static bool cbind_media_dir_has_dotdot(core_str_t path) {
    for (size_t idx = 0u; idx + 1u < path.len; idx++) {
        if (path.ptr[idx] == '.' && path.ptr[idx + 1u] == '.') return true;
    }
    return false;
}

static bool cbind_media_byte_ok(unsigned char byte_val) {
    uint16_t key_code = 0u;
    bool shift = false;
    return byte_val >= 0x20u && byte_val != 0x7fu && cbind_ascii_key(byte_val, &key_code, &shift);
}

bool cbind_media_dir_ok(core_str_t path) {
    if (path.ptr == NULL || path.len == 0u || path.len > WORK_MEDIA_DIR_MAX || path.ptr[0] != '/') return false;
    if (path.len > 1u && path.ptr[path.len - 1u] == '/') return false;
    if (cbind_media_dir_has_dotdot(path)) return false;
    for (size_t idx = 0u; idx < path.len; idx++) {
        if (!cbind_media_byte_ok((unsigned char)path.ptr[idx])) return false;
    }
    return true;
}
