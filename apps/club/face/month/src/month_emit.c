#include "apps/club/face/month/src/month_internal.h"
#include "lib/base/core/parse.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { MONTH_DAY_SECONDS = 86400, MONTH_MINUTE_SECONDS = 60 };

static bool month_is(core_str_t state, const char *word) {
    return core_str_eq(state, core_str_from_cstr(word));
}

static void month_note_coming_item(const month_list *coming, uint32_t index, month_coming_head *head, int32_t *last_day) {
    char digits[ROWS_DIGITS_BYTES];
    int32_t day = coming->items[index].day;
    core_str_t state = rows_data_text(coming->data, month_place_of(coming->items[index]), core_str_from_cstr("state"), digits);
    if (month_is(state, "cancelled")) return;
    if (!head->has_chosen) {
        head->chosen_day = day;
        head->has_chosen = true;
    }
    if (month_is(state, "draft") || month_is(state, "hidden") || day == *last_day) return;
    head->nights += 1u;
    *last_day = day;
}

static void month_compute_head(const month_list *coming, int32_t today, month_coming_head *head) {
    int32_t last_day = 0;
    head->chosen_day = today;
    head->has_chosen = false;
    head->nights = 0;
    for (uint32_t index = 0; index < coming->count; index++) {
        month_note_coming_item(coming, index, head, &last_day);
    }
}

void month_collect_coming(const month_ask *ask, month_list *coming, bool *cut) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    *cut = false;
    if (!month_read_ready(ask->coming_state, ask->coming)) return;
    *cut = ask->coming_cut || rows_data_rest(ask->coming, (rows_place){.end = ask->coming->bytes}, calendar_view_upcoming_table.shape) > 0;
    while (rows_data_next(ask->coming, &place)) {
        month_row_info info = {0};
        month_slot_info slot = {0};
        if (!month_row_valid(ask->coming, place, &info, digits) || !month_make_slot(place, info.day, &slot)) continue;
        if (month_event_in(coming, info.day, info.event_id)) continue;
        if (coming->count >= coming->capacity) {
            *cut = true;
            break;
        }
        month_insert_sorted(coming->items, coming->count, slot);
        coming->count += 1u;
    }
}

void month_collect_past(const month_ask *ask, const month_list *coming, month_list *past, bool *extra_cut) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    if (!month_read_ready(ask->past_state, ask->past)) return;
    while (rows_data_next(ask->past, &place)) {
        month_row_info info = {0};
        month_slot_info slot = {0};
        if (!month_row_valid(ask->past, place, &info, digits) || !month_make_slot(place, info.day, &slot)) continue;
        if (month_event_in(past, info.day, info.event_id) || month_event_in(coming, info.day, info.event_id)) continue;
        if (past->count >= past->capacity) {
            *extra_cut = true;
            break;
        }
        month_insert_sorted(past->items, past->count, slot);
        past->count += 1u;
    }
}

static void month_copy_words(rows *builder, uint8_t key, const month_night *night, const char *name) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t words = rows_data_text(night->data, month_place_of(night->slot), core_str_from_cstr(name), digits);
    if (words.len > 0) rows_text_data(builder, key, words);
}

static void month_put_clock(rows *builder, int64_t utc) {
    int64_t local = utc + eutime_offset_s(utc, VENUE_CALENDAR_UTC_OFFSET_S);
    rows_unsigned_data(builder, MONTH_KEY_START, (uint64_t)(local % MONTH_DAY_SECONDS) / MONTH_MINUTE_SECONDS);
}

