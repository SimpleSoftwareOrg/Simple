#include "apps/club/face/month/tests/month_kit.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { KIT_PLACE_BYTES = 65488, KIT_TEXTS = 192, KIT_HOUR_S = 3600, KIT_MINUTE_S = 60, KIT_START_HOUR = 22 };

month_kit_view month_kit_seen;

static unsigned char kit_coming_place[KIT_PLACE_BYTES];
static unsigned char kit_past_place[KIT_PLACE_BYTES];
static unsigned char kit_due_place[KIT_PLACE_BYTES];
static unsigned char kit_out_place[KIT_PLACE_BYTES];
static char kit_texts[KIT_TEXTS][MONTH_KIT_WORD_BYTES];
static uint32_t kit_next_text;

static char *kit_text_room(void) {
    char *room = kit_texts[kit_next_text % KIT_TEXTS];
    kit_next_text += 1u;
    return room;
}

int32_t month_kit_day(const char *iso) {
    int32_t day = 0;
    return eutime_day_from_text(core_str_from_cstr(iso), &day) ? day : 0;
}

int64_t month_kit_utc(const char *iso, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(month_kit_day(iso), hour * KIT_HOUR_S + minute * KIT_MINUTE_S, VENUE_CALENDAR_UTC_OFFSET_S);
}

month_kit_row month_kit_make(const char *event, const char *title, const char *iso, const char *state) {
    core_buf_t link;
    core_buf_start(&link, kit_text_room(), MONTH_KIT_WORD_BYTES);
    core_buf_put_str(&link, core_str_from_cstr("night:"));
    core_buf_put_str(&link, core_str_from_cstr(iso));
    return (month_kit_row){.event = event, .title = title, .state = state, .link = core_buf_cstr(&link), .day = month_kit_day(iso)};
}

const char *month_kit_numbered(const char *word, uint32_t number) {
    core_buf_t text;
    core_buf_start(&text, kit_text_room(), MONTH_KIT_WORD_BYTES);
    core_buf_put_str(&text, core_str_from_cstr(word));
    core_buf_put_u64(&text, number);
    return core_buf_cstr(&text);
}

const char *month_kit_iso(int32_t day) {
    char *room = kit_text_room();
    room[words_date_text(day, room, WORDS_DATE_BYTES)] = '\0';
    return room;
}

static void kit_put_upcoming(rows *builder, const void *subject) {
    const month_kit_rows *spec = subject;
    for (uint32_t index = 0; index < spec->count; index++) {
        const month_kit_row *item = &spec->rows[index];
        rows_begin(builder, CALENDAR_VIEW_SHAPE_UPCOMING);
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(item->event));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE, core_str_from_cstr(item->title));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TITLE_SHORT, core_str_from_cstr(item->title));
        rows_text_data(builder, CALENDAR_VIEW_KEY_STATE, core_str_from_cstr(item->state));
        rows_text_data(builder, CALENDAR_VIEW_KEY_TO_NIGHT, core_str_from_cstr(item->link));
        rows_signed_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, item->day);
        rows_signed_data(builder, CALENDAR_VIEW_KEY_START_AT,
                         eutime_local_to_utc(item->day, KIT_START_HOUR * KIT_HOUR_S, VENUE_CALENDAR_UTC_OFFSET_S));
    }
    if (spec->rest > 0) rows_rest(builder, CALENDAR_VIEW_SHAPE_UPCOMING, spec->rest);
}

static void kit_put_due(rows *builder, const void *subject) {
    const month_kit_rows *spec = subject;
    for (uint32_t index = 0; index < spec->count; index++) {
        rows_begin(builder, CALENDAR_VIEW_SHAPE_LINE_UP_DUE);
        rows_text_data(builder, CALENDAR_VIEW_KEY_ROW, core_str_from_cstr(spec->rows[index].event));
        rows_signed_data(builder, CALENDAR_VIEW_KEY_NIGHT_DAY, spec->rows[index].day);
    }
}

typedef struct kit_source {
    const month_kit_rows *spec;
    rows_fill_fn fill;
    const rows_table *table;
    unsigned char *place;
} kit_source;

static bool kit_open(const kit_source *source, rows_data *data) {
    uint32_t bytes = 0;
    if (source->spec == NULL) return true;
    if (!rows_collect(&(rows_reply){.fill = source->fill, .subject = source->spec}, source->place, KIT_PLACE_BYTES, &bytes)) return false;
    return rows_data_open(data, source->place, bytes, source->table);
}

static void kit_copy(char *dest, size_t capacity, core_str_t value) {
    size_t length = value.len < capacity - 1u ? value.len : capacity - 1u;
    if (length > 0u) memcpy(dest, value.ptr, length);
    dest[length] = '\0';
}

typedef struct kit_row {
    const rows_data *data;
    rows_place place;
} kit_row;

