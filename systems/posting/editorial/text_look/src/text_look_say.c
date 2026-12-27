#include "systems/posting/editorial/text_look/src/text_look_internal.h"

#include "systems/posting/editorial/text_rules/text_rules.h"

typedef struct text_look_dash_ctx {
    const uint8_t *bytes;
    size_t len;
    size_t words;
    uint8_t seen;
    uint8_t reserved[7];
} text_look_dash_ctx;

static const char *text_look_kind_label(uint8_t kind) {
    static const char *const labels[TEXT_LOOK_KINDS] = {
        NULL,
        "a link: \"",
        "a way to contact: \"",
        "a long dash: \"",
        "a delicate word: \"",
        "a delicate word beside a link, a contact or a price: \"",
    };
    return kind < TEXT_LOOK_KINDS ? labels[kind] : NULL;
}

static size_t text_look_dash_left(const uint8_t *bytes, size_t len, size_t offset) {
    size_t cur = offset;
    bool seen = false;
    for (size_t steps = 0u; cur > 0u && steps < 18u; steps++) {
        uint32_t point = 0u;
        size_t back = text_look_prev_width(bytes, cur);
        if (back == 0u || text_look_decode(bytes, len, cur - back, &point) != back) break;
        if (point == '\n' || point == '\r') break;
        if (text_look_is_horiz_space(bytes + (cur - back), back, point) || !text_rules_is_word_cp(point)) {
            if (seen) break;
        } else {
            seen = true;
        }
        cur -= back;
    }
    return cur;
}

static bool text_look_right_step(text_look_dash_ctx *dash, size_t cur, size_t *width) {
    uint32_t point = 0u;
    *width = text_look_decode(dash->bytes, dash->len, cur, &point);
    if (*width == 0u || point == '\n' || point == '\r') return true;
    if (text_look_is_horiz_space(dash->bytes + cur, *width, point)) {
        if (dash->seen != 0u) {
            dash->words += 1u;
            dash->seen = 0u;
        }
        return dash->words >= 2u;
    }
    if (text_rules_is_word_cp(point)) {
        dash->seen = 1u;
        return false;
    }
    return dash->seen != 0u;
}

static size_t text_look_dash_right(const uint8_t *bytes, size_t len, size_t end) {
    text_look_dash_ctx dash = {.bytes = bytes, .len = len};
    size_t cur = end;
    for (size_t steps = 0u; cur < len && steps < 28u; steps++) {
        size_t width = 0u;
        if (text_look_right_step(&dash, cur, &width)) break;
        cur += width;
    }
    return cur;
}

static void text_look_put_quoted(const uint8_t *bytes, size_t width, posting_view_buf *buf) {
    if (width == 1u && (bytes[0] == '"' || bytes[0] == '\\')) posting_view_buf_raw(buf, "\\", 1u);
    posting_view_buf_plain(buf, (const char *)bytes, width);
}

static void text_look_quote(const uint8_t *bytes, size_t len, const text_look_hit *hit, posting_view_buf *buf) {
    size_t start = hit->kind == TEXT_LOOK_DASH ? text_look_dash_left(bytes, len, hit->offset) : hit->offset;
    size_t end = hit->offset + hit->length;
    size_t quoted = 0u;
    if (hit->kind == TEXT_LOOK_DASH) end = text_look_dash_right(bytes, len, end);
    while (start < end && quoted < TEXT_LOOK_QUOTED_MAX) {
        uint32_t point = 0u;
        size_t width = text_look_decode(bytes, len, start, &point);
        if (width == 0u || start + width > end) break;
        if (!text_look_is_unseen(bytes, len, start, width)) {
            text_look_put_quoted(bytes + start, width, buf);
            quoted += 1u;
        }
        start += width;
    }
}

void text_look_say(const text_look_hit *find, core_str_t text, posting_view_buf *buf) {
    const char *label = NULL;
    if (find == NULL || buf == NULL || text.ptr == NULL) return;
    label = text_look_kind_label(find->kind);
    if (label == NULL || find->offset > text.len || find->length > text.len - find->offset) return;
    posting_view_buf_cstr(buf, label);
    text_look_quote((const uint8_t *)text.ptr, text.len, find, buf);
    posting_view_buf_raw(buf, "\"", 1u);
}

void text_look_say_sum(const text_look_out *out, posting_view_buf *buf) {
    uint64_t total = 0u;
    if (out == NULL || buf == NULL) return;
    for (size_t idx = 1u; idx < TEXT_LOOK_KINDS; idx++) total += (uint64_t)out->counts[idx];
    if (total == 0u) return;
    posting_view_buf_cstr(buf, "look at ");
    posting_view_buf_u64(buf, total);
    posting_view_buf_cstr(buf, total == 1u ? " place before you say yes" : " places before you say yes");
}
