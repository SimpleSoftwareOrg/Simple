#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

enum { NIGHTS_ROWS = 10, NIGHTS_PLACE_BYTES = 65488, NIGHTS_JSON_BYTES = 65536, NIGHTS_CLEAN_BYTES = 512, NIGHTS_EVENTS = 400, NIGHTS_ID_TEXT = 40 };

static unsigned char nights_place[NIGHTS_PLACE_BYTES];
static uint32_t nights_bytes;
static char nights_json[NIGHTS_JSON_BYTES];
static char nights_clean[NIGHTS_CLEAN_BYTES];

static core_str_t nights_shown_text(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool nights_rows_json(const rows_data *data, json_writer_t *writer) {
    rows_words words = {.place = nights_clean, .capacity = sizeof nights_clean, .shown = nights_shown_text,
                        .broken = core_str_from_cstr("?")};
    rows_place place = {0};
    bool written = true;
    json_w_begin_array(writer);
    while (written && rows_data_next(data, &place)) written = rows_data_write(data, place, &words, writer);
    json_w_end_array(writer);
    return written && json_w_ok(writer);
}

static const char *nights_written(void) {
    rows_data data;
    json_writer_t writer;
    core_buf_t out;
    rows_place found;
    if (!rows_table_told(&view_shifts_mine_table)) return "not told";
    if (!rows_data_open(&data, nights_place, nights_bytes, &view_shifts_mine_table)) return "not open";
    if (rows_data_unnamed(&data, &found) || rows_data_idless(&data, &found)) return "unnamed or without an id";
    if (!core_buf_init(&out, nights_json, sizeof nights_json) || !json_w_init(&writer, &out)) return "no writer";
    if (!nights_rows_json(&data, &writer)) return "not written";
    nights_json[core_buf_str(&out).len] = 0;
    return nights_json;
}

static view_shifts_overlaps nights_overlaps;

static view_shifts_mine_read nights_read(uint32_t person, const char *now) {
    size_t scratch_bytes = 0;
    view_shifts_mine_read read = {.roster = vb_roster(), .calendar = vb_calendar(), .people = vb_people(),
                                  .person = person, .rows = NIGHTS_ROWS, .overlaps = &nights_overlaps};
    read.now_utc = vb_local(now, 12, 0);
    read.scratch = (view_shifts_scratch *)vb_scratch(&scratch_bytes);
    return read;
}

static const char *nights_between(view_shifts_mine_read *read, const char *first, const char *last) {
    read->from_night = vb_day(first);
    read->to_night = vb_day(last);
    if (!view_shifts_mine_collect(read, nights_place, sizeof nights_place, &nights_bytes)) return "not collected";
    return nights_written();
}

static const char *nights_of(const char *first, const char *last) {
    view_shifts_mine_read read = nights_read(VB_SAM, "2026-12-01");
    return nights_between(&read, first, last);
}

static bool nights_holds(const char *json, const char *part) {
    return strstr(json, part) != NULL;
}

static bool nights_crew(void) {
    vb_row_spec barman = {VB_FRI, VB_BARMAN, 1, 0, VB_SAM};
    vb_row_spec other = {VB_FRI, VB_HOST, 1, 0, VB_KIM};
    vb_row_spec guard = {VB_SUN, VB_SECURITY, 1, STAFF_ROW_ADDED, VB_SAM};
    vb_row_spec gone = {VB_FRI2, VB_BARMAN, 1, 0, VB_SAM};
    return vb_scene() && vb_row(&barman) && vb_row(&other) && vb_row(&guard) && vb_row(&gone) && vb_drop_event(VB_FRI2) &&
           vb_publish();
}

static void t_one_night_has_its_own_shifts_and_those_without_a_night(ctest_t *test) {
    CHECK(test, nights_crew());
    const char *shown = nights_of("2026-12-04", "2026-12-04");
    CHECK(test, nights_holds(shown, "Velvet Friday") && !nights_holds(shown, "Quiet Sunday"));
    CHECK(test, nights_holds(shown, "\"state\":\"gone\""));
    shown = nights_of("2026-12-05", "2026-12-05");
    CHECK(test, nights_holds(shown, "\"state\":\"gone\"") && !nights_holds(shown, "\"night\":"));
    CHECK(test, !nights_holds(shown, "Velvet Friday") && !nights_holds(shown, "Quiet Sunday"));
}

static void t_several_nights_add_the_events_that_are_gone(ctest_t *test) {
    CHECK(test, nights_crew());
    const char *shown = nights_of("2026-12-04", "2026-12-05");
    CHECK(test, nights_holds(shown, "Velvet Friday") && nights_holds(shown, "\"state\":\"gone\""));
    CHECK(test, !nights_holds(shown, "Quiet Sunday"));
    CHECK(test, nights_holds(nights_of("2026-12-05", "2026-12-06"), "Quiet Sunday"));
}

static void t_nobody_sees_the_shift_of_another(ctest_t *test) {
    CHECK(test, nights_crew());
    CHECK(test, !nights_holds(nights_of("2026-12-04", "2026-12-04"), "\"position\":\"host\""));
    view_shifts_mine_read read = nights_read(VB_KIM, "2026-12-01");
    const char *shown = nights_between(&read, "2026-12-04", "2026-12-06");
    CHECK(test, nights_holds(shown, "\"position\":\"host\"") && !nights_holds(shown, "barman"));
    read.person = VB_ROBIN;
    CHECK(test, strcmp(nights_between(&read, "2026-12-04", "2026-12-06"), "[]") == 0);
    read.person = 0;
    CHECK(test, strcmp(nights_between(&read, "2026-12-04", "2026-12-06"), "not collected") == 0);
}

static void t_nights_are_one_to_sixty_two(ctest_t *test) {
    CHECK(test, nights_crew());
    CHECK(test, nights_of("2026-12-01", "2027-01-31")[0] == '[');
    CHECK(test, strcmp(nights_of("2026-12-01", "2027-02-01"), "not collected") == 0);
    CHECK(test, strcmp(nights_of("2026-12-05", "2026-12-04"), "not collected") == 0);
}

static bool nights_one(const vb_event_spec *event) {
    vb_row_spec door = {VB_LOUNGE, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
    return vb_scene() && view_shifts_vb_event(event) && vb_row(&door) && vb_publish();
}

static void t_an_event_not_yet_published_is_listed_as_in_the_text(ctest_t *test) {
    vb_event_spec draft = {VB_LOUNGE, "2026-12-04", 22, 0, 240, "Draft night", NULL, 0};
    CHECK(test, nights_one(&draft));
    CHECK(test, nights_holds(nights_of("2026-12-04", "2026-12-04"), "\"title\":\"Draft night\""));
    CHECK(test, nights_holds(nights_json, "\"state\":\"planned\""));
    draft.status = 3;
    CHECK(test, nights_one(&draft));
    CHECK(test, nights_holds(nights_of("2026-12-04", "2026-12-04"), "\"state\":\"cancelled\""));
}

static void t_new_year_s_shift_is_on_the_night_of_its_start_while_it_runs(ctest_t *test) {
    vb_event_spec year = {VB_LOUNGE, "2026-12-31", 22, 0, 900, "New year", NULL, 1};
    CHECK(test, nights_one(&year));
    view_shifts_mine_read read = nights_read(VB_SAM, "2026-12-31");
    CHECK(test, nights_holds(nights_between(&read, "2026-12-31", "2026-12-31"), "\"night\":20818,"));
    read.now_utc = vb_local("2027-01-01", 8, 0);
    CHECK(test, nights_holds(nights_between(&read, "2026-12-31", "2026-12-31"), "\"to\":\"night:2026-12-31\""));
    CHECK(test, strcmp(nights_between(&read, "2027-01-01", "2027-01-01"), "[]") == 0);
}

static void t_a_start_after_midnight_belongs_to_the_night_before(ctest_t *test) {
    vb_event_spec late = {VB_LOUNGE, "2026-12-05", 1, 0, 240, "Late", NULL, 1};
    CHECK(test, nights_one(&late));
    CHECK(test, nights_holds(nights_of("2026-12-04", "2026-12-04"), "\"to\":\"night:2026-12-04\""));
    CHECK(test, strcmp(nights_of("2026-12-05", "2026-12-05"), "[]") == 0);
}

static bool nights_hours(const char *date, int32_t minutes_long, const char *words) {
    vb_event_spec night = {VB_LOUNGE, date, 22, 0, minutes_long, "Change", NULL, 1};
    return nights_one(&night) && nights_holds(nights_of(date, date), words);
}

static void t_the_change_of_clocks_moves_no_hour_of_a_shift(ctest_t *test) {
    CHECK(test, nights_hours("2027-03-27", 480, "\"start\":1320,\"end\":420,"));
    CHECK(test, nights_hours("2027-10-30", 420, "\"start\":1320,\"end\":240,"));
}

static void t_two_shifts_at_once_are_told_as_an_overlap(ctest_t *test) {
    vb_row_spec barman = {VB_FRI, VB_BARMAN, 1, 0, VB_SAM};
    vb_row_spec host = {VB_FRI, VB_HOST, 1, 0, VB_SAM};
    CHECK(test, vb_scene() && vb_row(&barman) && vb_publish());
    CHECK(test, nights_holds(nights_of("2026-12-04", "2026-12-04"), "\"overlap\":false"));
    CHECK(test, vb_row(&host) && vb_publish());
    CHECK(test, nights_holds(nights_of("2026-12-04", "2026-12-04"), "\"overlap\":true"));
    CHECK(test, nights_holds(nights_json, "\"notes\":[{\"text\":\"This shift overlaps another one of yours.\"}]"));
}

static bool nights_many_rows(void) {
    static const char *const dates[] = {"2027-01-05", "2027-01-06", "2027-01-07", "2027-01-08", "2027-01-09"};
    char text[NIGHTS_ID_TEXT];
    if (!vb_scene()) return false;
    for (unsigned number = 1; number <= NIGHTS_EVENTS; number++) {
        bool last = number == NIGHTS_EVENTS;
        vb_event_spec event = {text, last ? "2027-02-20" : dates[number % 5], 22, 0, 420, last ? "Last Night" : "Night", VB_VELVET, 1};
        vb_row_spec door = {text, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
        vb_row_spec host = {text, VB_HOST, 1, STAFF_ROW_ADDED, VB_SAM};
        (void)snprintf(text, sizeof text, "d1000000-0000-4000-8000-000000000%03u", number);
        if (!view_shifts_vb_event(&event) || !vb_row(&door) || !vb_row(&host)) return false;
    }
    return vb_publish();
}

static uint64_t nights_rest(void) {
    rows_data data;
    rows_place place = {0};
    if (!rows_data_open(&data, nights_place, nights_bytes, &view_shifts_mine_table)) return UINT64_MAX;
    while (rows_data_next(&data, &place)) continue;
    return rows_data_rest(&data, (rows_place){.end = data.bytes}, VIEW_SHIFTS_SHAPE_MINE);
}

static void t_a_person_with_800_shifts_finds_the_last_night_and_the_count(ctest_t *test) {
    CHECK(test, nights_many_rows());
    CHECK(test, nights_holds(nights_of("2027-02-20", "2027-02-20"), "\"title\":\"Last Night\""));
    CHECK_EQ_U64(test, nights_rest(), 0);
    CHECK(test, !nights_holds(nights_of("2027-01-05", "2027-01-09"), "Last Night"));
    CHECK_EQ_U64(test, nights_rest(), NIGHTS_EVENTS * 2 - 2 - NIGHTS_ROWS);
    CHECK(test, nights_holds(nights_of("2027-01-10", "2027-01-10"), "[]"));
    CHECK_EQ_U64(test, nights_rest(), 0);
}

static bool nights_two_events(const char *name) {
    vb_event_spec lounge = {VB_LOUNGE, "2026-12-04", 23, 0, 240, name, NULL, 1};
    vb_row_spec barman = {VB_FRI, VB_BARMAN, 1, 0, VB_SAM};
    vb_row_spec door = {VB_LOUNGE, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
    return vb_scene() && view_shifts_vb_event(&lounge) && vb_row(&barman) && vb_row(&door) && vb_publish();
}

static void t_an_overlap_names_the_other_event_and_the_moment(ctest_t *test) {
    CHECK(test, nights_two_events("Late Lounge") && nights_of("2026-12-04", "2026-12-04") != NULL);
    CHECK(test, nights_holds(nights_json, "\"notes\":[{\"text\":\"Overlaps Late Lounge, from 23:00.\"}]"));
    CHECK(test, nights_holds(nights_json, "\"notes\":[{\"text\":\"Overlaps Velvet Friday, until 06:00.\"}]"));
    CHECK(test, !nights_holds(nights_json, "another one of yours"));
}

static void t_an_overlap_with_an_event_without_a_name_is_told_without_it(ctest_t *test) {
    CHECK(test, nights_two_events("") && nights_of("2026-12-04", "2026-12-04") != NULL);
    CHECK(test, nights_holds(nights_json, "\"notes\":[{\"text\":\"This shift overlaps another one of yours.\"}]"));
    CHECK(test, nights_holds(nights_json, "\"notes\":[{\"text\":\"Overlaps Velvet Friday, until 06:00.\"}]"));
}

static void t_an_event_that_is_gone_overlaps_nothing(ctest_t *test) {
    CHECK(test, nights_two_events("Late Lounge") && vb_drop_event(VB_LOUNGE) && vb_publish());
    CHECK(test, nights_of("2026-12-04", "2026-12-04") != NULL);
    CHECK(test, nights_holds(nights_json, "Velvet Friday"));
    CHECK(test, !nights_holds(nights_json, "Overlaps") && !nights_holds(nights_json, "another one of yours"));
}

CTEST_SUITE("view_shifts_mine_nights",
            {"a_person_with_800_shifts_finds_the_last_night_and_the_count", t_a_person_with_800_shifts_finds_the_last_night_and_the_count},
            {"an_overlap_names_the_other_event_and_the_moment", t_an_overlap_names_the_other_event_and_the_moment},
            {"an_overlap_with_an_event_without_a_name_is_told_without_it", t_an_overlap_with_an_event_without_a_name_is_told_without_it},
            {"an_event_that_is_gone_overlaps_nothing", t_an_event_that_is_gone_overlaps_nothing},
            {"one_night_has_its_own_shifts_and_those_without_a_night", t_one_night_has_its_own_shifts_and_those_without_a_night},
            {"several_nights_add_the_events_that_are_gone", t_several_nights_add_the_events_that_are_gone},
            {"nobody_sees_the_shift_of_another", t_nobody_sees_the_shift_of_another},
            {"nights_are_one_to_sixty_two", t_nights_are_one_to_sixty_two},
            {"an_event_not_yet_published_is_listed_as_in_the_text", t_an_event_not_yet_published_is_listed_as_in_the_text},
            {"new_year_s_shift_is_on_the_night_of_its_start_while_it_runs", t_new_year_s_shift_is_on_the_night_of_its_start_while_it_runs},
            {"a_start_after_midnight_belongs_to_the_night_before", t_a_start_after_midnight_belongs_to_the_night_before},
            {"the_change_of_clocks_moves_no_hour_of_a_shift", t_the_change_of_clocks_moves_no_hour_of_a_shift},
            {"two_shifts_at_once_are_told_as_an_overlap", t_two_shifts_at_once_are_told_as_an_overlap})
