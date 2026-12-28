#include "apps/club/face/month/src/month_internal.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"

static bool month_counted_state(const rows_data *data, rows_place place) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t state = rows_data_text(data, place, core_str_from_cstr("state"), digits);
    return !core_str_eq(state, core_str_from_cstr("cancelled")) &&
           !core_str_eq(state, core_str_from_cstr("draft")) &&
           !core_str_eq(state, core_str_from_cstr("hidden"));
}

static bool month_chosen_state(const rows_data *data, rows_place place) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t state = rows_data_text(data, place, core_str_from_cstr("state"), digits);
    return !core_str_eq(state, core_str_from_cstr("cancelled"));
}

static bool month_day_seen_in_items(const rows_data *coming, const month_slot_info *items, uint32_t count, int32_t day) {
    for (uint32_t index = 0; index < count; index++) {
        if (items[index].day == day && month_counted_state(coming, month_place_of(items[index]))) return true;
    }
    return false;
}

typedef struct month_head_scan {
    const rows_data *coming;
    month_slot_info *items;
    month_coming_head *head;
    uint32_t count;
    int32_t today;
} month_head_scan;

static bool month_make_slot(rows_place place, int32_t day, month_slot_info *out_slot) {
    if (place.end <= place.start || place.start > UINT16_MAX || place.end > UINT16_MAX) return false;
    *out_slot = (month_slot_info){.start = place.start & UINT16_MAX, .end = place.end & UINT16_MAX, .day = day};
    return true;
}

static void month_note_head_row(const month_head_scan *scan, rows_place place, int32_t day) {
    if (day < scan->today) return;
    if (!scan->head->has_chosen && month_chosen_state(scan->coming, place)) {
        scan->head->chosen_day = day;
        scan->head->has_chosen = true;
    }
    if (month_counted_state(scan->coming, place) && !month_day_seen_in_items(scan->coming, scan->items, scan->count, day)) {
        scan->head->nights += 1u;
    }
}

static bool month_row_event_seen(const rows_data *data, const month_slot_info *items, uint32_t count, rows_place place) {
    char digits[ROWS_DIGITS_BYTES];
    core_str_t event_id = rows_data_text(data, place, core_str_from_cstr("event"), digits);
    return month_event_in(data, items, count, event_id);
}

static bool month_take_head_row(month_head_scan *scan, rows_place place, int32_t day) {
    month_slot_info slot;
    if (!month_make_slot(place, day, &slot)) return true;
    if (month_row_event_seen(scan->coming, scan->items, scan->count, place)) return true;
    if (scan->count >= MONTH_COMING_MAX) {
        scan->head->cut = true;
        return false;
    }
    month_note_head_row(scan, place, day);
    scan->items[scan->count] = slot;
    scan->count += 1u;
    return true;
}

void month_scan_coming_head(const month_ask *ask, int32_t today, month_coming_head *head) {
    rows_place place = {0};
    month_slot_info items[MONTH_COMING_MAX];
    month_head_scan scan = {.coming = ask->coming, .items = items, .head = head, .today = today};
    *head = (month_coming_head){.chosen_day = today};
    if (!month_read_ready(ask->coming_state, ask->coming)) return;
    head->cut = rows_data_rest(ask->coming, (rows_place){.end = ask->coming->bytes}, calendar_view_upcoming_table.shape) > 0;
    while (rows_data_next(ask->coming, &place)) {
        int32_t day = 0;
        if (!month_row_valid(ask->coming, place, &day)) continue;
        if (!month_take_head_row(&scan, place, day)) break;
    }
}

static core_str_t month_time_words(core_str_t start) {
    core_str_t prefix = core_str_from_cstr("since ");
    if (core_str_starts_with(start, prefix)) {
        return (core_str_t){.ptr = start.ptr + prefix.len, .len = start.len - prefix.len};
    }
    return start;
}

static void month_emit_entry(rows *builder, const rows_data *data, month_slot_info info) {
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
    rows_text_data(builder, MONTH_KEY_STATE, rows_data_text(data, place, core_str_from_cstr("state_words"), digits));
    rows_text_data(builder, MONTH_KEY_TO, rows_data_text(data, place, core_str_from_cstr("to"), digits));
}

static bool month_coming_has_event(const month_ask *ask, core_str_t event_id) {
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    uint32_t seen = 0;
    int32_t day = 0;
    if (!month_read_ready(ask->coming_state, ask->coming)) return false;
    while (seen < MONTH_COMING_MAX && rows_data_next(ask->coming, &place)) {
        if (!month_row_valid(ask->coming, place, &day)) continue;
        seen += 1u;
        if (core_str_eq(rows_data_text(ask->coming, place, core_str_from_cstr("event"), digits), event_id)) return true;
    }
    return false;
}

static uint32_t month_collect_past(const month_ask *ask, month_slot_info items[MONTH_PAST_MAX], bool *extra_cut) {
    uint32_t count = 0;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    while (rows_data_next(ask->past, &place)) {
        int32_t day = 0;
        month_slot_info slot;
        if (!month_row_valid(ask->past, place, &day) || !month_make_slot(place, day, &slot)) continue;
        core_str_t event_id = rows_data_text(ask->past, place, core_str_from_cstr("event"), digits);
        if (month_event_in(ask->past, items, count, event_id) || month_coming_has_event(ask, event_id)) continue;
        if (count >= MONTH_PAST_MAX) {
            *extra_cut = true;
            break;
        }
        month_insert_sorted(items, count, slot);
        count += 1u;
    }
    return count;
}

int32_t month_emit_past(rows *builder, const month_ask *ask, bool *extra_cut) {
    month_slot_info items[MONTH_PAST_MAX];
    int32_t last_day = 0;
    if (!month_read_ready(ask->past_state, ask->past)) return 0;
    uint32_t count = month_collect_past(ask, items, extra_cut);
    for (uint32_t index = 0; index < count; index++) {
        month_emit_entry(builder, ask->past, items[index]);
        last_day = items[index].day;
    }
    return last_day;
}

static uint32_t month_collect_coming(const month_ask *ask, month_slot_info items[MONTH_COMING_MAX]) {
    uint32_t count = 0;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    while (rows_data_next(ask->coming, &place) && count < MONTH_COMING_MAX) {
        int32_t day = 0;
        month_slot_info slot;
        if (!month_row_valid(ask->coming, place, &day) || !month_make_slot(place, day, &slot)) continue;
        if (month_event_in(ask->coming, items, count, rows_data_text(ask->coming, place, core_str_from_cstr("event"), digits))) continue;
        month_insert_sorted(items, count, slot);
        count += 1u;
    }
    return count;
}

void month_emit_coming(rows *builder, const month_ask *ask, int32_t min_day) {
    month_slot_info items[MONTH_COMING_MAX];
    if (!month_read_ready(ask->coming_state, ask->coming)) return;
    uint32_t count = month_collect_coming(ask, items);
    for (uint32_t index = 0; index < count; index++) {
        if (items[index].day < min_day) continue;
        month_emit_entry(builder, ask->coming, items[index]);
    }
}
