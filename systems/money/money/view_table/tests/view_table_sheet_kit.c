#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "systems/money/money/view_table/tests/view_table_sheet_kit.h"

enum {
    TABLE_TEST_JSON_BYTES = 262144,
    TABLE_TEST_OFFSET_S = 7200,
    TABLE_TEST_EVENING_S = 36000,
    TABLE_TEST_LENGTH_S = 21600,
    TABLE_TEST_CANCELLED = 3
};

costs_book table_test_book;
money_venue_venue table_test_venue;
money_sales_shared_sales table_test_sales;
costs_month table_test_month;
costs_gaps table_test_gaps;
view_table_scratch table_test_scratch;
unsigned char table_test_reply[ROWS_TAIL_MAX];
static char table_test_json[TABLE_TEST_JSON_BYTES];

void table_test_reset(void) {
    memset(&table_test_book, 0, sizeof table_test_book);
    memset(&table_test_venue, 0, sizeof table_test_venue);
    memset(&table_test_sales, 0, sizeof table_test_sales);
    memset(&table_test_month, 0, sizeof table_test_month);
    memset(&table_test_gaps, 0, sizeof table_test_gaps);
    memset(&table_test_scratch, 0, sizeof table_test_scratch);
}

void table_test_id(uint8_t identity[MONEY_COSTS_ID_BYTES], uint8_t number) {
    memset(identity, number, MONEY_COSTS_ID_BYTES);
}

static uint32_t next_fact(void) {
    table_test_book.last_fact++;
    return table_test_book.last_fact;
}

void table_test_line_name(uint32_t line, const char *name, size_t length) {
    costs_line *said;
    uint16_t written = 0;
    if (line == 0 || line > COSTS_LINES_CAP) return;
    said = &table_test_book.line[line - 1u];
    memset(said->name, 0, sizeof said->name);
    while (written < length && written < MONEY_COSTS_NAME_MAX) {
        said->name[written] = name[written];
        written++;
    }
    said->name_bytes = written;
}

uint32_t table_test_line(const char *name, uint8_t how, uint8_t result) {
    if (table_test_book.n_lines >= COSTS_LINES_CAP) return 0;
    costs_line *line = &table_test_book.line[table_test_book.n_lines];
    table_test_book.n_lines++;
    line->how = how;
    line->result = result;
    line->fact = next_fact();
    line->added_day = TABLE_TEST_SINCE;
    table_test_line_name(table_test_book.n_lines, name, strlen(name));
    return table_test_book.n_lines;
}

void table_test_rate(uint32_t line, int32_t since_day, int64_t cents, bool estimated) {
    if (table_test_book.n_rates >= COSTS_RATES_CAP) return;
    money_costs_rate_set *said = &table_test_book.rate[table_test_book.n_rates].said;
    table_test_book.n_rates++;
    said->fact = next_fact();
    said->line = line;
    said->since_day = since_day;
    said->amount_days = MONEY_COSTS_WEEKDAYS_ALL;
    said->state = MONEY_COSTS_RATE_IS_SET;
    said->estimated = estimated ? 1u : 0u;
    for (uint32_t day = 0; day < MONEY_COSTS_WEEKDAYS; day++) said->amounts[day] = cents;
}

void table_test_usual(uint32_t line, int32_t since_day, uint32_t quarters) {
    if (table_test_book.n_usual >= COSTS_USUAL_CAP) return;
    money_costs_usual_set *said = &table_test_book.usual[table_test_book.n_usual];
    table_test_book.n_usual++;
    said->fact = next_fact();
    said->line = line;
    said->since_day = since_day;
    said->number = quarters;
    said->days = MONEY_COSTS_WEEKDAYS_ALL;
    said->state = MONEY_COSTS_USUAL_IS_SET;
}

void table_test_position(uint32_t line, uint8_t position) {
    if (table_test_book.n_positions >= COSTS_POSITIONS_CAP) return;
    costs_position *said = &table_test_book.position[table_test_book.n_positions];
    table_test_book.n_positions++;
    said->fact = next_fact();
    said->line = line;
    said->since_day = TABLE_TEST_SINCE;
    said->position = position;
    said->state = MONEY_COSTS_POSITION_IS_SET;
}

void table_test_entry_add(table_test_entry given) {
    if (table_test_book.n_entries >= COSTS_ENTRIES_CAP) return;
    money_costs_entry_set *said = &table_test_book.entry[table_test_book.n_entries].said;
    table_test_book.n_entries++;
    said->fact = next_fact();
    said->line = given.line;
    said->day = given.day;
    said->state = MONEY_COSTS_ENTRY_REAL;
    said->amount_cents = given.cents;
    if (given.event != 0u) table_test_id(said->event, given.event);
}

void table_test_vat(uint16_t bar, uint16_t door, uint8_t said) {
    if (table_test_book.n_income >= COSTS_INCOME_CAP) return;
    money_costs_income_vat_set *fact = &table_test_book.income[table_test_book.n_income];
    table_test_book.n_income++;
    fact->fact = next_fact();
    fact->since_day = TABLE_TEST_SINCE;
    fact->bar_vat = bar;
    fact->door_vat = door;
    fact->said = said;
    fact->state = MONEY_COSTS_INCOME_VAT_IS_SET;
}

void table_test_sales_add(int32_t day, int64_t bar, int64_t door) {
    if (table_test_sales.n_nights >= MONEY_SALES_SHARED_NIGHTS_CAP) return;
    money_sales_shared_night *night = &table_test_sales.nights[table_test_sales.n_nights];
    table_test_sales.n_nights++;
    night->night = day;
    night->source = MONEY_SOURCE_TOTALS;
    night->bar_cents = bar;
    night->door_cents = door;
}

