#include "apps/club/face/month/src/month_internal.h"
#include "lib/base/core/parse.h"
#include "lib/view/words/words.h"

bool month_read_ready(uint8_t state, const rows_data *data) {
    return state == MONTH_READ && data != NULL;
}

static bool month_read_day(const rows_data *data, rows_place place, int32_t *out_day) {
    char digits[ROWS_DIGITS_BYTES];
    uint64_t day = 0;
    if (!core_parse_u64(rows_data_text(data, place, core_str_from_cstr("night_day"), digits), &day)) return false;
    if (day < 1u || day > WORDS_LAST_DAY) return false;
    *out_day = (int32_t)day;
    return true;
}

bool month_row_valid(const rows_data *data, rows_place place, month_row_info *out_info, char digits[ROWS_DIGITS_BYTES]) {
    if (place.end <= place.start || place.start > UINT16_MAX || place.end > UINT16_MAX) return false;
    core_str_t event_id = rows_data_text(data, place, core_str_from_cstr("id"), digits);
    if (event_id.len == 0) return false;
    if (rows_data_text(data, place, core_str_from_cstr("title"), digits).len == 0) return false;
    if (rows_data_text(data, place, core_str_from_cstr("to_night"), digits).len == 0) return false;
    if (!month_read_day(data, place, &out_info->day)) return false;
    out_info->event_id = event_id;
    return true;
}

bool month_make_slot(rows_place place, int32_t day, month_slot_info *out_slot) {
    if (place.end <= place.start || place.start > UINT16_MAX || place.end > UINT16_MAX) return false;
    *out_slot = (month_slot_info){.start = place.start & UINT16_MAX, .end = place.end & UINT16_MAX, .day = day};
    return true;
}

rows_place month_place_of(month_slot_info info) {
    return (rows_place){.start = info.start, .end = info.end};
}

bool month_event_in(const month_list *list, int32_t day, core_str_t event_id) {
    char digits[ROWS_DIGITS_BYTES];
    for (uint32_t index = 0; index < list->count && list->items[index].day <= day; index++) {
        if (list->items[index].day != day) continue;
        core_str_t other = rows_data_text(list->data, month_place_of(list->items[index]), core_str_from_cstr("id"), digits);
        if (core_str_eq(other, event_id)) return true;
    }
    return false;
}

void month_insert_sorted(month_slot_info *items, uint32_t count, month_slot_info added) {
    uint32_t pos = count;
    while (pos > 0 && items[pos - 1u].day > added.day) {
        items[pos] = items[pos - 1u];
        pos -= 1u;
    }
    items[pos] = added;
}

static void month_fill_present(rows *builder, const month_ask *ask) {
    month_slot_info coming_items[MONTH_COMING_MAX];
    month_list coming = {.data = ask->coming, .items = coming_items, .capacity = MONTH_COMING_MAX};
    month_coming_head head = {0};
    month_collect_coming(ask, &coming, &head.cut);
    month_mark_due(ask, &coming, &head);
    month_emit_month(builder, ask, &coming, &head);
}

static void month_fill_unread(rows *builder) {
    rows_begin(builder, MONTH_SHAPE_MONTH);
    rows_text_data(builder, MONTH_KEY_ROW, core_str_from_cstr("month"));
    rows_text_data(builder, MONTH_KEY_PAST, core_str_from_cstr("unread"));
}

void month_fill(rows *builder, const month_ask *ask) {
    if (builder == NULL) return;
    if (ask != NULL) month_fill_present(builder, ask);
    else month_fill_unread(builder);
}

static void month_fill_reply(rows *builder, const void *subject) {
    month_fill(builder, subject);
}

bool month_join(const month_ask *ask, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (ask == NULL || place == NULL || bytes == NULL) return false;
    rows_reply reply = {.fill = month_fill_reply, .subject = ask};
    return rows_collect(&reply, place, capacity, bytes);
}
