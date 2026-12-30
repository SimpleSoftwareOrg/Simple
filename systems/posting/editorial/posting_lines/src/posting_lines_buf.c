#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/base/core/units.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"

static const char VIEW_DIGITS[10] = "0123456789";

void posting_view_buf_raw(posting_view_buf *buf, const char *text, size_t len) {
    if (len == 0 || text == NULL) return;
    if (buf->used >= buf->cap || len > buf->cap - buf->used) {
        if (!buf->overflow) buf->whole = buf->used < UINT16_MAX ? buf->used & UINT16_MAX : UINT16_MAX;
        buf->overflow = true;
        return;
    }
    memcpy(buf->data + buf->used, text, len);
    buf->used += len;
}

void posting_view_buf_cstr(posting_view_buf *buf, const char *text) {
    if (text != NULL) posting_view_buf_raw(buf, text, strlen(text));
}

void posting_view_buf_hex(posting_view_buf *buf, const uint8_t *bytes, size_t len) {
    char pair[2];
    for (size_t idx = 0; idx < len; idx++) {
        core_hex_write(pair, &bytes[idx], 1u);
        posting_view_buf_raw(buf, pair, sizeof pair);
    }
}

void posting_view_buf_u64(posting_view_buf *buf, uint64_t value) {
    char tmp[20];
    size_t count = 0;
    if (value == 0) { posting_view_buf_raw(buf, "0", 1u); return; }
    while (value > 0 && count < sizeof tmp) {
        tmp[count] = VIEW_DIGITS[value % CORE_DECIMAL_BASE];
        count += 1u;
        value /= CORE_DECIMAL_BASE;
    }
    while (count > 0) {
        count -= 1u;
        posting_view_buf_raw(buf, &tmp[count], 1u);
    }
}

void posting_view_buf_i64(posting_view_buf *buf, int64_t value) {
    uint64_t mag;
    if (value < 0) {
        posting_view_buf_raw(buf, "-", 1u);
        mag = 0u - (uint64_t)value;
        posting_view_buf_u64(buf, mag);
        return;
    }
    posting_view_buf_u64(buf, (uint64_t)value);
}

void posting_view_buf_end_cut(posting_view_buf *buf, core_str_t words) {
    size_t kept = buf->whole < buf->used ? buf->whole : buf->used;
    if (!buf->overflow || words.len > buf->cap) return;
    if (kept > buf->cap - words.len) kept = buf->cap - words.len;
    while (kept > 0u && buf->data[kept - 1u] != '\n' && buf->data[kept - 1u] != ' ') kept -= 1u;
    buf->used = kept;
    buf->overflow = false;
    posting_view_buf_raw(buf, words.ptr, words.len);
}

void posting_view_buf_plain(posting_view_buf *buf, const char *text, size_t len) {
    for (size_t idx = 0; idx < len; idx++) {
        unsigned char byte = (unsigned char)text[idx];
        char out_ch = ' ';
        if (!core_ascii_control(byte)) out_ch = text[idx];
        posting_view_buf_raw(buf, &out_ch, 1u);
    }
}

void posting_view_buf_digits(posting_view_buf *buf, uint64_t value, uint32_t width) {
    char out[4];
    uint32_t used = width <= sizeof out ? width : 0u;
    for (uint32_t place = used; place > 0u; place--) {
        out[place - 1u] = VIEW_DIGITS[value % CORE_DECIMAL_BASE];
        value /= CORE_DECIMAL_BASE;
    }
    posting_view_buf_raw(buf, out, used);
}

void posting_view_buf_day(posting_view_buf *buf, int32_t year, uint8_t month, uint8_t day) {
    posting_view_buf_u64(buf, (uint64_t)year);
    posting_view_buf_raw(buf, "-", 1u);
    posting_view_buf_digits(buf, month, POSTING_VIEW_DATE_DIGITS);
    posting_view_buf_raw(buf, "-", 1u);
    posting_view_buf_digits(buf, day, POSTING_VIEW_DATE_DIGITS);
}

void posting_view_buf_clock(posting_view_buf *buf, uint8_t hour, uint8_t minute) {
    posting_view_buf_raw(buf, " ", 1u);
    posting_view_buf_digits(buf, hour, POSTING_VIEW_CLOCK_DIGITS);
    posting_view_buf_raw(buf, ":", 1u);
    posting_view_buf_digits(buf, minute, POSTING_VIEW_CLOCK_DIGITS);
}