static void month_emit_night(rows *builder, uint16_t shape, const month_night *night) {
    char digits[ROWS_DIGITS_BYTES];
    uint64_t start = 0;
    rows_begin(builder, shape);
    month_copy_words(builder, MONTH_KEY_ROW, night, "id");
    month_copy_words(builder, MONTH_KEY_TITLE, night, night->short_title ? "title_short" : "title");
    rows_unsigned_data(builder, MONTH_KEY_NIGHT_DAY, (uint64_t)night->slot.day);
    if (core_parse_u64(rows_data_text(night->data, month_place_of(night->slot), core_str_from_cstr("start_at"), digits), &start)) {
        month_put_clock(builder, (int64_t)(start & INT64_MAX));
    }
    month_copy_words(builder, MONTH_KEY_STATE, night, "state");
    rows_unsigned_data(builder, MONTH_KEY_LINE_UP_DUE, night->due);
    month_copy_words(builder, MONTH_KEY_TO_NIGHT, night, "to_night");
}

static month_night month_coming_night(const month_list *coming, uint32_t index, uint64_t due_bits) {
    return (month_night){.data = coming->data, .slot = coming->items[index], .due = month_due_is_marked(due_bits, index)};
}

void month_merge_entries(rows *builder, const month_list *past, const month_list *coming, uint64_t due_bits) {
    uint32_t past_index = 0;
    uint32_t coming_index = 0;
    while (past_index < past->count || coming_index < coming->count) {
        bool take_past = coming_index >= coming->count ||
                         (past_index < past->count && past->items[past_index].day <= coming->items[coming_index].day);
        month_night night = {.data = past->data, .short_title = true};
        if (take_past) {
            night.slot = past->items[past_index];
            past_index += 1u;
        } else {
            night = month_coming_night(coming, coming_index, due_bits);
            coming_index += 1u;
        }
        month_emit_night(builder, MONTH_SHAPE_ENTRY, &night);
    }
}

static void month_emit_later(rows *builder, const month_list *coming, const month_coming_head *head) {
    int32_t next_month = eutime_month_next(eutime_month_first(head->chosen_day));
    for (uint32_t index = 0; index < coming->count; index++) {
        month_night night = month_coming_night(coming, index, head->due_bits);
        night.short_title = true;
        if (night.slot.day >= next_month) month_emit_night(builder, MONTH_SHAPE_LATER, &night);
    }
}

static const char *month_past_state(const month_ask *ask, bool cut) {
    if (!month_read_ready(ask->past_state, ask->past)) return "unread";
    if (rows_data_rest(ask->past, (rows_place){.end = ask->past->bytes}, calendar_view_upcoming_table.shape) > 0) return "cut";
    return cut || ask->past_cut ? "cut" : "whole";
}

static void month_emit_head(rows *builder, const month_ask *ask, const month_coming_head *head, int32_t today) {
    rows_begin(builder, MONTH_SHAPE_MONTH);
    rows_text_data(builder, MONTH_KEY_ROW, core_str_from_cstr("month"));
    if (month_read_ready(ask->coming_state, ask->coming)) {
        rows_unsigned_data(builder, MONTH_KEY_COMING_COUNT, head->nights);
        rows_unsigned_data(builder, MONTH_KEY_COMING_CUT, head->cut);
    }
    if (head->due_read) rows_unsigned_data(builder, MONTH_KEY_DUE_COUNT, head->due_nights);
    rows_unsigned_data(builder, MONTH_KEY_TODAY_DAY, (uint64_t)(today < 0 ? 0 : today));
    rows_unsigned_data(builder, MONTH_KEY_CHOSEN_DAY, (uint64_t)(head->chosen_day < 0 ? 0 : head->chosen_day));
}

void month_emit_month(rows *builder, const month_ask *ask, const month_list *coming, month_coming_head *head) {
    month_slot_info past_items[MONTH_PAST_MAX];
    month_list past = {.data = ask->past, .items = past_items, .capacity = MONTH_PAST_MAX};
    bool past_cut = false;
    int32_t today = words_shown_day(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    month_compute_head(coming, today, head);
    month_collect_past(ask, coming, &past, &past_cut);
    month_emit_head(builder, ask, head, today);
    rows_text_data(builder, MONTH_KEY_PAST, core_str_from_cstr(month_past_state(ask, past_cut)));
    month_merge_entries(builder, &past, coming, head->due_bits);
    month_emit_later(builder, coming, head);
}
