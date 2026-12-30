#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/jpull/jpull.h"
#include "systems/desk/shared/key_plan/key_plan.h"
#include "systems/desk/work/content_bind/src/cbind_internal.h"

enum { KEY_TEXT_DEPTH_MAX = 2 };

typedef struct cbind_name_row {
    const char *name;
    uint8_t code;
} cbind_name_row;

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

static uint32_t cbind_text_steps(uint32_t code_point, key_plan_step steps[KEY_PLAN_STEPS_MAX]) {
    return key_plan_goes_in(code_point) ? key_plan_code_point(code_point, steps) : 0u;
}

static uint32_t cbind_advance_char(const unsigned char *ptr, size_t left, uint32_t *events, uint32_t *bad) {
    key_plan_step steps[KEY_PLAN_STEPS_MAX];
    uint32_t code_point = 0u;
    uint32_t used = key_plan_decode(ptr, left, &code_point);
    uint32_t count = used == 0u ? 0u : cbind_text_steps(code_point, steps);
    *events += count;
    if (count == 0u) *bad += 1u;
    return used == 0u ? 1u : used;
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

__attribute__((noinline)) static bool cbind_decoded_key_at(core_str_t decoded, uint32_t key_index,
                                 uint16_t *out_key_code, uint8_t *out_pressed) {
    key_plan_step steps[KEY_PLAN_STEPS_MAX];
    uint32_t cursor = 0u;
    size_t pos = 0u;
    while (pos < decoded.len) {
        uint32_t code_point = 0u;
        uint32_t used = key_plan_decode((const unsigned char *)decoded.ptr + pos, decoded.len - pos, &code_point);
        uint32_t count = used == 0u ? 0u : cbind_text_steps(code_point, steps);
        if (count == 0u) return false;
        if (key_index - cursor < count) {
            *out_key_code = steps[key_index - cursor].key_code;
            *out_pressed = steps[key_index - cursor].pressed;
            return true;
        }
        cursor += count;
        pos += used;
    }
    return false;
}

static bool cbind_key_query_ok(const cbind_key_query *query) {
    if (query == NULL || query->slice == NULL || query->scratch == NULL) return false;
    if (query->scratch_cap < WORK_CONTENT_TEXT_MAX) return false;
    if (query->slice_len < WORK_CONTENT_QUOTES_BYTES || query->slice_len > WORK_CONTENT_TEXT_MAX) return false;
    return query->slice[0] == '"' && query->slice[query->slice_len - 1u] == '"';
}

bool cbind_blob_key_at(const cbind_key_query *query, uint16_t *out_key_code, uint8_t *out_pressed) {
    jpull_t parser;
    jpull_tok_t tok;
    jpull_tok_t end_tok;
    jpull_limits_t limits = {KEY_TEXT_DEPTH_MAX, WORK_CONTENT_TEXT_MAX, false};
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
    return byte_val == ' ' || core_ascii_visible(byte_val);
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
