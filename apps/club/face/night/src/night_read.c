#include <string.h>

#include "apps/club/face/night/src/night_internal.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { NIGHT_READ_DAY_MINUTES = 1440, NIGHT_READ_MINUTE_SECONDS = 60 };

core_str_t night_read_cell(const night_ctx *ctx, night_slot slot, const char *name,
                           char digits[ROWS_DIGITS_BYTES]) {
    core_str_t col_name = core_str_from_cstr(name);
    if (ctx != NULL && ctx->probe != NULL && ctx->probe->read_text != NULL) {
        night_cell_ask ask = {.data = slot.data, .place = slot.place, .name = col_name, .digits = digits};
        return ctx->probe->read_text(ctx->probe->state, &ask);
    }
    return rows_data_text(slot.data, slot.place, col_name, digits);
}

bool night_read_parse_i64(core_str_t text, int64_t *out) {
    uint64_t magnitude = 0;
    uint64_t min_magnitude = (uint64_t)INT64_MAX + 1u;
    if (out == NULL || text.len == 0) return false;
    if (text.ptr[0] == '-') {
        core_str_t rest = {text.ptr + 1, text.len - 1};
        if (!core_parse_u64(rest, &magnitude) || magnitude > min_magnitude) return false;
        *out = magnitude == min_magnitude ? INT64_MIN : -(int64_t)magnitude;
        return true;
    }
    if (!core_parse_u64(text, &magnitude) || magnitude > (uint64_t)INT64_MAX) return false;
    *out = (int64_t)magnitude;
    return true;
}

bool night_read_parse_range(core_str_t text, int32_t low, int32_t high, int32_t *out) {
    int32_t value = 0;
    if (text.len == 0) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < '0' || byte > '9') return false;
        int32_t digit = byte - '0';
        if (digit > high || value > (high - digit) / 10) return false;
        value = value * 10 + digit;
    }
    if (value < low) return false;
    *out = value;
    return true;
}

bool night_read_start_utc(const night_ctx *ctx, night_slot slot, int32_t shown_night, int64_t *out) {
    char digits[ROWS_DIGITS_BYTES];
    int32_t start_minutes = 0;
    int32_t seconds = 0;
    int32_t local_day = 0;
    if (!night_read_parse_range(night_read_cell(ctx, slot, "start", digits), 0, NIGHT_READ_DAY_MINUTES - 1, &start_minutes)) return false;
    seconds = start_minutes * NIGHT_READ_MINUTE_SECONDS;
    local_day = shown_night + (seconds < WORDS_NIGHT_OVER_S ? 1 : 0);
    *out = eutime_local_to_utc(local_day, seconds, VENUE_CALENDAR_UTC_OFFSET_S);
    return true;
}

bool night_read_shift_meta(const night_ctx *ctx, night_slot slot, night_shift_meta *out) {
    char state_digits[ROWS_DIGITS_BYTES];
    core_str_t state_text;
    int64_t parsed_night = 0;
    *out = (night_shift_meta){.valid = false};
    out->row_id = night_read_cell(ctx, slot, "id", out->id_digits);
    out->event = night_read_cell(ctx, slot, "event", out->event_digits);
    if (out->row_id.len == 0 || out->event.len == 0) return false;
    out->night = night_read_cell(ctx, slot, "night", out->night_digits);
    if (out->night.ptr != NULL) {
        if (!night_read_parse_i64(out->night, &parsed_night)) return false;
        out->has_night = true;
    }
    state_text = night_read_cell(ctx, slot, "state", state_digits);
    out->is_gone = core_str_eq(state_text, core_str_from_cstr("gone"));
    out->valid = true;
    return true;
}

bool night_read_takes_place(const night_ctx *ctx, night_slot slot) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t state = night_read_cell(ctx, slot, "state", digits);
    return core_str_eq(state, core_str_from_cstr("open")) || core_str_eq(state, core_str_from_cstr("sold_out")) ||
           core_str_eq(state, core_str_from_cstr("completed"));
}

bool night_read_event_is_over(const night_ctx *ctx, night_slot slot) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t over = night_read_cell(ctx, slot, "over", digits);
    return core_str_eq(over, core_str_from_cstr("1"));
}

size_t night_read_utf8_cut(core_str_t body, size_t room) {
    size_t cut = room;
    if (body.len <= room) return body.len;
    while (cut > 0 && (((unsigned char)body.ptr[cut]) & NIGHT_UTF8_CONT_MASK) == NIGHT_UTF8_CONT_BITS) {
        cut -= 1;
    }
    return cut;
}

void night_read_put_signed(rows *builder, uint8_t key, core_str_t text) {
    int64_t value = 0;
    if (night_read_parse_i64(text, &value)) rows_signed_data(builder, key, value);
}

void night_read_put_prefix_masked(rows *builder, uint8_t key, core_str_t prefix, core_str_t body) {
    char joined[NIGHT_JOINED_BYTES];
    size_t prefix_len = night_read_utf8_cut(prefix, sizeof joined);
    size_t body_len = night_read_utf8_cut(body, sizeof joined - prefix_len);
    if (prefix_len > 0) memcpy(joined, prefix.ptr, prefix_len);
    if (body_len > 0) memcpy(joined + prefix_len, body.ptr, body_len);
    rows_text_masked(builder, key, (core_str_t){joined, prefix_len + body_len}, ROWS_MASK_SPACE);
}

void night_read_put_suffix_cut(rows *builder, uint8_t key, core_str_t body, core_str_t suffix) {
    char joined[NIGHT_JOINED_BYTES];
    size_t suffix_len = night_read_utf8_cut(suffix, sizeof joined);
    size_t body_len = night_read_utf8_cut(body, sizeof joined - suffix_len);
    if (body_len > 0) memcpy(joined, body.ptr, body_len);
    if (suffix_len > 0) memcpy(joined + body_len, suffix.ptr, suffix_len);
    rows_text_data(builder, key, (core_str_t){joined, body_len + suffix_len});
}
