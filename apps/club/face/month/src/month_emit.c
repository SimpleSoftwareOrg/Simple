#include "apps/club/face/month/src/month_internal.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

static void month_state_flags(const rows_data *data, rows_place place, bool *chosen_ok, bool *counted_ok) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t state = rows_data_text(data, place, core_str_from_cstr("state"), digits);
    bool cancelled = core_str_eq(state, core_str_from_cstr("cancelled"));
    *chosen_ok = !cancelled;
    *counted_ok = !cancelled && !core_str_eq(state, core_str_from_cstr("draft")) && !core_str_eq(state, core_str_from_cstr("hidden"));
}

static void month_note_coming_item(const month_list *coming, uint32_t index, month_coming_head *head, int32_t *last_day) {
    int32_t day = coming->items[index].day;
    bool chosen_ok = false;
    bool counted_ok = false;
    month_state_flags(coming->data, month_place_of(coming->items[index]), &chosen_ok, &counted_ok);
    if (!head->has_chosen && chosen_ok) {
        head->chosen_day = day;
        head->has_chosen = true;
    }
    if (counted_ok && day != *last_day) {
        head->nights += 1u;
        *last_day = day;
    }
}

void month_compute_head(const month_list *coming, int32_t today, month_coming_head *head) {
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

static core_str_t month_time_words(core_str_t start) {
    core_str_t prefix = core_str_from_cstr("since ");
    if (core_str_starts_with(start, prefix)) {
        return (core_str_t){.ptr = start.ptr + prefix.len, .len = start.len - prefix.len};
    }
    return start;
}

static void month_emit_entry(rows *builder, const rows_data *data, month_slot_info info, bool is_due) {
    char digits[ROWS_DIGITS_BYTES];
    char date[WORDS_DATE_BYTES];
    rows_place place = month_place_of(info);
    core_str_t event_id = rows_data_text(data, place, core_str_from_cstr("event"), digits);
    core_str_t row_id = rows_data_text(data, place, core_str_from_cstr("id"), digits);
    size_t date_len = words_date_text(info.day, date, sizeof date);
    rows_begin(builder, MONTH_SHAPE_ENTRY);
    rows_text_data(builder, MONTH_KEY_ROW, row_id.len > 0 ? row_id : event_id);
    rows_text_data(builder, MONTH_KEY_DAY, (core_str_t){.ptr = date, .len = date_len});
    rows_text_data(builder, MONTH_KEY_TEXT, rows_data_text(data, place, core_str_from_cstr("title"), digits));
    rows_text_data(builder, MONTH_KEY_TIME, month_time_words(rows_data_text(data, place, core_str_from_cstr("start"), digits)));
    month_emit_entry_state(builder, rows_data_text(data, place, core_str_from_cstr("state_words"), digits), is_due);
    rows_text_data(builder, MONTH_KEY_TO, rows_data_text(data, place, core_str_from_cstr("to"), digits));
}

void month_merge_entries(rows *builder, const month_list *past, const month_list *coming, uint64_t due_bits) {
    uint32_t past_index = 0;
    uint32_t coming_index = 0;
    while (past_index < past->count || coming_index < coming->count) {
        bool take_past = coming_index >= coming->count ||
                         (past_index < past->count && past->items[past_index].day <= coming->items[coming_index].day);
        if (take_past) {
            month_emit_entry(builder, past->data, past->items[past_index], false);
            past_index += 1u;
        } else {
            month_emit_entry(builder, coming->data, coming->items[coming_index],
                             month_due_is_marked(due_bits, coming_index));
            coming_index += 1u;
        }
    }
}

static bool month_past_rest_cut(const month_ask *ask) {
    if (!month_read_ready(ask->past_state, ask->past)) return true;
    return ask->past_cut || rows_data_rest(ask->past, (rows_place){.end = ask->past->bytes}, calendar_view_upcoming_table.shape) > 0;
}

void month_emit_with_coming(rows *builder, const month_ask *ask, const month_list *coming, const month_coming_head *head) {
    month_slot_info past_items[MONTH_PAST_MAX];
    month_list past = {.data = ask->past, .items = past_items, .capacity = MONTH_PAST_MAX};
    bool past_cut = month_past_rest_cut(ask);
    int32_t today = words_shown_day(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    month_collect_past(ask, coming, &past, &past_cut);
    month_header_info base = {.today = today, .chosen = head->chosen_day, .past_cut = past_cut};
    month_finish_header(builder, ask, head, &base);
    month_merge_entries(builder, &past, coming, head->due_bits);
    if (!month_read_ready(ask->past_state, ask->past)) month_emit_past_trouble(builder);
    month_emit_after_month(builder, coming, head->chosen_day, head->due_bits);
}
