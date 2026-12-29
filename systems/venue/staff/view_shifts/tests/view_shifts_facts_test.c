#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/jw/jw.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

enum { FACTS_PLACE_BYTES = 65488, FACTS_JSON_BYTES = 65536, FACTS_CLEAN_BYTES = 512, FACTS_ROWS = 10, FACTS_NIGHTS = 31 };
enum { FACTS_ID_BYTES = 64, FACTS_PAY = 7000 };

static unsigned char facts_place[FACTS_PLACE_BYTES];
static uint32_t facts_bytes;
static unsigned char facts_kept[FACTS_PLACE_BYTES];
static uint32_t facts_kept_bytes;
static char facts_json[FACTS_JSON_BYTES];
static char facts_clean[FACTS_CLEAN_BYTES];
static view_shifts_overlaps facts_overlaps;

static core_str_t facts_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static bool facts_crew(void) {
    vb_event_spec lounge = {VB_LOUNGE, "2026-12-04", 23, 0, 240, "Late Lounge", NULL, 3};
    vb_row_spec barman = {VB_FRI, VB_BARMAN, 1, 0, VB_SAM};
    vb_row_spec door = {VB_LOUNGE, VB_DOOR, 1, STAFF_ROW_ADDED, VB_SAM};
    vb_row_spec guard = {VB_SUN, VB_SECURITY, 1, STAFF_ROW_ADDED, VB_SAM};
    vb_row_spec gone = {VB_FRI2, VB_BARMAN, 1, 0, VB_SAM};
    return vb_scene() && vb_row(&barman) && vb_row(&door) && vb_row(&guard) && vb_row(&gone) && vb_drop_event(VB_FRI2) &&
           view_shifts_vb_event(&lounge) && vb_publish();
}

static view_shifts_mine_read facts_read(int64_t now_utc) {
    view_shifts_mine_read read = {.roster = vb_roster(), .calendar = vb_calendar(), .people = vb_people(), .now_utc = now_utc,
                                  .person = VB_SAM, .rows = FACTS_ROWS, .overlaps = &facts_overlaps};
    read.scratch = vb_view_scratch();
    return read;
}

static bool facts_write(json_writer_t *writer) {
    rows_words words = {.place = facts_clean, .capacity = sizeof facts_clean, .shown = facts_shown, .broken = core_str_from_cstr("?")};
    rows_place place = {0};
    rows_data data;
    bool written = rows_data_open(&data, facts_place, facts_bytes, &view_shifts_mine_table);
    json_w_begin_array(writer);
    while (written && rows_data_next(&data, &place)) written = rows_data_write(&data, place, &words, writer);
    json_w_end_array(writer);
    return written && json_w_ok(writer);
}

static const char *facts_of(const view_shifts_mine_read *read) {
    json_writer_t writer;
    core_buf_t out;
    if (!view_shifts_mine_collect(read, facts_place, sizeof facts_place, &facts_bytes)) return "not collected";
    if (!core_buf_init(&out, facts_json, sizeof facts_json) || !json_w_init(&writer, &out)) return "no writer";
    return facts_write(&writer) ? core_buf_cstr(&out) : "not written";
}

static uint32_t facts_count(const char *part) {
    uint32_t count = 0;
    for (const char *found = strstr(facts_json, part); found != NULL; found = strstr(found + 1, part)) count++;
    return count;
}

static bool facts_say(const char *part) {
    return strstr(facts_json, part) != NULL;
}

static void t_a_shift_gives_its_facts(ctest_t *test) {
    view_shifts_mine_read read = facts_read(vb_local("2026-12-03", 12, 0));
    CHECK(test, facts_crew());
    CHECK(test, facts_of(&read)[0] == '[');
    CHECK(test, facts_say("\"event_title\":\"Velvet Friday\",\"position_name\":\"barman\",\"position_number\":1,\"near\":\"tomorrow\",\"from_before\":false,"
                          "\"night_day\":20791,\"start_at\":1796410800,\"end_at\":1796443200,\"to_night\":\"night:2026-12-04\""));
    CHECK(test, facts_say("\"near\":\"other\",\"from_before\":false,\"night_day\":20793"));
}

static void t_an_overlap_names_the_other_shift(ctest_t *test) {
    view_shifts_mine_read read = facts_read(vb_local("2026-12-03", 12, 0));
    CHECK(test, facts_crew());
    CHECK(test, facts_of(&read)[0] == '[');
    CHECK(test, facts_say("\"overlap_title\":\"Late Lounge\",\"overlap_start_at\":1796418000,\"overlap_end_at\":1796432400"));
    CHECK(test, facts_say("\"overlap_title\":\"Velvet Friday\",\"overlap_start_at\":1796410800,\"overlap_end_at\":1796443200"));
    CHECK_EQ_U64(test, facts_count("\"overlap_title\":null"), 2);
}

