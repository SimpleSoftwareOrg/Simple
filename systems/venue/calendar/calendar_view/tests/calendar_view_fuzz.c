#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/jw/jw.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_bench.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { TAIL_CAP = 200, MIN_BYTES = 8, EVENTS_MAX = 24, BULK = 130, SERIES_MAX = 6 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t position;
} reader;

typedef struct fuzz_case {
    calendar_answered answered;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    int64_t time_us;
    bool agree;
} fuzz_case;

static const char *const names[] = {
    "", "Example Night", "Say \"hi\" \\ back\ttab", "Caf\xC3\xA9 \xE2\x82\xAC \xF0\x9F\x8E\xB5", "\xFF", "Bad \xC3(",
    "\x01\x02\x7f\x1f", "a\nb", "A", "nnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnn", "\xE2\x82",
    "Long Series Name Example Long"};

static const char *const bases[] = {"", "https://events.example/e/", "https://x/\xC3", "\"\\",
                                    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"};

static const char *const slugs[] = {"", "spring", "\xA9z", "sssssssssssssssssssssssssssssssssssssssssssssssssssssss", "a\tb"};

static const int64_t times[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, 3600, 1796414400, 1796443200, 1796500800, 1796533200,
                                1774728000, 4102444800, 253402300799, INT64_MAX - 1, INT64_MAX};

static const int64_t now_us[] = {0, 1796378400000000, INT64_MIN, INT64_MAX, -1, 1796443200000000, 1796443201000000};

static const int32_t nights[] = {0, 1, 20000, 20791, 20791, 20792, 20792, 20793, 84004, 84005};
static const int64_t offsets[] = {0, 1, 2, 100, 129, 512, INT64_MAX};

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take(reader *source) {
    return source->position < source->size ? source->data[source->position++] : 0;
}

static void put_padded(char *place, size_t capacity, const char *text) {
    size_t length = strlen(text);
    memset(place, 0, capacity);
    memcpy(place, text, length < capacity ? length : capacity);
}

static void stage_brands(reader *source) {
    static const uint8_t slots[] = {1, 2, 3, 5, 8};
    for (size_t index = 0; index < sizeof slots; index++) {
        uint8_t pick = take(source);
        venue_calendar_brand *record = &vb_staged()->brands[slots[index] - 1u];
        if ((pick & 3u) == 0u) continue;
        record->brand = (pick & 12u) == 12u ? (uint8_t)(slots[index] + 1u) : slots[index];
        put_padded(record->name, sizeof record->name, names[take(source) % (sizeof names / sizeof names[0])]);
        put_padded(record->url_base, sizeof record->url_base, bases[take(source) % (sizeof bases / sizeof bases[0])]);
    }
}

static void stage_series(reader *source) {
    for (size_t index = 0; index < SERIES_MAX; index++) {
        venue_calendar_series_entry *record = &vb_staged()->series[index];
        uint8_t pick = take(source);
        if ((pick & 7u) == 0u) continue;
        vb_series_id(record->series_id, (pick >> 3) % 4u);
        if ((pick & 7u) == 1u) memset(record->series_id, 0, sizeof record->series_id);
        put_padded(record->name, sizeof record->name, names[take(source) % (sizeof names / sizeof names[0])]);
    }
}

static int64_t end_for(int64_t start, uint8_t shape, reader *source) {
    int64_t span = 3600 * (int64_t)((shape >> 1) & 3u);
    if ((shape & 1u) == 0u) return times[take(source) % (sizeof times / sizeof times[0])];
    return start > INT64_MAX - span ? start : start + span;
}

static void stage_event(venue_calendar_entry *entry, unsigned number, reader *source) {
    uint8_t shape = take(source);
    uint8_t flags = take(source);
    memset(entry, 0, sizeof *entry);
    entry->used = 1;
    vb_event_id(entry->core.event_id, number);
    entry->core.event_id[14] = take(source) & 3u;
    entry->core.start_utc = times[take(source) % (sizeof times / sizeof times[0])];
    entry->core.end_utc = end_for(entry->core.start_utc, shape, source);
    entry->core.brand = (uint8_t)((flags & 7u) == 7u ? 9u : (flags & 7u));
    entry->core.extra_brands = (flags & 8u) != 0u ? take(source) : 0u;
    entry->core.status = (uint8_t)((shape >> 3) % 7u);
    entry->core.kind = (uint8_t)((flags >> 4) & 3u);
    entry->core.flags = (uint8_t)(flags >> 6);
    put_padded(entry->name, sizeof entry->name, names[take(source) % (sizeof names / sizeof names[0])]);
    put_padded(entry->slug, sizeof entry->slug, slugs[take(source) % (sizeof slugs / sizeof slugs[0])]);
    if ((shape & 0x80u) != 0u) vb_series_id(entry->series, take(source) % 5u);
}

static void stage_events(reader *source) {
    unsigned count = take(source) % (EVENTS_MAX + 1u);
    for (unsigned index = 0; index < count; index++) stage_event(&vb_staged()->events[index], index + 1u, source);
}

static void stage_bulk(reader *source) {
    uint8_t pick = take(source);
    if ((pick & 3u) != 0u) return;
    for (unsigned index = 0; index < BULK; index++) {
        venue_calendar_entry *entry = &vb_staged()->events[100u + index];
        stage_event(entry, 100u + index, source);
        entry->core.start_utc = 1796407200 + (int64_t)index * 60;
        entry->core.end_utc = 1796443200;
        entry->core.brand = 1;
        entry->core.status = 1;
        entry->core.event_id[14] = 0;
        put_padded(entry->name, sizeof entry->name, names[(pick >> 2) % 2u == 0u ? 9u : 1u]);
        vb_series_id(entry->series, 1);
    }
}

static void answered_from(fuzz_case *current, reader *source) {
    uint8_t shape = take(source);
    uint8_t pick = take(source);
    calendar_answered *answered = &current->answered;
    memset(answered, 0, sizeof *answered);
    *answered = calendar_view_vb_answered((uint16_t)(shape % 4u), (uint8_t)((shape >> 2) % 8u));
    if ((shape & 0x40u) != 0u) answered->call.ticket.tool = take(source);
    if ((shape & 0x80u) != 0u) answered->outcome = take(source);
    answered->limit = (pick & 1u) != 0u ? (uint8_t)(take(source) % 56u) : (uint8_t)(1u + take(source) % 50u);
    answered->brand = (uint8_t)(take(source) % 12u);
    answered->series_given = (uint8_t)(take(source) & 1u);
    vb_series_id(answered->series_id, take(source) % 5u);
    answered->first_night = nights[take(source) % (sizeof nights / sizeof nights[0])];
    answered->last_night = answered->first_night + (int32_t)(take(source) % 64u);
    if ((pick & 2u) != 0u) answered->last_night = answered->first_night;
    answered->offset = offsets[take(source) % (sizeof offsets / sizeof offsets[0])];
    current->time_us = now_us[take(source) % (sizeof now_us / sizeof now_us[0])];
}

static void tail_from(fuzz_case *current, reader *source) {
    uint8_t pick = take(source);
    current->tail_bytes = pick % TAIL_CAP;
    for (uint32_t index = 0; index < current->tail_bytes; index++) current->tail[index] = take(source);
    current->agree = (pick & 1u) == 0u;
    current->answered.text_bytes = current->agree ? (uint16_t)current->tail_bytes : (uint16_t)(take(source) % 7u);
    if (current->answered.text_bytes == current->tail_bytes) current->agree = true;
}

static bool text_agrees(const vm_result *expected, const call_reply *fixed, const core_buf_t *buffer, rows_render_rc result) {
    bool agrees = fixed->overflow == 0u && result == ROWS_RENDERED && (fixed->is_error != 0u) == expected->is_error;
    return agrees && core_buf_len(buffer) == expected->used && memcmp(core_buf_cstr(buffer), expected->text, expected->used) == 0;
}

static bool reply_agrees(const vm_result *expected, const unsigned char *payload, uint32_t bytes) {
    static char rendered[ROWS_TEXT_MAX + 1];
    core_buf_t buffer;
    call_reply fixed;
    rows_render_rc result;
    if (bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != 0x1122334455667788u || fixed.bytes != bytes - CALL_REPLY_BYTES) return false;
    require(core_buf_init(&buffer, rendered, ROWS_TEXT_MAX));
    result = fixed.overflow != 0u ? ROWS_TOO_LONG : rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer);
    if (expected->too_long) return fixed.overflow != 0u || result != ROWS_RENDERED;
    if (text_agrees(expected, &fixed, &buffer, result)) return true;
    return false;
}