void posting_view_buf_length(posting_view_buf *buf, uint32_t seconds) {
    uint32_t unit = seconds % CORE_SECONDS_PER_HOUR == 0 ? CORE_SECONDS_PER_HOUR : seconds % CORE_SECONDS_PER_MINUTE == 0 ? CORE_SECONDS_PER_MINUTE : 1u;
    posting_view_buf_u64(buf, seconds / unit);
    posting_view_buf_cstr(buf, unit == CORE_SECONDS_PER_HOUR ? " h" : unit == CORE_SECONDS_PER_MINUTE ? " min" : " s");
}

void posting_view_buf_id(posting_view_buf *buf, const char *label, const uint8_t id_bytes[EDITORIAL_ID_BYTES]) {
    posting_view_buf_cstr(buf, label);
    posting_view_buf_hex(buf, id_bytes, EDITORIAL_ID_BYTES);
}

static bool posting_lines_part_seen(const posting_parts *parts, posting_part part) {
    return parts->spans[part].start != 0u || parts->spans[part].end != 0u;
}

static bool posting_lines_part_valid(posting_part part) {
    return part > POSTING_PART_NONE && part < POSTING_PARTS;
}

static uint8_t posting_lines_part_byte(uint32_t value) {
    uint8_t out = 0u;
    if (value <= UINT8_MAX) memcpy(&out, &value, sizeof out);
    return out;
}

static bool posting_lines_span_inside(posting_part_span span, size_t used) {
    return span.start <= used && span.end <= used && span.end > span.start;
}

void posting_view_buf_part_end(posting_view_buf *buf) {
    posting_parts *parts;
    uint32_t pos = 0u;
    uint8_t open;
    if (buf == NULL || buf->parts == NULL) return;
    parts = buf->parts;
    open = parts->open;
    parts->open = POSTING_PART_NONE;
    if (open == POSTING_PART_NONE || open >= POSTING_PARTS) return;
    if (buf->overflow || !core_narrow_u32(buf->used, &pos)) return;
    parts->spans[open].end = pos >= parts->spans[open].start ? pos : parts->spans[open].start;
}

static void posting_lines_clear_flag(uint8_t *flags, uint8_t bit) {
    if ((*flags & bit) != 0u) {
        *flags -= bit;
    }
}

static void posting_lines_close_do_if_open(posting_parts *parts, posting_part next_part) {
    if (next_part == POSTING_PART_DO) {
        if ((parts->flags & POSTING_PARTS_FLAG_DO_UNMARKED) != 0u) {
            parts->against_yes = POSTING_STEP_AGAINST_YES;
        } else if (parts->against_yes == POSTING_STEP_FOR_YES) {
            parts->against_yes = POSTING_STEP_UNDECIDED;
        }
        parts->flags |= POSTING_PARTS_FLAG_DO_UNMARKED;
        return;
    }
    if ((parts->flags & POSTING_PARTS_FLAG_DO_UNMARKED) != 0u) {
        parts->against_yes = POSTING_STEP_AGAINST_YES;
        posting_lines_clear_flag(&parts->flags, POSTING_PARTS_FLAG_DO_UNMARKED);
    }
}

static void posting_lines_note_action_part(posting_parts *parts, posting_part part) {
    if (part != POSTING_PART_ACTION) {
        return;
    }
    if ((parts->flags & POSTING_PARTS_FLAG_ACTION_SEEN) != 0u &&
        (parts->flags & POSTING_PARTS_FLAG_ACTION_MARKED) == 0u) {
        parts->flags |= POSTING_PARTS_FLAG_ACTION_UNMARKED;
    }
    parts->flags |= POSTING_PARTS_FLAG_ACTION_SEEN;
    posting_lines_clear_flag(&parts->flags, POSTING_PARTS_FLAG_ACTION_MARKED);
}