static void t_a_gone_event_is_not_known_and_never_empty(ctest_t *test) {
    view_shifts_mine_read read = facts_read(vb_local("2026-12-03", 12, 0));
    CHECK(test, facts_crew());
    CHECK(test, facts_of(&read)[0] == '[');
    CHECK_EQ_U64(test, facts_count("\"state\":\"gone\""), 1);
    CHECK_EQ_U64(test, facts_count("\"night_day\":null"), 1);
    CHECK_EQ_U64(test, facts_count("\"start_at\":null"), 1);
    CHECK_EQ_U64(test, facts_count("\"end_at\":null"), 1);
    CHECK_EQ_U64(test, facts_count("\"to_night\":null"), 1);
    CHECK_EQ_U64(test, facts_count("\"event_title\":null"), 1);
}

static uint32_t facts_named(const char *name, const char *part) {
    vb_event_spec lounge = {VB_LOUNGE, "2026-12-04", 23, 0, 240, name, NULL, 3};
    view_shifts_mine_read read = facts_read(vb_local("2026-12-03", 12, 0));
    if (!view_shifts_vb_event(&lounge) || !vb_publish() || facts_of(&read)[0] != '[') return 0;
    return facts_count(part);
}

static void t_the_longest_name_is_whole_and_a_cut_one_ends_after_a_word(ctest_t *test) {
    static const char whole[] = "Slow Music and Long Letters: an evening for everybody w";
    static const char filled[] = "Slow Music and Long Letters: an evening for everybody wh";
    CHECK(test, facts_crew());
    CHECK_EQ_U64(test, facts_named(whole, "_title\":\"Slow Music and Long Letters: an evening for everybody w\""), 2);
    CHECK_EQ_U64(test, facts_named(filled, "_title\":\"Slow Music and Long Letters: an evening for everybody\xE2\x80\xA6\""), 2);
}

static void t_the_first_shift_that_takes_place_leads(ctest_t *test) {
    vb_event_spec cancelled = {VB_FRI, "2026-12-04", 21, 0, 540, "Velvet Friday", VB_VELVET, 3};
    view_shifts_mine_read read = facts_read(vb_local("2026-12-03", 12, 0));
    CHECK(test, facts_crew());
    CHECK(test, facts_of(&read)[0] == '[');
    CHECK_EQ_U64(test, facts_count("\"leads\":true"), 1);
    CHECK(test, strstr(facts_json, "\"leads\":true") < strstr(facts_json, "Late Lounge\",\"position_name"));
    CHECK(test, view_shifts_vb_event(&cancelled) && vb_publish());
    CHECK(test, facts_of(&read)[0] == '[');
    CHECK_EQ_U64(test, facts_count("\"leads\":true"), 1);
    CHECK(test, strstr(facts_json, "\"leads\":true") > strstr(facts_json, "\"event_title\":\"Quiet Sunday\""));
}

static view_shifts_mine_read facts_next(int64_t now_utc, int32_t tonight) {
    view_shifts_mine_read read = facts_read(now_utc);
    read.only_next = true;
    read.names_lost = true;
    read.from_night = tonight + 1;
    read.to_night = tonight + FACTS_NIGHTS;
    return read;
}

static void t_only_the_next_shift_after_tonight(ctest_t *test) {
    view_shifts_mine_read read = facts_next(vb_local("2026-12-03", 12, 0), 20790);
    rows_data data;
    CHECK(test, facts_crew());
    CHECK(test, facts_of(&read)[0] == '[');
    CHECK_EQ_U64(test, facts_count("\"position_number\""), 1);
    CHECK(test, facts_say("\"event_title\":\"Velvet Friday\""));
    CHECK(test, rows_data_open(&data, facts_place, facts_bytes, &view_shifts_mine_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){.end = data.bytes}, VIEW_SHIFTS_SHAPE_MINE), 0);
    read = facts_next(vb_local("2026-12-04", 12, 0), 20791);
    CHECK(test, facts_of(&read)[0] == '[');
    CHECK(test, facts_say("\"event_title\":\"Quiet Sunday\"") && !facts_say("Velvet Friday\",\"position_name"));
    read = facts_next(vb_local("2027-03-01", 12, 0), 20878);
    CHECK_EQ_STR(test, facts_of(&read), "[]");
}

