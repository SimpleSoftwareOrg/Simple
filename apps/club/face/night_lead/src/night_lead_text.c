#include "apps/club/face/night_lead/src/night_lead_internal.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/parse.h"

static const char night_lead_calm_text[] = "No event on this night.";
static const char night_lead_work_prefix[] = "You work: ";

bool night_lead_is_calm_same(core_str_t text) {
    return core_str_eq(text, core_str_from_cstr(night_lead_calm_text));
}

bool night_lead_text_bit(uint64_t mask, uint32_t index) {
    return index < 64u && (mask & ((uint64_t)1 << index)) != 0u;
}

bool night_lead_text_parse_i64(core_str_t text, int64_t *value) {
    uint64_t magnitude = 0;
    uint64_t limit = (uint64_t)INT64_MAX + 1u;
    if (value == NULL || text.len == 0) return false;
    if (text.ptr[0] == '-') {
        core_str_t rest = {text.ptr + 1, text.len - 1};
        if (!core_parse_u64(rest, &magnitude) || magnitude > limit) return false;
        *value = magnitude == limit ? INT64_MIN : -(int64_t)magnitude;
        return true;
    }
    if (!core_parse_u64(text, &magnitude) || magnitude > (uint64_t)INT64_MAX) return false;
    *value = (int64_t)magnitude;
    return true;
}

bool night_lead_text_open_events(const night_lead_source *source, rows_data *events) {
    if (source->cal_state != NIGHT_LEAD_STATE_READ || source->cal_data == NULL || source->event_table == NULL) {
        return false;
    }
    if (source->cal_root.end <= source->cal_root.start || source->cal_root.end > source->cal_data->bytes) {
        return false;
    }
    return rows_data_open(events, source->cal_data->tail + source->cal_root.start,
                          source->cal_root.end - source->cal_root.start, source->event_table);
}

static bool night_lead_text_running_state(core_str_t state) {
    return core_str_eq(state, core_str_from_cstr("open")) || core_str_eq(state, core_str_from_cstr("sold_out"));
}

bool night_lead_text_running_ok(const night_lead_source *source, rows_place place, int64_t *end_minutes) {
    char digits[ROWS_DIGITS_BYTES];
    int64_t shown = 0;
    int64_t night = 0;
    if (!source->cal_has_night || !night_lead_text_parse_i64(source->cal_night, &shown)) return false;
    if (!night_lead_text_running_state(rows_data_text(source->running, place, core_str_from_cstr("state"), digits))) {
        return false;
    }
    if (!night_lead_text_parse_i64(rows_data_text(source->running, place, core_str_from_cstr("night"), digits), &night) ||
        night >= shown) {
        return false;
    }
    if (rows_data_text(source->running, place, core_str_from_cstr("event"), digits).len == 0) return false;
    if (rows_data_text(source->running, place, core_str_from_cstr("title"), digits).len == 0) return false;
    return night_lead_text_parse_i64(rows_data_text(source->running, place, core_str_from_cstr("end"), digits),
                                     end_minutes) &&
           *end_minutes >= 0 && *end_minutes < NIGHT_LEAD_DAY_MINUTES;
}

static void night_lead_text_two_digits(core_buf_t *target, uint64_t number) {
    if (number < NIGHT_LEAD_TEN) core_buf_put_char(target, '0');
    core_buf_put_u64(target, number);
}

size_t night_lead_text_clock(int64_t minutes, char output[NIGHT_LEAD_END_BYTES]) {
    core_buf_t target;
    uint64_t total = 0;
    if (minutes < 0 || minutes >= NIGHT_LEAD_DAY_MINUTES) return 0;
    if (!core_buf_init(&target, output, NIGHT_LEAD_END_BYTES)) return 0;
    total = (uint64_t)minutes;
    night_lead_text_two_digits(&target, total / NIGHT_LEAD_HOUR_MINUTES);
    core_buf_put_char(&target, ':');
    night_lead_text_two_digits(&target, total % NIGHT_LEAD_HOUR_MINUTES);
    return core_buf_len(&target);
}

static size_t night_lead_text_find_to(core_str_t words) {
    static const char mark[] = " to ";
    for (size_t offset = 0; offset + 4u <= words.len; offset++) {
        if (memcmp(words.ptr + offset, mark, 4u) == 0) return offset;
    }
    return words.len;
}

void night_lead_text_split_to(core_str_t words, core_str_t *from, core_str_t *until) {
    size_t place = night_lead_text_find_to(words);
    *from = (core_str_t){NULL, 0};
    *until = (core_str_t){NULL, 0};
    if (words.len == 0) return;
    if (place >= words.len) {
        *from = words;
        return;
    }
    *from = (core_str_t){words.ptr, place};
    *until = (core_str_t){words.ptr + place + 4u, words.len - place - 4u};
}

static size_t night_lead_text_last_comma(core_str_t words) {
    size_t offset = words.len;
    while (offset >= 2u) {
        offset -= 1u;
        if (words.ptr[offset - 1u] == ',' && words.ptr[offset] == ' ') return offset - 1u;
    }
    return words.len;
}

static bool night_lead_text_tail_shift(core_str_t body, size_t comma, lead_shift *shift) {
    core_str_t tail = {body.ptr + comma + 2u, body.len - comma - 2u};
    if (night_lead_text_find_to(tail) >= tail.len) return false;
    shift->place = (core_str_t){body.ptr, comma};
    night_lead_text_split_to(tail, &shift->from, &shift->until);
    return true;
}

void night_lead_text_parse_work(core_str_t work, lead_shift *shift) {
    core_str_t body = work;
    size_t prefix_len = sizeof night_lead_work_prefix - 1u;
    size_t comma = 0;
    *shift = (lead_shift){.state = shift->state, .event = shift->event};
    if (body.len >= prefix_len && memcmp(body.ptr, night_lead_work_prefix, prefix_len) == 0) {
        body = (core_str_t){body.ptr + prefix_len, body.len - prefix_len};
    }
    comma = night_lead_text_last_comma(body);
    if (comma < body.len && night_lead_text_tail_shift(body, comma, shift)) return;
    shift->place = body;
}
