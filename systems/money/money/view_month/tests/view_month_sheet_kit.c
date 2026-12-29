#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "systems/money/money/costs_night/tests/costs_night_kit.h"
#include "systems/money/money/view_month/tests/view_month_sheet_kit.h"

enum { VIEW_MONTH_TEST_JSON_BYTES = 131072, VIEW_MONTH_TEST_OFFSET_S = 7200 };

static costs_month view_month_test_stored_month;
static unsigned char view_month_test_reply[ROWS_TAIL_MAX];
static char view_month_test_json[VIEW_MONTH_TEST_JSON_BYTES];

void view_month_test_reset(int32_t first) {
    (void)first;
    kit_reset();
    memset(&view_month_test_stored_month, 0, sizeof view_month_test_stored_month);
    view_month_test_stored_month.begun = true;
    view_month_test_stored_month.has_lines = true;
    view_month_test_stored_month.net_known = true;
    view_month_test_stored_month.sums_known = true;
    view_month_test_stored_month.left_known = true;
    view_month_test_stored_month.goods.known = true;
}

costs_month *view_month_test_month(void) {
    return &view_month_test_stored_month;
}

costs_book *view_month_test_book(void) {
    return &kit_book;
}

money_venue_venue *view_month_test_venue(void) {
    return &kit_venue;
}

void view_month_test_line_name(uint32_t line, const char *name, size_t length) {
    costs_line *said;
    uint16_t written = 0;
    if (line == 0 || line > COSTS_LINES_CAP) return;
    said = &kit_book.line[line - 1];
    memset(said->name, 0, sizeof said->name);
    while (written < length && written < MONEY_COSTS_NAME_MAX) {
        said->name[written] = name[written];
        written++;
    }
    said->name_bytes = written;
}

uint32_t view_month_test_line(const char *name, uint8_t how, uint8_t result) {
    uint32_t line = kit_line(how, result);
    view_month_test_line_name(line, name, strlen(name));
    return line;
}

void view_month_test_event(uint8_t number, int32_t day, const char *name) {
    money_venue_event *event;
    size_t length;
    kit_event(number, day, 0);
    event = &kit_venue.calendar.events[kit_venue.calendar.n_events - 1];
    length = strlen(name);
    if (length > MONEY_VENUE_TEXT) length = MONEY_VENUE_TEXT;
    memset(event->name, 0, sizeof event->name);
    if (length > 0) memcpy(event->name, name, length);
}

void view_month_test_event_cancel(uint8_t number) {
    kit_cancel(number);
}

uint32_t view_month_test_collect(int32_t first, bool *accepted) {
    view_month_sheet_read read = {.book = &kit_book, .venue = &kit_venue, .month = &view_month_test_stored_month,
                                  .first = first};
    uint32_t bytes = 0;
    if (accepted != NULL) *accepted = view_month_sheet_collect(&read, view_month_test_reply, sizeof view_month_test_reply, &bytes);
    return bytes;
}

static core_str_t view_month_test_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool view_month_test_ready(rows_data *data, uint32_t bytes, rows_place *row) {
    rows_place loose = {0};
    if (!rows_data_open(data, view_month_test_reply, bytes, &view_month_sheet_table)) return false;
    if (rows_data_unnamed(data, &loose) || rows_data_idless(data, &loose)) return false;
    return rows_data_next(data, row);
}

static const char *view_month_test_render(rows_data *data, rows_place row, const rows_words *words) {
    core_buf_t out;
    json_writer_t writer;
    if (!core_buf_init(&out, view_month_test_json, sizeof view_month_test_json - 1)) return "no room";
    if (!json_w_init(&writer, &out)) return "no writer";
    if (!rows_data_write(data, row, words, &writer)) return "not written";
    if (!json_w_done(&writer)) return "not done";
    view_month_test_json[core_buf_str(&out).len] = '\0';
    return rows_data_next(data, &row) ? "two rows" : view_month_test_json;
}

const char *view_month_test_written(int32_t first) {
    static face_words told = {.base_offset_s = VIEW_MONTH_TEST_OFFSET_S};
    const rows_words words = {.place = view_month_test_json, .capacity = sizeof view_month_test_json - 1,
                              .shown = view_month_test_shown, .context = &told, .told = face_words_told, .plain = face_words_plain,
                              .broken = core_str_from_cstr("BROKEN")};
    bool accepted = false;
    uint32_t bytes = view_month_test_collect(first, &accepted);
    rows_data data;
    rows_place row = {0};
    if (!accepted) return "refused";
    if (!view_month_test_ready(&data, bytes, &row)) return "bad data";
    return view_month_test_render(&data, row, &words);
}

bool view_month_test_says(const char *json, const char *words) {
    return strstr(json, words) != NULL;
}
