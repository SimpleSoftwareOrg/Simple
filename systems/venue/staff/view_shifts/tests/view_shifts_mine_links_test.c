#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/fmt/jw/jw.h"
#include "systems/venue/calendar/calendar_view/calendar_view.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

enum { WAYS_EVENTS = 4, WAYS_ROUNDS = 400, WAYS_ROWS = 20, WAYS_PLACE_BYTES = 65488, WAYS_JSON_BYTES = 65536 };
enum { WAYS_HOUR = 3600, WAYS_ID = 36, WAYS_DATE = 10 };

static unsigned char ways_place[WAYS_PLACE_BYTES];
static unsigned char ways_night_place[WAYS_PLACE_BYTES];
static char ways_json[WAYS_JSON_BYTES];
static char ways_night_json[WAYS_JSON_BYTES];
static char ways_clean[1024];
static _Alignas(16) calendar_view_scratch ways_scratch;
static uint32_t ways_state = 54321u;

static const char *const ways_events[WAYS_EVENTS] = {VB_FRI, VB_LOUNGE, VB_SUN, VB_FRI2};
static const char *const ways_dates[] = {"2026-12-30", "2026-12-31", "2027-01-01", "2027-01-02"};

static int32_t ways_draw(uint32_t bound) {
    ways_state = ways_state * 1103515245u + 12345u;
    return (int32_t)((ways_state >> 8) % bound);
}

static core_str_t ways_shown_text(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool ways_written(const unsigned char *bytes, uint32_t length, const rows_table *table, char *json) {
    rows_data data;
    json_writer_t writer;
    core_buf_t out;
    rows_place place = {0};
    rows_words words = {.place = ways_clean, .capacity = sizeof ways_clean, .shown = ways_shown_text,
                        .broken = core_str_from_cstr("?")};
    if (!rows_data_open(&data, bytes, length, table)) return false;
    if (!core_buf_init(&out, json, WAYS_JSON_BYTES) || !json_w_init(&writer, &out)) return false;
    json_w_begin_array(&writer);
    while (rows_data_next(&data, &place)) (void)rows_data_write(&data, place, &words, &writer);
    json_w_end_array(&writer);
    json[core_buf_str(&out).len] = 0;
    return json_w_ok(&writer);
}

static bool ways_event(const char *identity) {
    vb_event_spec spec = {identity, ways_dates[ways_draw(4)], ways_draw(24), 0, 60 * (1 + ways_draw(40)), "Drawn", NULL, 1};
    return view_shifts_vb_event(&spec);
}

static bool ways_one(uint32_t index) {
    const char *identity = ways_events[index];
    vb_row_spec row = {identity, VB_DOOR, (uint8_t)(1u + index), STAFF_ROW_ADDED, VB_SAM};
    if (!ways_event(identity) || !vb_row(&row)) return false;
    if (ways_draw(2) == 0) return true;
    int64_t start = vb_local(ways_dates[ways_draw(4)], ways_draw(24), 0);
    if (!vb_frozen(identity, VB_VELVET, start, start + (int64_t)(1 + ways_draw(40)) * WAYS_HOUR)) return false;
    if (ways_draw(2) == 0) return ways_event(identity);
    return ways_draw(2) == 0 || vb_drop_event(identity);
}

static bool ways_book(void) {
    if (!vb_scene()) return false;
    for (uint32_t index = 0; index < WAYS_EVENTS; index++) {
        if (!ways_one(index)) return false;
    }
    return vb_publish();
}

static bool ways_mine(int64_t now_utc, int32_t from_night, int32_t to_night) {
    size_t scratch_bytes = 0;
    uint32_t bytes = 0;
    view_shifts_mine_read read = {.roster = vb_roster(), .calendar = vb_calendar(), .people = vb_people(),
                                  .now_utc = now_utc, .person = VB_SAM, .rows = WAYS_ROWS,
                                  .from_night = from_night, .to_night = to_night};
    read.scratch = (view_shifts_scratch *)vb_scratch(&scratch_bytes);
    if (!view_shifts_mine_collect(&read, ways_place, sizeof ways_place, &bytes)) return false;
    return ways_written(ways_place, bytes, &view_shifts_mine_table, ways_json);
}

static bool ways_opens(const char *date, const char *identity, int64_t now_utc) {
    calendar_view_night_read read = {.calendar = vb_calendar(), .scratch = &ways_scratch, .now_utc = now_utc};
    char wanted[WAYS_ID + 8] = "\"id\":\"";
    uint32_t bytes = 0;
    if (!eutime_day_from_text((core_str_t){date, WAYS_DATE}, &read.night)) return false;
    if (!calendar_view_night_collect(&read, ways_night_place, sizeof ways_night_place, &bytes)) return false;
    if (!ways_written(ways_night_place, bytes, &calendar_view_night_table, ways_night_json)) return false;
    memcpy(wanted + 6, identity, WAYS_ID);
    return strstr(ways_night_json, wanted) != NULL;
}

static unsigned ways_followed(int64_t now_utc, unsigned *broken) {
    unsigned followed = 0;
    for (const char *link = strstr(ways_json, "\"to\":\"night:"); link != NULL; link = strstr(link + 1, "\"to\":\"night:")) {
        const char *row = link;
        while (row > ways_json && strncmp(row, "{\"event\":\"", 10) != 0) row--;
        if (!ways_opens(link + 12, row + 10, now_utc)) (*broken)++;
        followed++;
    }
    return followed;
}

static void t_every_link_of_mine_opens_a_night_that_has_the_event(ctest_t *test) {
    unsigned followed = 0;
    unsigned broken = 0;
    for (unsigned round = 0; round < WAYS_ROUNDS; round++) {
        int64_t now_utc = vb_local(ways_dates[ways_draw(4)], ways_draw(24), 0);
        if (!ways_book() || !ways_mine(now_utc, 0, 0)) broken++;
        followed += ways_followed(now_utc, &broken);
        if (!ways_mine(now_utc, vb_day(ways_dates[0]), vb_day(ways_dates[3]))) broken++;
        followed += ways_followed(now_utc, &broken);
    }
    CHECK_EQ_U64(test, broken, 0);
    CHECK(test, followed > WAYS_ROUNDS);
}

CTEST_SUITE("view_shifts_mine_links",
            {"every_link_of_mine_opens_a_night_that_has_the_event", t_every_link_of_mine_opens_a_night_that_has_the_event})