void posting_view_buf_part(posting_view_buf *buf, posting_part part, const char *label) {
    uint32_t pos = 0u;
    if (buf == NULL) return;
    posting_view_buf_part_end(buf);
    posting_view_buf_cstr(buf, label);
    if (buf->parts == NULL || buf->overflow || !posting_lines_part_valid(part)) return;
    posting_lines_close_do_if_open(buf->parts, part);
    posting_lines_note_action_part(buf->parts, part);
    if (posting_lines_part_seen(buf->parts, part)) {
        if (part != POSTING_PART_OTHER) buf->parts->twice |= 1u << (uint32_t)part;
        return;
    }
    if (!core_narrow_u32(buf->used, &pos)) return;
    buf->parts->spans[part] = (posting_part_span){.start = pos, .end = pos};
    buf->parts->open = posting_lines_part_byte((uint32_t)part);
}

core_str_t posting_view_buf_part_of(const posting_view_buf *buf, posting_part part) {
    posting_part_span span;
    uint32_t limit = 0u;
    if (buf == NULL || buf->parts == NULL || buf->data == NULL || buf->overflow) return (core_str_t){NULL, 0};
    if (!posting_lines_part_valid(part)) return (core_str_t){NULL, 0};
    span = buf->parts->spans[part];
    if ((uint32_t)buf->parts->open == (uint32_t)part && core_narrow_u32(buf->used, &limit)) {
        span.end = limit >= span.start ? limit : span.start;
    }
    if (!posting_lines_span_inside(span, buf->used)) return (core_str_t){NULL, 0};
    return (core_str_t){.ptr = buf->data + span.start, .len = (size_t)(span.end - span.start)};
}

static void put_words_of(posting_view_buf *buf, uint8_t closed) {
    static const char *const words[] = {"switch the channel on in its settings with channel_set", "switch publishing on with switch_set",
                                        "put the key for this channel in place on the server", "switch the channel on again"};
    static const uint8_t switch_comes_last[] = {0u, 2u, 1u, 3u};
    const char *join = "";
    for (uint32_t index = 0u; index < sizeof switch_comes_last; index++) {
        if ((closed >> switch_comes_last[index] & 1u) == 0u) continue;
        posting_view_buf_cstr(buf, join);
        posting_view_buf_cstr(buf, words[switch_comes_last[index]]);
        join = " and ";
    }
}

const uint8_t *posting_view_buf_unread(const posting_view_buf *buf) {
    if (buf == NULL || buf->has_unread == 0u) return NULL;
    return (const uint8_t *)buf->data + buf->cap;
}

void posting_view_buf_keep_unread(posting_view_buf *buf, const uint8_t *post_id, uint8_t more, bool is_online) {
    if (buf == NULL || buf->has_unread != 0u) return;
    if (buf->data == NULL || buf->cap < buf->used + EDITORIAL_ID_BYTES) {
        buf->overflow = true;
        return;
    }
    buf->cap -= EDITORIAL_ID_BYTES;
    memcpy(buf->data + buf->cap, post_id, EDITORIAL_ID_BYTES);
    buf->has_unread = 1u;
    buf->unread_more = more;
    buf->is_unread_online = is_online;
}

void posting_view_buf_drop_unread(posting_view_buf *buf) {
    if (buf == NULL || buf->has_unread == 0u) return;
    buf->cap += EDITORIAL_ID_BYTES;
    buf->has_unread = 0u;
}

static void put_unread_post(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, "post ");
    posting_view_buf_hex(buf, posting_view_buf_unread(buf), EDITORIAL_ID_BYTES);
    if (buf->unread_more == 0u) return;
    posting_view_buf_cstr(buf, " (and ");
    posting_view_buf_u64(buf, buf->unread_more);
    posting_view_buf_cstr(buf, " more)");
}

void posting_view_buf_put_closed(posting_view_buf *buf) {
    if (buf != NULL) put_words_of(buf, buf->shut);
}

void posting_view_buf_put_shut(posting_view_buf *buf, uint8_t sends) {
    if (buf == NULL || buf->shut == 0u || sends == 0u) return;
    if (buf->has_unread != 0u) {
        posting_view_buf_cstr(buf, "; nothing goes out there yet, and ");
        put_unread_post(buf);
        posting_view_buf_cstr(buf, " has to be read before it does: see its row");
        return;
    }
    if ((buf->shut & sends) == 0u) return;
    posting_view_buf_cstr(buf, "; at the end ");
    put_words_of(buf, buf->shut & sends);
    posting_view_buf_cstr(buf, ", until then nothing goes out there");
}