static void check_direct(const fuzz_case *current) {
    static vb_direct_run run;
    static vm_result expected;
    vm_input input = {.answered = &current->answered, .calendar = vb_staged(), .time_us = current->time_us,
                      .tail = current->tail, .tail_bytes = current->tail_bytes, .complete = true};
    vb_set_time_us(current->time_us);
    calendar_view_vb_direct(&current->answered, (const char *)current->tail, current->tail_bytes, &run);
    vm_compute(&expected, &input);
    require(run.reserves == 1u && run.commits == 1u && run.reserved_kind == CALENDAR_CALL_REPLY);
    require(reply_agrees(&expected, run.bytes, run.reserved_bytes));
}

static void check_kit(const fuzz_case *current) {
    static vm_result expected;
    ev_head head;
    const unsigned char *payload = NULL;
    vm_input input = {.answered = &current->answered, .calendar = vb_staged(), .time_us = current->time_us,
                      .tail = current->tail, .tail_bytes = current->tail_bytes, .complete = true};
    require(calendar_view_vb_publish() == EVTEST_OK);
    vb_set_time_us(current->time_us);
    require(calendar_view_vb_deliver_bytes(&current->answered, current->tail, current->tail_bytes) == EVTEST_OK);
    require(evtest_output_count(calendar_view_vb_get()) == 1u);
    require(evtest_output(calendar_view_vb_get(), 0, &head, &payload) && head.kind == CALENDAR_CALL_REPLY);
    vm_compute(&expected, &input);
    require(reply_agrees(&expected, payload, head.len));
}