static void kit_cell(char *dest, size_t capacity, kit_row row, const char *name) {
    char digits[ROWS_DIGITS_BYTES];
    kit_copy(dest, capacity, rows_data_text(row.data, row.place, core_str_from_cstr(name), digits));
}

static void kit_day_cell(char dest[MONTH_KIT_WORD_BYTES], kit_row row, const char *name) {
    uint64_t day = 0;
    kit_cell(dest, MONTH_KIT_WORD_BYTES, row, name);
    for (const char *digit = dest; *digit != '\0'; digit++) day = day * 10u + (uint64_t)(*digit - '0');
    if (dest[0] != '\0') dest[words_date_text((int64_t)day, dest, WORDS_DATE_BYTES)] = '\0';
}

rows_table month_kit_list(const char *list) {
    const rows_list *found = rows_table_list(&month_table, month_table.shape, core_str_from_cstr(list));
    rows_table table = {0};
    if (found == NULL) return table;
    table.shape = found->shape;
    for (uint8_t index = 0; index < month_table.column_count; index++) {
        if (month_table.columns[index].shape != found->shape) continue;
        if (table.column_count == 0u) table.columns = &month_table.columns[index];
        table.column_count += 1u;
    }
    return table;
}

static uint32_t kit_read_nights(const rows_data *outer, rows_place root, const char *list, month_kit_night nights[MONTH_KIT_ROWS]) {
    rows_table table = month_kit_list(list);
    rows_place place = {0};
    rows_data inner;
    uint32_t count = 0;
    if (!rows_data_open(&inner, outer->tail + root.start, root.end - root.start, &table)) return 0;
    while (count < MONTH_KIT_ROWS && rows_data_next(&inner, &place)) {
        month_kit_night *night = &nights[count++];
        kit_row row = {.data = &inner, .place = place};
        kit_cell(night->event, sizeof night->event, row, "id");
        kit_cell(night->title, sizeof night->title, row, "title");
        kit_cell(night->title_short, sizeof night->title_short, row, "title_short");
        kit_day_cell(night->day, row, "night_day");
        kit_cell(night->start, sizeof night->start, row, "start_at");
        kit_cell(night->state, sizeof night->state, row, "state");
        kit_cell(night->due, sizeof night->due, row, "line_up_due");
        kit_cell(night->link, sizeof night->link, row, "to_night");
    }
    return count;
}

static void kit_read_out(const rows_data *out) {
    month_kit_view *seen = &month_kit_seen;
    rows_place root = {0};
    while (rows_data_next(out, &root)) {
        kit_row row = {.data = out, .place = root};
        seen->outer_count += 1u;
        kit_cell(seen->coming_count, sizeof seen->coming_count, row, "coming_count");
        kit_cell(seen->coming_cut, sizeof seen->coming_cut, row, "coming_cut");
        kit_cell(seen->due_count, sizeof seen->due_count, row, "due_count");
        kit_day_cell(seen->today, row, "today_day");
        kit_day_cell(seen->chosen, row, "chosen_day");
        kit_cell(seen->past, sizeof seen->past, row, "past");
        seen->entry_count = kit_read_nights(out, root, "entries", seen->entries);
        seen->later_count = kit_read_nights(out, root, "later", seen->later);
    }
}

bool month_kit_run(const month_kit_ask *asked) {
    static rows_data coming;
    static rows_data past;
    static rows_data due;
    rows_data out = {0};
    uint32_t bytes = 0;
    memset(&month_kit_seen, 0, sizeof month_kit_seen);
    if (!kit_open(&(kit_source){asked->coming, kit_put_upcoming, &calendar_view_upcoming_table, kit_coming_place}, &coming)) return false;
    if (!kit_open(&(kit_source){asked->past, kit_put_upcoming, &calendar_view_upcoming_table, kit_past_place}, &past)) return false;
    if (!kit_open(&(kit_source){asked->due, kit_put_due, &calendar_view_line_up_due_table, kit_due_place}, &due)) return false;
    month_ask ask = {.coming = asked->coming != NULL ? &coming : NULL, .past = asked->past != NULL ? &past : NULL,
                     .due = asked->due != NULL ? &due : NULL, .now_utc = asked->now_utc, .coming_state = asked->coming_state,
                     .past_state = asked->past_state, .due_state = asked->due_state,
                     .coming_cut = asked->coming_cut, .past_cut = asked->past_cut};
    if (!month_join(&ask, kit_out_place, sizeof kit_out_place, &bytes)) return false;
    if (!rows_data_open(&out, kit_out_place, bytes, &month_table)) return false;
    kit_read_out(&out);
    return true;
}

bool month_kit_run_both(const month_kit_rows *coming, const month_kit_rows *past, int64_t now_utc) {
    month_kit_ask ask = {.coming = coming, .past = past, .now_utc = now_utc, .coming_state = MONTH_READ, .past_state = MONTH_READ};
    return month_kit_run(&ask);
}
