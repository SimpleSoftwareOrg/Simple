#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/drafting/src/drafting_internal.h"
#include "systems/posting/shared/posting_utf8/posting_utf8.h"

static void append_raw(drafting_text_buf *buf, const char *bytes, size_t len) {
    size_t room; size_t copy;
    if (buf->used >= buf->cap || len == 0) return;
    room = buf->cap - buf->used; copy = len < room ? len : room;
    memcpy(buf->data + buf->used, bytes, copy); buf->used += copy;
}
static void append_utf8(drafting_text_buf *buf, const char *bytes, size_t len, size_t max_len) {
    size_t safe = posting_utf8_prefix(bytes, len <= max_len ? len : max_len, buf->used < buf->cap ? buf->cap - buf->used : 0);
    if (safe > 0) append_raw(buf, bytes, safe);
}
static void begin_section(drafting_text_buf *buf) {
    if (buf->first_section) { buf->first_section = false; return; }
    append_raw(buf, "\n\n", 2u);
}
static void append_lineup(drafting_text_buf *buf, const char *djs, size_t len) {
    size_t safe = posting_utf8_prefix(djs, len <= CALENDAR_DJS_MAX ? len : CALENDAR_DJS_MAX, CALENDAR_DJS_MAX);
    size_t start = 0; bool first = true;
    if (safe == 0) return;
    begin_section(buf); append_raw(buf, "Lineup: ", 8u);
    for (size_t index = 0; index <= safe; index++) {
        if (index < safe && djs[index] != '\n') continue;
        if (index > start) {
            if (!first) append_raw(buf, ", ", 2u);
            append_utf8(buf, djs + start, index - start, CALENDAR_DJ_NAME_MAX); first = false;
        }
        start = index + 1u;
    }
}
static const char DECIMAL_DIGITS[10] = "0123456789";
static size_t format_u64(uint64_t value, char out[20]) {
    char temp[20]; size_t count = 0;
    if (value == 0) { out[0] = '0'; return 1u; }
    while (value > 0 && count < sizeof temp) { temp[count] = DECIMAL_DIGITS[value % 10u]; count += 1u; value /= 10u; }
    for (size_t index = 0; index < count; index++) out[index] = temp[count - 1u - index];
    return count;
}
static void append_price(drafting_text_buf *buf, int64_t price) {
    char digits[20]; uint64_t cents; uint64_t rest;
    if (price <= 0) { append_raw(buf, "free", 4u); return; }
    cents = (uint64_t)price; rest = cents % 100u;
    append_raw(buf, digits, format_u64(cents / 100u, digits)); append_raw(buf, ".", 1u);
    digits[0] = DECIMAL_DIGITS[rest / 10u]; digits[1] = DECIMAL_DIGITS[rest % 10u];
    append_raw(buf, digits, 2u); append_raw(buf, " EUR", 4u);
}
static void append_ticket_row(drafting_text_buf *buf, const calendar_ticket_row *row, bool use_bg) {
    const char *label = use_bg ? row->name_bg : row->name_en;
    size_t cap = use_bg ? CALENDAR_TICKET_NAME_BG_MAX : CALENDAR_TICKET_NAME_EN_MAX;
    size_t len = use_bg ? row->bg_len : row->en_len;
    append_raw(buf, "\n- ", 3u);
    if (len > 0) append_utf8(buf, label, len, cap); else append_raw(buf, "ticket", 6u);
    append_raw(buf, ": ", 2u); append_price(buf, row->price);
    if (row->per_couple != 0) append_raw(buf, " (per couple)", 13u);
}
static void append_tickets(drafting_text_buf *buf, const drafting_event *event, bool use_bg) {
    uint8_t count = event->has_tickets != 0 ? event->tickets_count : 0;
    if (count == 0) return;
    if (count > CALENDAR_TICKETS_MAX) count = CALENDAR_TICKETS_MAX;
    begin_section(buf); append_raw(buf, "Tickets:", 8u);
    for (uint8_t index = 0; index < count; index++) append_ticket_row(buf, &event->tickets[index], use_bg);
}
static size_t build_cut_suffix(uint16_t mask, char suffix[256]) {
    static const char *const names[9] = {
        "djs", "description_en", "description_bg", "short_description_en",
        "short_description_bg", "dress_code", "dress_code_bg", "tickets", "images"};
    drafting_text_buf buf = {.data = suffix, .cap = 256, .used = 0, .first_section = true};
    bool first = true;
    if (mask == 0) return 0;
    append_raw(&buf, "Cut: ", 5u);
    for (uint16_t bit = 0; bit < 9u; bit++) {
        if (((mask >> bit) & 1u) == 0) continue;
        if (!first) append_raw(&buf, ", ", 2u);
        append_raw(&buf, names[bit], strlen(names[bit])); first = false;
    }
    return buf.used;
}