static void stage_part(char *part, uint16_t *bytes, size_t capacity, reader *source) {
    uint8_t length = take(source);
    uint8_t fill = take(source);
    for (size_t index = 0; index < capacity; index++) part[index] = (char)((fill + index * (take(source) & 1u)) & 0xffu);
    *bytes = (uint16_t)(((size_t)length * 5u) % (capacity + 3u));
}

static void stage_content(reader *source) {
    venue_calendar_content_entry *entry = &vb_staged_content()->entries[0];
    memset(entry, 0, sizeof *entry);
    memcpy(entry->event_id, vb_staged()->events[0].core.event_id, sizeof entry->event_id);
    entry->used = (uint8_t)(take(source) & 1u);
    entry->has_content = (uint8_t)(take(source) & 1u);
    entry->has_tickets = (uint8_t)(take(source) & 1u);
    entry->tickets_count = take(source) % 20u;
    entry->tickets[0].price = times[take(source) % (sizeof times / sizeof times[0])];
    entry->tickets[0].en_len = take(source);
    stage_part(entry->djs, &entry->djs_bytes, sizeof entry->djs, source);
    stage_part(entry->short_description_en, &entry->short_description_en_bytes, sizeof entry->short_description_en, source);
    stage_part(entry->dress_code, &entry->dress_code_bytes, sizeof entry->dress_code, source);
    vb_staged_content()->n_entries = 1;
}

static bool fuzz_valid_utf8(core_str_t text) {
    const unsigned char *bytes = (const unsigned char *)text.ptr;
    size_t place = 0;
    while (place < text.len) {
        size_t step = json_utf8_seq_len(bytes + place, text.len - place);
        if (step == 0u) return false;
        place += step;
    }
    return true;
}

static void check_name(reader *source) {
    venue_calendar_entry entry;
    memset(&entry, 0, sizeof entry);
    for (size_t index = 0; index < VENUE_CALENDAR_TEXT; index++) entry.name[index] = (char)take(source);
    calendar_view_title title = calendar_view_name(&entry);
    require(title.len <= CALENDAR_VIEW_NAME_BYTES);
    require(fuzz_valid_utf8((core_str_t){title.bytes, title.len}));
}