static void put_read_words(posting_view_buf *buf) {
    posting_view_buf_cstr(buf, "first read ");
    put_unread_post(buf);
    posting_view_buf_cstr(buf, " with show: an event that it follows changed after the yes; if its text is now wrong, call ");
    posting_view_buf_cstr(buf, buf->is_unread_online ? "edit, then approve; then " : "withdraw, then edit, approve and schedule; then ");
}

bool posting_view_buf_put_read_step(posting_view_buf *buf) {
    if (buf == NULL || buf->has_unread == 0u) return false;
    posting_view_buf_part_cstr(buf, POSTING_PART_ACTION, " action=", "show");
    posting_view_buf_part(buf, POSTING_PART_OTHER, " post_id=");
    posting_view_buf_hex(buf, posting_view_buf_unread(buf), EDITORIAL_ID_BYTES);
    posting_view_buf_part(buf, POSTING_PART_DO, " do=");
    put_read_words(buf);
    put_words_of(buf, buf->shut);
    return true;
}

void posting_view_buf_part_cstr(posting_view_buf *buf, posting_part part, const char *label, const char *text) {
    posting_view_buf_part(buf, part, label);
    posting_view_buf_cstr(buf, text);
}

void posting_view_buf_part_id(posting_view_buf *buf, posting_part part, const char *label,
                              const uint8_t id_bytes[EDITORIAL_ID_BYTES]) {
    posting_view_buf_part(buf, part, label);
    posting_view_buf_hex(buf, id_bytes, EDITORIAL_ID_BYTES);
}

static bool posting_lines_has_do(const posting_view_buf *buf) {
    posting_part_span span = buf->parts->spans[POSTING_PART_DO];
    if (buf->parts->open == POSTING_PART_DO) return true;
    if ((buf->parts->twice & (1u << (uint32_t)POSTING_PART_DO)) != 0u) return true;
    return span.end > span.start;
}

static void posting_lines_mark_do(posting_parts *parts, const char *action) {
    posting_action_verdict verdict = posting_lines_action_verdict_cstr(action);
    posting_lines_clear_flag(&parts->flags, POSTING_PARTS_FLAG_DO_UNMARKED);
    if ((parts->flags & POSTING_PARTS_FLAG_ACTION_SEEN) != 0u) {
        parts->flags |= POSTING_PARTS_FLAG_ACTION_MARKED;
    }
    if (verdict == POSTING_ACTION_UNKNOWN) {
        parts->flags |= POSTING_PARTS_FLAG_UNKNOWN_ACTION;
    }
    if (parts->against_yes == POSTING_STEP_AGAINST_YES) {
        return;
    }
    parts->against_yes = verdict == POSTING_ACTION_YES ? POSTING_STEP_FOR_YES : POSTING_STEP_AGAINST_YES;
}

static void posting_lines_mark_without_do(posting_view_buf *buf, const char *action) {
    posting_parts *parts = buf->parts;
    posting_action_verdict verdict = posting_lines_action_verdict_cstr(action);
    bool action_open = (parts->flags & POSTING_PARTS_FLAG_ACTION_SEEN) != 0u &&
                       (parts->flags & POSTING_PARTS_FLAG_ACTION_MARKED) == 0u;
    if (action_open) {
        posting_view_buf_mark_action(buf, action);
        return;
    }
    if (!posting_lines_has_do(buf) || verdict == POSTING_ACTION_YES) {
        return;
    }
    if (verdict == POSTING_ACTION_UNKNOWN) {
        parts->flags |= POSTING_PARTS_FLAG_UNKNOWN_ACTION;
    }
    parts->against_yes = POSTING_STEP_AGAINST_YES;
}

void posting_view_buf_mark_step(posting_view_buf *buf, const char *action) {
    if (buf == NULL || buf->parts == NULL) {
        return;
    }
    if ((buf->parts->flags & POSTING_PARTS_FLAG_DO_UNMARKED) != 0u) {
        posting_lines_mark_do(buf->parts, action);
        return;
    }
    posting_lines_mark_without_do(buf, action);
}

void posting_view_buf_put_again(posting_view_buf *buf) {
    if (buf == NULL) return;
    posting_view_buf_cstr(buf, ", then ");
    if (buf->has_unread != 0u) {
        put_read_words(buf);
        posting_view_buf_drop_unread(buf);
        buf->shut &= POSTING_SENDS;
    }
    posting_view_buf_cstr(buf, "switch the channel on again");
}