static void append_lang_body(drafting_text_buf *buf, const drafting_event *event, bool use_bg) {
    const char *teaser = use_bg ? event->short_description_bg : event->short_description_en;
    size_t teaser_len = use_bg ? event->short_description_bg_bytes : event->short_description_en_bytes;
    size_t teaser_cap = use_bg ? CALENDAR_SHORT_DESCRIPTION_BG_MAX : CALENDAR_SHORT_DESCRIPTION_EN_MAX;
    const char *desc = use_bg ? event->description_bg : event->description_en;
    size_t desc_len = use_bg ? event->description_bg_bytes : event->description_en_bytes;
    size_t desc_cap = use_bg ? CALENDAR_DESCRIPTION_BG_MAX : CALENDAR_DESCRIPTION_EN_MAX;
    if (teaser_len > 0) { begin_section(buf); append_utf8(buf, teaser, teaser_len, teaser_cap); }
    if (desc_len > 0) { begin_section(buf); append_utf8(buf, desc, desc_len, desc_cap); }
}
static void append_dress(drafting_text_buf *buf, const drafting_event *event, bool use_bg) {
    const char *dress = use_bg ? event->dress_code_bg : event->dress_code;
    size_t len = use_bg ? event->dress_code_bg_bytes : event->dress_code_bytes;
    size_t cap = use_bg ? CALENDAR_DRESS_CODE_BG_MAX : CALENDAR_DRESS_CODE_MAX;
    if (len == 0) return;
    begin_section(buf); append_raw(buf, "Dress code: ", 12u); append_utf8(buf, dress, len, cap);
}
static uint16_t clamp_u16_len(size_t value) {
    uint16_t result = 0;
    if (value > EDITORIAL_TEXT_MAX) return EDITORIAL_TEXT_MAX;
    memcpy(&result, &value, sizeof result); return result;
}
static void append_event_body(drafting_text_buf *buf, const drafting_event *event, bool use_bg) {
    if (event->name_len > 0) { begin_section(buf); append_utf8(buf, event->name, event->name_len, CALENDAR_TEXT_MAX); }
    if (event->has_content != 0) append_lang_body(buf, event, use_bg);
    if (event->has_content != 0) append_lineup(buf, event->djs, event->djs_bytes);
    if (event->has_content != 0) append_dress(buf, event, use_bg);
    append_tickets(buf, event, use_bg);
}
uint16_t drafting_assemble_text(const drafting_event *event, const char lang[EDITORIAL_LANG_BYTES],
                                char out[EDITORIAL_TEXT_MAX], char suffix[256]) {
    size_t cut_len; size_t reserve; size_t body_cap; drafting_text_buf buf;
    if (event == NULL || lang == NULL || out == NULL || suffix == NULL) return 0;
    cut_len = build_cut_suffix(drafting_cut_mask_for_lang(event, lang), suffix);
    reserve = cut_len > 0 ? cut_len + 2u : 0;
    body_cap = reserve < EDITORIAL_TEXT_MAX ? EDITORIAL_TEXT_MAX - reserve : 0;
    buf = (drafting_text_buf){.data = out, .cap = body_cap, .used = 0, .first_section = true};
    append_event_body(&buf, event, drafting_is_bg(lang));
    buf.used = posting_utf8_prefix(out, buf.used, body_cap);
    if (cut_len > 0) { buf.cap = EDITORIAL_TEXT_MAX; begin_section(&buf); append_raw(&buf, suffix, cut_len); }
    return clamp_u16_len(buf.used);
}