static core_str_t fuzz_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static void check_upcoming_row(const rows_data *data, rows_place row, const rows_words *words, bool first) {
    static char json[ROWS_TAIL_MAX * 2];
    char digits[ROWS_DIGITS_BYTES];
    core_buf_t out;
    json_writer_t writer;
    core_str_t title = rows_data_text(data, row, core_str_from_cstr("title"), digits);
    require(title.len <= CALENDAR_VIEW_NAME_BYTES && fuzz_valid_utf8(title));
    require(core_buf_init(&out, json, sizeof json - 1u) && json_w_init(&writer, &out));
    require(rows_data_write(data, row, words, &writer));
    json[core_buf_str(&out).len] = '\0';
    require(strstr(json, first ? "\"week_first\":true" : "\"week_first\":") != NULL);
}

static void check_upcoming(const fuzz_case *current) {
    static unsigned char place[ROWS_TAIL_MAX];
    static char clean[256];
    static _Alignas(16) calendar_view_scratch scratch;
    rows_data data;
    rows_place row = {0};
    rows_place unnamed;
    uint32_t bytes = 0;
    bool first = true;
    uint8_t rows = (uint8_t)(1u + (current->answered.limit % CALENDAR_VIEW_LIMIT_MAX));
    calendar_view_upcoming_read read = {.calendar = vb_staged(),
                                        .scratch = &scratch,
                                        .now_utc = current->time_us / 1000000,
                                        .rows = rows};
    rows_words words = {.place = clean, .capacity = sizeof clean, .shown = fuzz_shown, .broken = core_str_from_cstr("?")};
    require(calendar_view_upcoming_collect(&read, place, sizeof place, &bytes));
    require(rows_data_open(&data, place, bytes, &calendar_view_upcoming_table));
    require(!rows_data_unnamed(&data, &unnamed));
    while (rows_data_next(&data, &row)) {
        check_upcoming_row(&data, row, &words, first);
        first = false;
    }
}

static void check_night(const fuzz_case *current) {
    static unsigned char place[ROWS_TAIL_MAX];
    static _Alignas(16) calendar_view_scratch scratch;
    rows_data data;
    rows_place unnamed;
    uint32_t bytes = 0;
    calendar_view_night_read read = {.calendar = vb_staged(), .content = vb_staged_content(), .scratch = &scratch,
                                     .now_utc = current->time_us / 1000000, .night = current->answered.first_night};
    bool asked = read.night >= 0 && read.night <= 84005;
    require(calendar_view_night_collect(&read, place, sizeof place, &bytes) == asked);
    if (!asked) return;
    require(rows_data_open(&data, place, bytes, &calendar_view_night_table));
    require(!rows_data_unnamed(&data, &unnamed));
}

static void check_line_up_due(const fuzz_case *current) {
    static unsigned char place[ROWS_TAIL_MAX];
    static _Alignas(16) calendar_view_scratch scratch;
    rows_data data;
    rows_place unnamed;
    uint32_t bytes = 0;
    calendar_view_line_up_due_read read = {.calendar = vb_staged(), .content = vb_staged_content(),
                                           .scratch = &scratch, .now_utc = current->time_us / 1000000};
    require(calendar_view_line_up_due_collect(&read, place, sizeof place, &bytes));
    require(rows_data_open(&data, place, bytes, &calendar_view_line_up_due_table));
    require(!rows_data_unnamed(&data, &unnamed));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    reader source = {.data = data, .size = size};
    if (size < MIN_BYTES) return 0;
    require(vb_reset());
    answered_from(&current, &source);
    stage_brands(&source);
    stage_series(&source);
    stage_events(&source);
    stage_bulk(&source);
    tail_from(&current, &source);
    stage_content(&source);
    check_night(&current);
    check_line_up_due(&current);
    check_upcoming(&current);
    check_name(&source);
    check_direct(&current);
    if (current.agree && (data[0] & 3u) == 0u) check_kit(&current);
    return 0;
}
