#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "lib/view/face/face_words.h"
#include "systems/money/money/costs_night/tests/costs_night_kit.h"
#include "systems/money/money/view_gaps/tests/view_gaps_sheet_kit.h"

enum { VIEW_GAPS_TEST_JSON_BYTES = 131072, VIEW_GAPS_TEST_OFFSET_S = 7200 };

static costs_month view_gaps_test_stored_month;
static costs_gaps view_gaps_test_stored_gaps;
static unsigned char view_gaps_test_reply[ROWS_TAIL_MAX];
static char view_gaps_test_json[VIEW_GAPS_TEST_JSON_BYTES];

void view_gaps_test_reset(int32_t first) {
    (void)first;
    costs_night_kit_reset();
    memset(&view_gaps_test_stored_month, 0, sizeof view_gaps_test_stored_month);
    memset(&view_gaps_test_stored_gaps, 0, sizeof view_gaps_test_stored_gaps);
    view_gaps_test_stored_month.begun = true;
    view_gaps_test_stored_month.has_lines = true;
}

costs_month *view_gaps_test_month(void) {
    return &view_gaps_test_stored_month;
}

costs_gaps *view_gaps_test_gaps(void) {
    return &view_gaps_test_stored_gaps;
}

costs_book *view_gaps_test_book(void) {
    return &kit_book;
}

money_venue_venue *view_gaps_test_venue(void) {
    return &kit_venue;
}

void view_gaps_test_line_name(uint32_t line, const char *name, size_t length) {
    costs_line *said;
    uint16_t written = 0;
    if (line == 0 || line > COSTS_LINES_CAP) return;
    said = &kit_book.line[line - 1u];
    memset(said->name, 0, sizeof said->name);
    while (written < length && written < MONEY_COSTS_NAME_MAX) {
        said->name[written] = name[written];
        written++;
    }
    said->name_bytes = written;
}

uint32_t view_gaps_test_line(const char *name, uint8_t how, uint8_t result) {
    uint32_t line = costs_night_kit_line(how, result);
    view_gaps_test_line_name(line, name, strlen(name));
    return line;
}

void view_gaps_test_event(uint8_t number, int32_t day, const char *name) {
    money_venue_event *event;
    size_t length;
    kit_event(number, day, 0);
    event = &kit_venue.calendar.events[kit_venue.calendar.n_events - 1u];
    length = strlen(name);
    if (length > MONEY_VENUE_TEXT) length = MONEY_VENUE_TEXT;
    memset(event->name, 0, sizeof event->name);
    if (length > 0) memcpy(event->name, name, length);
}

void view_gaps_test_event_cancel(uint8_t number) {
    kit_cancel(number);
}

static uint32_t view_gaps_test_run(const view_gaps_sheet_read *read, bool *accepted) {
    uint32_t bytes = 0;
    bool collected = view_gaps_sheet_collect(read, view_gaps_test_reply, sizeof view_gaps_test_reply, &bytes);
    if (accepted != NULL) *accepted = collected;
    return bytes;
}

uint32_t view_gaps_test_collect(int32_t first, uint32_t part, bool *accepted) {
    view_gaps_sheet_read read = {.book = &kit_book, .venue = &kit_venue, .month = &view_gaps_test_stored_month,
                                 .gaps = &view_gaps_test_stored_gaps, .first = first, .part = part};
    return view_gaps_test_run(&read, accepted);
}

uint32_t view_gaps_test_collect_page(int32_t first, core_str_t after, uint32_t limit, bool *accepted) {
    view_gaps_sheet_read read = {.book = &kit_book, .venue = &kit_venue, .month = &view_gaps_test_stored_month,
                                 .gaps = &view_gaps_test_stored_gaps, .after = after, .first = first,
                                 .part = VIEW_GAPS_PART_QUESTIONS, .limit = limit};
    return view_gaps_test_run(&read, accepted);
}

static core_str_t view_gaps_test_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *view_gaps_test_write_rows(rows_data *data, const rows_words *words, core_buf_t *out) {
    rows_place row = {0};
    json_writer_t writer;
    uint32_t count = 0;
    core_buf_put_char(out, '[');
    while (rows_data_next(data, &row)) {
        if (count > 0) core_buf_put_char(out, ',');
        if (!json_w_init(&writer, out) || !rows_data_write(data, row, words, &writer) || !json_w_done(&writer)) return "not written";
        count++;
    }
    core_buf_put_char(out, ']');
    if (core_buf_overflow(out)) return "overflow";
    view_gaps_test_json[core_buf_str(out).len] = '\0';
    return NULL;
}

static const char *view_gaps_test_render(uint32_t bytes) {
    static face_words told = {.base_offset_s = VIEW_GAPS_TEST_OFFSET_S};
    const rows_words words = {.place = view_gaps_test_json, .capacity = sizeof view_gaps_test_json - 1u,
                              .shown = view_gaps_test_shown, .context = &told, .told = face_words_told,
                              .broken = core_str_from_cstr("BROKEN")};
    rows_data data;
    rows_place loose = {0};
    core_buf_t out;
    const char *fault;
    if (bytes == 0) return "[]";
    if (!rows_data_open(&data, view_gaps_test_reply, bytes, &view_gaps_sheet_table)) return "bad data";
    if (rows_data_unnamed(&data, &loose) || rows_data_idless(&data, &loose)) return "bad ids";
    if (!core_buf_init(&out, view_gaps_test_json, sizeof view_gaps_test_json - 1u)) return "no room";
    fault = view_gaps_test_write_rows(&data, &words, &out);
    return fault != NULL ? fault : view_gaps_test_json;
}

const char *view_gaps_test_written(int32_t first, uint32_t part) {
    bool accepted = false;
    uint32_t bytes = view_gaps_test_collect(first, part, &accepted);
    return accepted ? view_gaps_test_render(bytes) : "refused";
}

const char *view_gaps_test_written_open(int32_t first, uint32_t part, const view_gaps_open *open) {
    view_gaps_sheet_read read = {.book = &kit_book, .venue = &kit_venue, .month = &view_gaps_test_stored_month,
                                 .gaps = &view_gaps_test_stored_gaps, .open = open, .first = first, .part = part};
    bool accepted = false;
    uint32_t bytes = view_gaps_test_run(&read, &accepted);
    return accepted ? view_gaps_test_render(bytes) : "refused";
}

const char *view_gaps_test_written_page(int32_t first, core_str_t after, uint32_t limit) {
    bool accepted = false;
    uint32_t bytes = view_gaps_test_collect_page(first, after, limit, &accepted);
    return accepted ? view_gaps_test_render(bytes) : "refused";
}

uint64_t view_gaps_test_rest(int32_t first, core_str_t after, uint32_t limit) {
    bool accepted = false;
    uint32_t bytes = view_gaps_test_collect_page(first, after, limit, &accepted);
    rows_data data;
    if (!accepted || !rows_data_open(&data, view_gaps_test_reply, bytes, &view_gaps_sheet_table)) return UINT64_MAX;
    return rows_data_rest(&data, (rows_place){.end = data.bytes}, view_gaps_sheet_table.shape);
}

bool view_gaps_test_says(const char *json, const char *words) {
    return strstr(json, words) != NULL;
}
