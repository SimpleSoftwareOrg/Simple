#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jw/jw.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

enum {
    GONE_ROWS = 10,
    GONE_PLACE_BYTES = 65488,
    GONE_JSON_BYTES = 65536,
    GONE_CLEAN_BYTES = 512,
    GONE_ORPHAN_EVENTS = 45,
    GONE_ORPHAN_POSITIONS = 16,
    GONE_ORPHAN_REST = GONE_ORPHAN_EVENTS * GONE_ORPHAN_POSITIONS - GONE_ROWS,
    GONE_EVENT_TEXT_BYTES = 40
};

static unsigned char gone_place[GONE_PLACE_BYTES];
static uint32_t gone_bytes;
static char gone_json[GONE_JSON_BYTES];
static char gone_clean[GONE_CLEAN_BYTES];

static core_str_t gone_shown_text(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *gone_written(void) {
    rows_data data;
    json_writer_t writer;
    core_buf_t out;
    rows_place place = {0};
    rows_words words = {.place = gone_clean, .capacity = sizeof gone_clean, .shown = gone_shown_text,
                        .broken = core_str_from_cstr("?")};
    if (!rows_data_open(&data, gone_place, gone_bytes, &view_shifts_mine_table)) return "not open";
    if (!core_buf_init(&out, gone_json, sizeof gone_json) || !json_w_init(&writer, &out)) return "no writer";
    json_w_begin_array(&writer);
    while (rows_data_next(&data, &place)) (void)rows_data_write(&data, place, &words, &writer);
    json_w_end_array(&writer);
    gone_json[core_buf_str(&out).len] = 0;
    return gone_json;
}

static const char *gone_read_at(int64_t now_utc, int32_t from_night, int32_t to_night) {
    view_shifts_mine_read read = {.roster = vb_roster(), .calendar = vb_calendar(), .people = vb_people(),
                                  .now_utc = now_utc, .person = VB_SAM, .rows = GONE_ROWS,
                                  .from_night = from_night, .to_night = to_night};
    read.scratch = vb_view_scratch();
    if (!view_shifts_mine_collect(&read, gone_place, sizeof gone_place, &gone_bytes)) return "not collected";
    return gone_written();
}

static bool gone_scene(bool started) {
    vb_row_spec row = {VB_FRI, VB_BARMAN, 1, 0, VB_SAM};
    if (!vb_scene() || !vb_row(&row)) return false;
    if (started && !vb_frozen(VB_FRI, VB_VELVET, vb_local("2026-12-04", 22, 0), vb_local("2026-12-05", 5, 0))) return false;
    return vb_drop_event(VB_FRI) && vb_publish();
}

static void t_an_event_removed_while_it_runs_is_gone_and_keeps_its_times(ctest_t *test) {
    CHECK(test, gone_scene(true));
    const char *shown = gone_read_at(vb_local("2026-12-04", 23, 0), 0, 0);
    CHECK(test, strstr(shown, "\"title\":\"(removed from the calendar)\"") != NULL);
    CHECK(test, strstr(shown, "\"night\":20791,\"start\":1260,\"end\":360,\"state\":\"gone\"") != NULL);
    CHECK(test, strstr(shown, "\"to\":") == NULL);
    CHECK(test, strstr(shown, "no longer in the calendar") != NULL);
}

static void t_an_event_removed_before_it_started_has_no_times(ctest_t *test) {
    CHECK(test, gone_scene(false));
    const char *shown = gone_read_at(vb_local("2026-12-01", 12, 0), 0, 0);
    CHECK(test, strstr(shown, "\"state\":\"gone\"") != NULL);
    CHECK(test, strstr(shown, "\"night\":") == NULL && strstr(shown, "\"to\":") == NULL);
}

static void t_an_event_removed_after_it_ended_stands_on_its_night(ctest_t *test) {
    CHECK(test, gone_scene(true));
    CHECK(test, strcmp(gone_read_at(vb_local("2026-12-06", 12, 0), 0, 0), "[]") == 0);
    const char *shown = gone_read_at(vb_local("2026-12-06", 12, 0), vb_day("2026-12-04"), vb_day("2026-12-04"));
    CHECK(test, strstr(shown, "\"state\":\"gone\"") != NULL && strstr(shown, "\"to\":") == NULL);
}

static const char *gone_named_at(int64_t now_utc, int32_t from_night, int32_t to_night) {
    view_shifts_mine_read read = {.roster = vb_roster(), .calendar = vb_calendar(), .people = vb_people(),
                                  .now_utc = now_utc, .person = VB_SAM, .rows = GONE_ROWS, .names_lost = true,
                                  .from_night = from_night, .to_night = to_night};
    read.scratch = vb_view_scratch();
    if (!view_shifts_mine_collect(&read, gone_place, sizeof gone_place, &gone_bytes)) return "not collected";
    return gone_written();
}

static void t_only_who_asks_gets_the_night_of_an_event_that_was_removed(ctest_t *test) {
    static const char named[] = "\"day_words\":\"Fri 4 Dec\",\"time_words\":\"no times\"";
    int64_t now_utc = vb_local("2026-12-01", 12, 0);
    CHECK(test, gone_scene(false));
    CHECK(test, strstr(gone_read_at(now_utc, 0, 0), "\"day_words\":\"(no date)\",\"time_words\":\"no times\"") != NULL);
    const char *shown = gone_named_at(now_utc, 0, 0);
    CHECK(test, strstr(shown, named) != NULL);
    CHECK(test, strstr(shown, "\"night\":20791,\"state\":\"gone\"") != NULL && strstr(shown, "\"start\":") == NULL);
}

static void t_the_night_of_a_removed_event_is_told_in_its_nights_only(ctest_t *test) {
    int32_t night = vb_day("2026-12-04");
    int64_t now_utc = vb_local("2026-12-01", 12, 0);
    CHECK(test, gone_scene(false));
    CHECK(test, strstr(gone_named_at(now_utc, night, night), "\"night\":20791") != NULL);
    CHECK(test, strstr(gone_named_at(now_utc, night - 2, night - 1), "gone") == NULL);
    CHECK(test, strstr(gone_named_at(now_utc, night + 1, night + 2), "gone") == NULL);
    CHECK(test, strstr(gone_named_at(vb_local("2026-12-05", 6, 59), 0, 0), "\"night\":20791") != NULL);
    CHECK(test, strcmp(gone_named_at(vb_local("2026-12-05", 7, 0), 0, 0), "[]") == 0);
    CHECK(test, strcmp(gone_named_at(vb_local("2026-12-05", 7, 0), night, night), "[]") == 0);
}

static void t_a_shift_with_the_most_extreme_times_is_still_a_row(ctest_t *test) {
    vb_row_spec row = {VB_FRI, VB_BARMAN, 1, 0, VB_SAM};
    CHECK(test, vb_scene() && vb_row(&row) && vb_frozen(VB_FRI, VB_VELVET, INT64_MIN, INT64_MAX));
    const char *shown = gone_read_at(vb_local("2026-12-04", 23, 0), 0, 0);
    CHECK(test, strstr(shown, "\"start\":") != NULL && strstr(shown, "\"end\":") != NULL);
}

static bool gone_moved(void) {
    vb_row_spec row = {VB_FRI, VB_BARMAN, 1, 0, VB_SAM};
    vb_event_spec later = {VB_FRI, "2026-12-11", 22, 0, 420, "Velvet Friday", VB_VELVET, 0};
    if (!vb_scene() || !vb_row(&row)) return false;
    if (!vb_frozen(VB_FRI, VB_VELVET, vb_local("2026-12-04", 22, 0), vb_local("2026-12-05", 5, 0))) return false;
    return view_shifts_vb_event(&later) && vb_publish();
}

static bool gone_stands_on(const char *night) {
    return strstr(gone_read_at(vb_local("2026-12-04", 23, 0), vb_day(night), vb_day(night)), "\"to\":\"night:2026-12-11\"") != NULL;
}

static void t_an_event_moved_while_it_runs_has_its_shift_on_its_new_night(ctest_t *test) {
    CHECK(test, gone_moved());
    CHECK(test, gone_stands_on("2026-12-11"));
    CHECK(test, !gone_stands_on("2026-12-04"));
}

static bool gone_many_orphans(void) {
    char event[GONE_EVENT_TEXT_BYTES];
    if (!vb_scene()) return false;
    for (unsigned number = 1; number <= GONE_ORPHAN_EVENTS; number++) {
        (void)snprintf(event, sizeof event, "d2000000-0000-4000-8000-000000000%03u", number);
        for (uint8_t position = 1; position <= GONE_ORPHAN_POSITIONS; position++) {
            vb_row_spec row = {event, position, 1, 0, VB_ALEX};
            if (!vb_row(&row)) return false;
        }
    }
    return vb_publish();
}

static uint64_t gone_orphan_rest(int32_t night) {
    view_shifts_mine_read read = {.roster = vb_roster(), .calendar = vb_calendar(), .people = vb_people(),
                                  .now_utc = vb_local("2026-12-01", 12, 0), .person = VB_ALEX, .rows = GONE_ROWS,
                                  .names_lost = true, .from_night = night, .to_night = night};
    rows_data data;
    rows_place place = {0};
    rows_place last = {0};
    read.scratch = vb_view_scratch();
    if (!view_shifts_mine_collect(&read, gone_place, sizeof gone_place, &gone_bytes)) return UINT64_MAX;
    if (!rows_data_open(&data, gone_place, gone_bytes, &view_shifts_mine_table)) return UINT64_MAX;
    while (rows_data_next(&data, &place)) last = place;
    return rows_data_rest(&data, last, VIEW_SHIFTS_SHAPE_MINE);
}

static void t_more_than_704_orphans_on_requested_nights_are_all_counted(ctest_t *test) {
    CHECK(test, gone_many_orphans());
    CHECK_EQ_U64(test, gone_orphan_rest(vb_day("2026-12-04")), GONE_ORPHAN_REST);
}

CTEST_SUITE("view_shifts_mine_gone",
            {"an_event_removed_while_it_runs_is_gone_and_keeps_its_times",
             t_an_event_removed_while_it_runs_is_gone_and_keeps_its_times},
            {"an_event_removed_before_it_started_has_no_times", t_an_event_removed_before_it_started_has_no_times},
            {"only_who_asks_gets_the_night_of_an_event_that_was_removed", t_only_who_asks_gets_the_night_of_an_event_that_was_removed},
            {"the_night_of_a_removed_event_is_told_in_its_nights_only", t_the_night_of_a_removed_event_is_told_in_its_nights_only},
            {"a_shift_with_the_most_extreme_times_is_still_a_row", t_a_shift_with_the_most_extreme_times_is_still_a_row},
            {"an_event_removed_after_it_ended_stands_on_its_night", t_an_event_removed_after_it_ended_stands_on_its_night},
            {"an_event_moved_while_it_runs_has_its_shift_on_its_new_night",
             t_an_event_moved_while_it_runs_has_its_shift_on_its_new_night},
            {"more_than_704_orphans_on_requested_nights_are_all_counted",
             t_more_than_704_orphans_on_requested_nights_are_all_counted})