static void t_the_list_goes_on_after_a_shift(ctest_t *test) {
    char after[FACTS_ID_BYTES];
    rows_start start = {.before = 7};
    view_shifts_mine_read read = facts_read(vb_local("2026-12-03", 12, 0));
    CHECK(test, facts_crew());
    CHECK(test, facts_of(&read)[0] == '[');
    const char *number = strstr(facts_json, "\"id\":\"") + sizeof "\"id\":\"" - 1;
    size_t length = strcspn(number, "\"");
    CHECK(test, length < sizeof after);
    memcpy(after, number, length);
    start.after = (core_str_t){after, length};
    read.start = &start;
    CHECK(test, facts_of(&read)[0] == '[');
    CHECK(test, start.found);
    CHECK_EQ_U64(test, start.before, 1);
    CHECK_EQ_U64(test, facts_count("\"position_number\""), 3);
    CHECK_EQ_U64(test, facts_count("\"leads\":true"), 0);
    start.after = core_str_from_cstr("nobody.1.1");
    CHECK(test, facts_of(&read)[0] == '[');
    CHECK(test, !start.found);
    CHECK_EQ_U64(test, start.before, 0);
    CHECK_EQ_U64(test, facts_count("\"position_number\""), 4);
}

static bool facts_keep(const view_shifts_mine_read *read) {
    facts_kept_bytes = 0;
    if (!view_shifts_mine_collect(read, facts_kept, sizeof facts_kept, &facts_kept_bytes)) return false;
    return facts_kept_bytes > 0;
}

static bool facts_same(const view_shifts_mine_read *read) {
    if (!view_shifts_mine_collect(read, facts_place, sizeof facts_place, &facts_bytes)) return false;
    return facts_bytes == facts_kept_bytes && memcmp(facts_place, facts_kept, facts_bytes) == 0;
}

static bool facts_put_colleagues(void) {
    vb_event_spec hidden = {VB_QUIET, "2026-12-04", 20, 0, 600, "Hidden Example", NULL, 3};
    vb_row_spec beside = {VB_FRI, VB_BARMAN, 2, 0, VB_KIM};
    vb_row_spec lost = {VB_FRI2, VB_HOST, 1, 0, VB_KIM};
    vb_row_spec other = {VB_QUIET, VB_HOST, 1, STAFF_ROW_ADDED, VB_KIM};
    return view_shifts_vb_event(&hidden) && vb_row(&beside) && vb_row(&lost) && vb_row(&other) && vb_publish();
}

static bool facts_put_pay_and_notes(void) {
    vb_row_spec mine = {VB_FRI, VB_BARMAN, 1, STAFF_ROW_PAY_FIXED, VB_SAM};
    return vb_row_timed(&mine, 0, 0, FACTS_PAY) && vb_note(VB_FRI, VB_BARMAN, 1, "only for the owners") && vb_note(VB_SUN, VB_SECURITY, 1, "late again") &&
           vb_publish();
}

static void t_shifts_of_colleagues_leave_no_trace(ctest_t *test) {
    view_shifts_mine_read read = facts_read(vb_local("2026-12-03", 12, 0));
    CHECK(test, facts_crew());
    CHECK(test, facts_keep(&read));
    CHECK(test, facts_put_colleagues());
    CHECK(test, facts_same(&read));
    read = facts_next(vb_local("2026-12-03", 12, 0), 20790);
    CHECK(test, facts_keep(&read));
    read.person = VB_KIM;
    CHECK(test, !facts_same(&read));
}

static void t_pay_and_notes_leave_no_trace(ctest_t *test) {
    view_shifts_mine_read read = facts_read(vb_local("2026-12-03", 12, 0));
    CHECK(test, facts_crew());
    CHECK(test, facts_keep(&read));
    CHECK(test, facts_put_pay_and_notes());
    CHECK(test, facts_same(&read));
}

CTEST_SUITE("view_shifts_facts", {"shifts_of_colleagues_leave_no_trace", t_shifts_of_colleagues_leave_no_trace},
            {"pay_and_notes_leave_no_trace", t_pay_and_notes_leave_no_trace},
            {"a_shift_gives_its_facts", t_a_shift_gives_its_facts},
            {"an_overlap_names_the_other_shift", t_an_overlap_names_the_other_shift},
            {"a_gone_event_is_not_known_and_never_empty", t_a_gone_event_is_not_known_and_never_empty},
            {"the_longest_name_is_whole_and_a_cut_one_ends_after_a_word", t_the_longest_name_is_whole_and_a_cut_one_ends_after_a_word},
            {"the_first_shift_that_takes_place_leads", t_the_first_shift_that_takes_place_leads},
            {"only_the_next_shift_after_tonight", t_only_the_next_shift_after_tonight},
            {"the_list_goes_on_after_a_shift", t_the_list_goes_on_after_a_shift})
