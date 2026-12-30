#include "systems/posting/editorial/text_look/src/text_look_internal.h"

#include "systems/posting/editorial/text_rules/text_rules.h"

enum { TEXT_LOOK_SIGNS_BEFORE_DASH = 18, TEXT_LOOK_SIGNS_AFTER_DASH = 28, TEXT_LOOK_WORDS_AFTER_DASH = 2 };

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
    };
    return kind < TEXT_LOOK_KINDS ? labels[kind] : NULL;
}

static size_t text_look_dash_left(const uint8_t *bytes, size_t len, size_t offset) {
    size_t cur = offset;
    bool seen = false;
    for (size_t steps = 0u; cur > 0u && steps < TEXT_LOOK_SIGNS_BEFORE_DASH; steps++) {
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
        return dash->words >= TEXT_LOOK_WORDS_AFTER_DASH;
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
    for (size_t steps = 0u; cur < len && steps < TEXT_LOOK_SIGNS_AFTER_DASH; steps++) {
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

static bool text_look_shows_more(const uint8_t *bytes, size_t len, size_t start, size_t end) {
    while (start < end) {
        uint32_t point = 0u;
        size_t width = text_look_decode(bytes, len, start, &point);
        if (width == 0u || start + width > end) return false;
        if (!text_look_is_unseen(bytes, len, start, width)) return true;
        start += width;
    }
    return false;
}

static bool text_look_is_left_out_unseen(uint32_t point) {
    return point != '\t' && point != '\n' && point != '\r';
}

typedef struct text_look_span {
    size_t start;
    size_t end;
} text_look_span;

static text_look_span text_look_quote_span(core_str_t text, const text_look_hit *hit) {
    const uint8_t *bytes = (const uint8_t *)text.ptr;
    const size_t end = hit->offset + hit->length;
    if (hit->kind != TEXT_LOOK_DASH) return (text_look_span){hit->offset, end};
    return (text_look_span){text_look_dash_left(bytes, text.len, hit->offset), text_look_dash_right(bytes, text.len, end)};
}

static bool text_look_quote(core_str_t text, const text_look_hit *hit, posting_view_buf *buf) {
    const uint8_t *bytes = (const uint8_t *)text.ptr;
    text_look_span span = text_look_quote_span(text, hit);
    size_t quoted = 0u;
    bool unseen = false;
    while (span.start < span.end && quoted < TEXT_LOOK_QUOTED_MAX) {
        uint32_t point = 0u;
        size_t width = text_look_decode(bytes, text.len, span.start, &point);
        if (width == 0u || span.start + width > span.end) break;
        if (!text_look_is_unseen(bytes, text.len, span.start, width)) {
            text_look_put_quoted(bytes + span.start, width, buf);
            quoted += 1u;
        } else if (text_look_is_left_out_unseen(point)) {
            unseen = true;
        }
        span.start += width;
    }
    if (text_look_shows_more(bytes, text.len, span.start, span.end)) posting_view_buf_cstr(buf, "...");
    return unseen;
}

static bool text_look_hit_fits(const text_look_hit *hit, core_str_t text) {
    return text.ptr != NULL && hit->offset <= text.len && hit->length <= text.len - hit->offset;
}

static void text_look_say_quoted(const text_look_hit *hit, core_str_t text, posting_view_buf *buf) {
    bool unseen = text_look_quote(text, hit, buf);
    posting_view_buf_raw(buf, "\"", 1u);
    if (unseen) posting_view_buf_cstr(buf, " (an unseen sign in it)");
}

void text_look_say(const text_look_hit *find, core_str_t text, posting_view_buf *buf) {
    const char *label = NULL;
    if (find == NULL || buf == NULL) return;
    label = text_look_kind_label(find->kind);
    if (label == NULL || !text_look_hit_fits(find, text)) return;
    posting_view_buf_cstr(buf, label);
    text_look_say_quoted(find, text, buf);
}

void text_look_say_dashes(const text_look_out *out, core_str_t text, posting_view_buf *buf) {
    uint32_t count = 0u;
    if (out == NULL || buf == NULL) return;
    count = out->counts[TEXT_LOOK_DASH];
    if (count == 0u || !text_look_hit_fits(&out->first_dash, text)) return;
    if (count == 1u) {
        posting_view_buf_cstr(buf, "a long dash in \"");
    } else {
        posting_view_buf_u64(buf, count);
        posting_view_buf_cstr(buf, " long dashes, the first in \"");
    }
    text_look_say_quoted(&out->first_dash, text, buf);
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