void table_test_event(uint8_t number, int32_t day, const char *name, uint8_t series) {
    if (table_test_venue.calendar.n_events >= MONEY_VENUE_EVENTS_CAP) return;
    money_venue_event *event = &table_test_venue.calendar.events[table_test_venue.calendar.n_events];
    int64_t start = eutime_night_start_utc(day, MONEY_VENUE_UTC_OFFSET_S) + TABLE_TEST_EVENING_S;
    size_t length = strlen(name);
    table_test_venue.calendar.n_events++;
    event->used = 1u;
    event->core.brand = 1u;
    event->core.start_utc = start;
    event->core.end_utc = start + TABLE_TEST_LENGTH_S;
    table_test_id(event->core.event_id, number);
    if (series != 0u) table_test_id(event->series, series);
    if (length > MONEY_VENUE_TEXT) length = MONEY_VENUE_TEXT;
    memset(event->name, 0, sizeof event->name);
    if (length > 0u) memcpy(event->name, name, length);
}

void table_test_event_cancel(uint8_t number) {
    uint8_t identity[MONEY_COSTS_ID_BYTES];
    table_test_id(identity, number);
    for (size_t index = 0; index < MONEY_VENUE_EVENTS_CAP; index++) {
        money_venue_event *event = &table_test_venue.calendar.events[index];
        if (event->used != 0u && memcmp(event->core.event_id, identity, sizeof identity) == 0) {
            event->core.status = TABLE_TEST_CANCELLED;
        }
    }
}

void table_test_reckon(int32_t first, int32_t tonight) {
    costs_month_input input = {.book = &table_test_book, .venue = &table_test_venue, .sales = &table_test_sales,
                               .first = first, .tonight = tonight};
    costs_month_reckon(&input, &table_test_scratch.month_work, &table_test_month);
    costs_gaps_find(&input, &table_test_scratch.month_work, &table_test_gaps);
}

uint32_t table_test_collect_after(const table_test_ask *ask, bool *accepted) {
    costs_month_input input = {.book = &table_test_book, .venue = &table_test_venue, .sales = &table_test_sales,
                               .first = ask->first, .tonight = ask->tonight};
    view_table_sheet_read read = {.input = &input, .month = &table_test_month, .gaps = &table_test_gaps,
                                  .scratch = &table_test_scratch, .after = ask->after, .part = ask->part};
    uint32_t bytes = 0;
    bool collected = view_table_sheet_collect(&read, table_test_reply, sizeof table_test_reply, &bytes);
    if (accepted != NULL) *accepted = collected;
    return bytes;
}

uint32_t table_test_collect(int32_t first, int32_t tonight, uint32_t part, bool *accepted) {
    const table_test_ask ask = {.first = first, .tonight = tonight, .part = part};
    return table_test_collect_after(&ask, accepted);
}

static core_str_t test_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *write_rows(rows_data *data, const rows_words *words, core_buf_t *out) {
    rows_place row = {0};
    json_writer_t writer;
    uint32_t count = 0;
    core_buf_put_char(out, '[');
    while (rows_data_next(data, &row)) {
        if (count > 0u) core_buf_put_char(out, ',');
        if (!json_w_init(&writer, out) || !rows_data_write(data, row, words, &writer) || !json_w_done(&writer)) return "not written";
        count++;
    }
    core_buf_put_char(out, ']');
    if (core_buf_overflow(out)) return "overflow";
    table_test_json[core_buf_str(out).len] = '\0';
    return NULL;
}

static const rows_table *table_for_part(uint32_t part) {
    if (part == VIEW_TABLE_PART_HEAD) return &view_table_head_table;
    if (part == VIEW_TABLE_PART_BILLS) return &view_table_bills_table;
    if (part == VIEW_TABLE_PART_SUGS) return &view_table_sugs_table;
    return &view_table_nights_table;
}

static const char *render_reply(uint32_t bytes, uint32_t part) {
    static face_words told = {.base_offset_s = TABLE_TEST_OFFSET_S};
    const rows_words words = {.place = table_test_json, .capacity = sizeof table_test_json - 1u,
                              .shown = test_shown, .context = &told, .told = face_words_told,
                              .broken = core_str_from_cstr("BROKEN")};
    rows_data data;
    rows_place loose = {0};
    core_buf_t out;
    const char *fault;
    if (bytes == 0u) return "[]";
    if (!rows_data_open(&data, table_test_reply, bytes, table_for_part(part))) return "bad data";
    if (rows_data_unnamed(&data, &loose) || rows_data_idless(&data, &loose)) return "bad ids";
    if (!core_buf_init(&out, table_test_json, sizeof table_test_json - 1u)) return "no room";
    fault = write_rows(&data, &words, &out);
    return fault != NULL ? fault : table_test_json;
}

const char *table_test_written_after(int32_t first, int32_t tonight, uint32_t part, core_str_t after) {
    bool accepted = false;
    const table_test_ask ask = {.first = first, .tonight = tonight, .part = part, .after = after};
    uint32_t bytes = table_test_collect_after(&ask, &accepted);
    return accepted ? render_reply(bytes, part) : "refused";
}

const char *table_test_written(int32_t first, int32_t tonight, uint32_t part) {
    return table_test_written_after(first, tonight, part, (core_str_t){0});
}

bool table_test_says(const char *json, const char *words) {
    return strstr(json, words) != NULL;
}
