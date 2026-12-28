#include "apps/club/face/month/src/month_internal.h"
#include "lib/base/core/buf.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

bool month_read_ready(uint8_t state, const rows_data *data) {
    return state == MONTH_READ && data != NULL;
}

static bool month_read_day(const rows_data *data, rows_place place, int32_t *out_day) {
    char digits[ROWS_DIGITS_BYTES];
    int32_t day = 0;
    core_str_t text = rows_data_text(data, place, core_str_from_cstr("night"), digits);
    if (text.len == 0) return false;
    for (size_t index = 0; index < text.len; index++) {
        unsigned char letter = (unsigned char)text.ptr[index];
        if (letter < '0' || letter > '9') return false;
        int32_t digit = (int32_t)(letter - '0');
        if (day > (WORDS_LAST_DAY - digit) / 10) return false;
        day = day * 10 + digit;
    }
    if (day < 1) return false;
    *out_day = day;
    return true;
}

bool month_row_valid(const rows_data *data, rows_place place, month_row_info *out_info, char digits[ROWS_DIGITS_BYTES]) {
    if (place.end <= place.start || place.start > UINT16_MAX || place.end > UINT16_MAX) return false;
    core_str_t event_id = rows_data_text(data, place, core_str_from_cstr("event"), digits);
    if (event_id.len == 0) return false;
    if (rows_data_text(data, place, core_str_from_cstr("title"), digits).len == 0) return false;
    if (rows_data_text(data, place, core_str_from_cstr("to"), digits).len == 0) return false;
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
        core_str_t other = rows_data_text(list->data, month_place_of(list->items[index]), core_str_from_cstr("event"), digits);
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

static void month_format_headline(const month_coming_head *head, bool coming_ready, char place[MONTH_HEADLINE_BYTES], core_str_t *out) {
    core_buf_t buf;
    (void)core_buf_init(&buf, place, MONTH_HEADLINE_BYTES);
    if (!coming_ready) {
        core_buf_put_str(&buf, core_str_from_cstr("The coming nights could not be read just now."));
    } else if (head->cut) {
        core_buf_put_str(&buf, core_str_from_cstr("More than "));
        core_buf_put_u64(&buf, head->nights);
        core_buf_put_str(&buf, core_str_from_cstr(head->nights == 1u ? " night to come" : " nights to come"));
    } else if (head->nights == 0u) {
        core_buf_put_str(&buf, core_str_from_cstr("No nights to come"));
    } else {
        core_buf_put_u64(&buf, head->nights);
        core_buf_put_str(&buf, core_str_from_cstr(head->nights == 1u ? " night to come" : " nights to come"));
    }
    *out = core_buf_str(&buf);
}

static void month_put_date_col(rows *builder, uint8_t key, int32_t day) {
    char date[WORDS_DATE_BYTES];
    size_t length = words_date_text(day, date, sizeof date);
    rows_text_data(builder, key, (core_str_t){.ptr = date, .len = length});
}

static void month_emit_header(rows *builder, const month_header_info *info) {
    rows_begin(builder, MONTH_SHAPE_MONTH);
    rows_text_data(builder, MONTH_KEY_ROW, core_str_from_cstr("month"));
    rows_text_data(builder, MONTH_KEY_HEADLINE, info->headline);
    month_put_date_col(builder, MONTH_KEY_TODAY, info->today);
    month_put_date_col(builder, MONTH_KEY_CHOSEN, info->chosen);
    rows_text_data(builder, MONTH_KEY_EMPTY_WORDS,
                   core_str_from_cstr(info->past_cut ? "No event shown for this day. Older nights may be missing." : "No event on this day."));
}

void month_emit_past_trouble(rows *builder) {
    rows_begin(builder, MONTH_SHAPE_TROUBLE);
    rows_text_data(builder, MONTH_KEY_ROW, core_str_from_cstr("past_failed"));
    rows_text_data(builder, MONTH_KEY_TEXT, core_str_from_cstr("The earlier nights could not be read just now."));
}

void month_finish_header(rows *builder, const month_ask *ask, const month_coming_head *head, const month_header_info *base) {
    char headline_buf[MONTH_HEADLINE_BYTES];
    core_str_t headline = {0};
    month_format_headline(head, month_read_ready(ask->coming_state, ask->coming), headline_buf, &headline);
    month_header_info info = {.headline = headline, .today = base->today, .chosen = base->chosen, .past_cut = base->past_cut};
    month_emit_header(builder, &info);
    month_emit_need(builder, head->due_nights);
}

static void month_fill_present(rows *builder, const month_ask *ask) {
    month_slot_info coming_items[MONTH_COMING_MAX];
    month_list coming = {.data = ask->coming, .items = coming_items, .capacity = MONTH_COMING_MAX};
    month_coming_head head = {0};
    int32_t today = words_shown_day(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    month_collect_coming(ask, &coming, &head.cut);
    month_compute_head(&coming, today, &head);
    month_mark_due(ask, &coming, &head);
    month_emit_with_coming(builder, ask, &coming, &head);
}

void month_fill(rows *builder, const month_ask *ask) {
    char headline_buf[MONTH_HEADLINE_BYTES];
    month_coming_head head = {0};
    core_str_t headline = {0};
    if (builder == NULL) return;
    if (ask != NULL) {
        month_fill_present(builder, ask);
        return;
    }
    month_format_headline(&head, false, headline_buf, &headline);
    month_header_info info = {.headline = headline, .past_cut = true};
    month_emit_header(builder, &info);
    month_emit_past_trouble(builder);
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
