#include "apps/club/face/mine/mine.h"

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { TEST_BYTES = 65536, TEST_WORDS_BYTES = 1024, TEST_LONG_BYTES = 199 };

typedef struct test_shift {
    const char *number;
    const char *title;
    const char *day_words;
    const char *time_words;
    const char *position;
    const char *state;
    const char *link;
    const char *first_note;
    const char *second_note;
} test_shift;

typedef struct test_shifts {
    const test_shift *shifts;
    uint32_t count;
    uint32_t rest;
} test_shifts;

static unsigned char test_source[TEST_BYTES];
static unsigned char test_joined[TEST_BYTES];
static char test_json[TEST_BYTES];
static char test_words[TEST_WORDS_BYTES];
static uint32_t test_joined_bytes;

static void test_note(rows *builder, const char *words) {
    if (words == NULL) return;
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE_NOTE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_NOTE_TEXT, core_str_from_cstr(words));
}

static void test_opt(rows *builder, uint8_t key, const char *words) {
    if (words != NULL) rows_text_data(builder, key, core_str_from_cstr(words));
}

static void test_fill_one(rows *builder, const test_shift *shift) {
    rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
    rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr(shift->number));
    test_opt(builder, VIEW_SHIFTS_KEY_TITLE, shift->title);
    test_opt(builder, VIEW_SHIFTS_KEY_DAY_WORDS, shift->day_words);
    test_opt(builder, VIEW_SHIFTS_KEY_TIME_WORDS, shift->time_words);
    test_opt(builder, VIEW_SHIFTS_KEY_POSITION, shift->position);
    test_opt(builder, VIEW_SHIFTS_KEY_STATE, shift->state);
    rows_text_data(builder, VIEW_SHIFTS_KEY_WORK_WORDS, core_str_from_cstr("not shown here"));
    test_opt(builder, VIEW_SHIFTS_KEY_TO, shift->link);
    test_note(builder, shift->first_note);
    test_note(builder, shift->second_note);
}

static void test_fill(rows *builder, const void *subject) {
    const test_shifts *asked = subject;
    for (uint32_t index = 0; index < asked->count; index++) test_fill_one(builder, &asked->shifts[index]);
    rows_rest(builder, VIEW_SHIFTS_SHAPE_MINE, asked->rest);
}

static void test_join(rows *builder, const void *subject) {
    mine_fill(builder, subject);
}

static core_str_t test_shown(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static const char *test_written(void) {
    rows_data data;
    rows_place place = {0};
    rows_words words = {.place = test_words, .capacity = sizeof test_words, .shown = test_shown, .broken = core_str_from_cstr("?")};
    core_buf_t out;
    json_writer_t writer;
    memset(test_json, 0, sizeof test_json);
    if (!rows_data_open(&data, test_joined, test_joined_bytes, &mine_table)) return "not open";
    if (!core_buf_init(&out, test_json, sizeof test_json - 1) || !json_w_init(&writer, &out)) return "no writer";
    json_w_begin_array(&writer);
    while (rows_data_next(&data, &place)) (void)rows_data_write(&data, place, &words, &writer);
    json_w_end_array(&writer);
    return json_w_ok(&writer) ? test_json : "not written";
}

static const char *test_run(const test_shifts *asked) {
    rows_data source;
    uint32_t bytes = 0;
    rows_reply given = {.fill = test_fill, .subject = asked};
    rows_reply joined = {.fill = test_join, .subject = &source};
    if (!rows_collect(&given, test_source, sizeof test_source, &bytes)) return "not given";
    if (!rows_data_open(&source, test_source, bytes, &view_shifts_mine_table)) return "not read";
    if (!rows_collect(&joined, test_joined, sizeof test_joined, &test_joined_bytes)) return "not joined";
    return test_written();
}

static uint32_t test_count_in(const char *haystack, const char *needle) {
    uint32_t count = 0;
    size_t len = strlen(needle);
    for (const char *place = strstr(haystack, needle); len > 0 && place != NULL; place = strstr(place + len, needle)) count++;
    return count;
}

static void t_the_table_is_sound_and_every_row_has_its_number(ctest_t *test) {
    CHECK(test, rows_table_sound(&mine_table) && rows_table_told(&mine_table));
    CHECK(test, rows_table_ids(&mine_table, 2) && rows_table_ids(&mine_table, 4));
    CHECK(test, rows_table_ids(&mine_table, 5) && rows_table_ids(&mine_table, 6) && rows_table_ids(&mine_table, 7));
}

static void t_the_next_shift_leads_and_stands_once(ctest_t *test) {
    static const test_shift shifts[] = {
        {.number = "s1", .title = "One", .day_words = "Sun 17 Jan", .time_words = "21:00 to 03:00", .position = "Bar 2", .state = "planned",
         .link = "night:2027-01-17"},
        {.number = "s2", .title = "Two", .state = "planned", .link = "night:2027-01-18"},
        {.number = "s3", .title = "Three", .state = "planned", .link = "night:2027-01-19"},
        {.number = "s4", .title = "Four", .state = "planned", .link = "night:2027-01-20"},
        {.number = "s5", .title = "Five", .state = "planned", .link = "night:2027-01-21"},
    };
    const char *json = test_run(&(test_shifts){.shifts = shifts, .count = 5});
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"lead\""), 1);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"later\""), 1);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"s1\""), 1);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"s2\""), 2);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"s3\""), 2);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"s4\""), 2);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"s5\""), 2);
    CHECK(test, strstr(json, "\"lead\":[{\"id\":\"s1\"") != NULL);
    CHECK(test, strstr(json, "\"later\":[{\"id\":\"s2\"") != NULL);
}

static void t_one_shift_has_no_later_card(ctest_t *test) {
    static const test_shift one = {.number = "s1", .title = "Lantern Night", .state = "planned", .link = "night:2027-01-17"};
    const char *json = test_run(&(test_shifts){.shifts = &one, .count = 1});
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"lead\""), 1);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"later\""), 0);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"head\""), 0);
}

static void t_a_cancelled_first_shift_does_not_lead(ctest_t *test) {
    static const test_shift shifts[] = {
        {.number = "s21", .title = "Old Night (cancelled)", .state = "cancelled", .link = "night:2027-01-21",
         .first_note = "This event is cancelled.", .second_note = "Overlaps Next, from 23:00."},
        {.number = "s22", .title = "Bright Night", .state = "planned", .link = "night:2027-01-22"},
    };
    const char *json = test_run(&(test_shifts){.shifts = shifts, .count = 2});
    CHECK(test, strstr(json, "\"lead\":[{\"id\":\"s22\"") != NULL);
    CHECK(test, strstr(json, "\"later\":[{\"id\":\"s21\"") != NULL);
    CHECK(test, strstr(json, "\"err\":[{\"text\":\"This event is cancelled.\"}]") != NULL);
    CHECK(test, strstr(json, "\"warn\":[{\"text\":\"Overlaps Next, from 23:00.\"}]") != NULL);
}

static void t_a_shift_without_its_event_is_a_row_without_a_press(ctest_t *test) {
    static const test_shift shifts[] = {
        {.number = "s1", .title = "(removed)", .state = "gone", .first_note = "No longer there."},
        {.number = "s2", .title = "Velvet Hour", .state = "planned", .link = ""},
        {.number = "s3", .title = "Lantern Night", .state = "planned", .link = "night:2027-01-18"},
    };
    const char *json = test_run(&(test_shifts){.shifts = shifts, .count = 3});
    CHECK(test, strstr(json, "\"lead\":[{\"id\":\"s3\"") != NULL);
    CHECK(test, strstr(json, "\"id\":\"s1\",\"open\":[],\"gone\":[{\"id\":\"s1\"}],\"err\":[],\"warn\":[{\"text\":\"No longer there.\"}]") != NULL);
    CHECK(test, strstr(json, "\"id\":\"s2\",\"open\":[],\"gone\":[{\"id\":\"s2\"}],\"err\":[],\"warn\":[]") != NULL);
    CHECK(test, strstr(json, "Velvet Hour") == NULL && strstr(json, "(removed)") == NULL);
}

static void t_only_cancelled_shifts_have_no_lead(ctest_t *test) {
    static const test_shift shifts[] = {
        {.number = "s1", .title = "One", .state = "cancelled", .link = "night:2027-01-17", .first_note = "This event is cancelled."},
        {.number = "s2", .title = "Two", .state = "gone", .first_note = "Gone."},
    };
    const char *json = test_run(&(test_shifts){.shifts = shifts, .count = 2});
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"lead\""), 0);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"later\""), 1);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"head\""), 1);
}

static void t_a_long_note_and_a_long_name_are_whole(ctest_t *test) {
    static char long_name[TEST_LONG_BYTES + 1];
    static char long_note[TEST_LONG_BYTES + 1];
    size_t used = 0;
    while (used + 2 <= TEST_LONG_BYTES) {
        long_name[used] = (char)0xC3;
        long_name[used + 1] = (char)0xA9;
        long_note[used] = (char)0xC3;
        long_note[used + 1] = (char)0xBC;
        used += 2;
    }
    long_name[used] = 'a';
    long_note[used] = 'b';
    long_name[TEST_LONG_BYTES] = '\0';
    long_note[TEST_LONG_BYTES] = '\0';
    const test_shift one = {.number = "s1", .title = long_name, .state = "planned", .link = "night:2027-01-17", .first_note = long_note};
    const char *json = test_run(&(test_shifts){.shifts = &one, .count = 1});
    CHECK_EQ_U64(test, strlen(long_name), 199);
    CHECK_EQ_U64(test, strlen(long_note), 199);
    CHECK(test, strstr(json, long_name) != NULL);
    CHECK(test, strstr(json, long_note) != NULL);
}

static void t_an_event_removed_and_back_again_changes_only_its_own_row(ctest_t *test) {
    test_shift shifts[] = {
        {.number = "s1", .title = "Lantern Night", .state = "planned", .link = "night:2027-01-15"},
        {.number = "s2", .title = "Velvet Hour", .state = "planned", .link = "night:2027-01-16"},
    };
    const test_shifts asked = {.shifts = shifts, .count = 2};
    CHECK(test, strstr(test_run(&asked), "\"gone\":[{") == NULL);
    shifts[0].link = NULL;
    CHECK(test, strstr(test_run(&asked), "\"lead\":[{\"id\":\"s2\"") != NULL);
    CHECK(test, strstr(test_json, "\"open\":[],\"gone\":[{\"id\":\"s1\"") != NULL);
    CHECK(test, strstr(test_json, "night:2027-01-15") == NULL && strstr(test_json, "night:2027-01-16") != NULL);
    shifts[0].link = "night:2027-01-15";
    CHECK(test, strstr(test_run(&asked), "\"gone\":[{") == NULL);
}

static void t_no_shift_gives_no_row_and_the_rest_is_handed_on(ctest_t *test) {
    static const test_shift one = {.number = "s1", .title = "Lantern Night", .state = "planned", .link = "night:2027-01-17"};
    rows_data data;
    CHECK_EQ_STR(test, test_run(&(test_shifts){0}), "[]");
    (void)test_run(&(test_shifts){.shifts = &one, .count = 1, .rest = 7});
    CHECK(test, rows_data_open(&data, test_joined, test_joined_bytes, &mine_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){.end = data.bytes}, mine_table.shape), 7);
}

static void t_shifts_after_a_delayed_lead_stay_in_later(ctest_t *test) {
    static const test_shift shifts[] = {
        {.number = "s1", .title = "One", .state = "cancelled", .link = "night:2027-01-17", .first_note = "Cancelled."},
        {.number = "s2", .title = "Two", .state = "planned", .link = "night:2027-01-18"},
        {.number = "s3", .title = "Three", .state = "planned", .link = "night:2027-01-19"},
    };
    const char *json = test_run(&(test_shifts){.shifts = shifts, .count = 3});
    CHECK(test, strstr(json, "\"lead\":[{\"id\":\"s2\"") != NULL);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"s2\""), 1);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"s1\""), 2);
    CHECK_EQ_U64(test, test_count_in(json, "\"id\":\"s3\""), 2);
}

static void t_twenty_later_shifts_fit_and_twenty_one_sets_rest(ctest_t *test) {
    static test_shift shifts[22];
    rows_data data;
    for (uint32_t index = 0; index < 22; index++) {
        shifts[index] = (test_shift){.number = "s1", .title = "Shift", .state = "planned", .link = "night:2027-01-17"};
    }
    const char *json = test_run(&(test_shifts){.shifts = shifts, .count = 21});
    CHECK_EQ_U64(test, test_count_in(json, "\"open\":[{"), 20);
    CHECK(test, rows_data_open(&data, test_joined, test_joined_bytes, &mine_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){.end = data.bytes}, mine_table.shape), 0);
    json = test_run(&(test_shifts){.shifts = shifts, .count = 22});
    CHECK_EQ_U64(test, test_count_in(json, "\"open\":[{"), 20);
    CHECK(test, rows_data_open(&data, test_joined, test_joined_bytes, &mine_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){.end = data.bytes}, mine_table.shape), 1);
}

static void t_null_inputs_do_not_crash(ctest_t *test) {
    rows_data empty = {0};
    uint32_t bytes = 0;
    rows_reply joined = {.fill = test_join, .subject = &empty};
    mine_fill(NULL, NULL);
    mine_fill(NULL, &empty);
    CHECK(test, rows_collect(&joined, test_joined, sizeof test_joined, &bytes));
    CHECK(test, rows_data_open(&empty, test_joined, bytes, &mine_table));
    CHECK_EQ_U64(test, empty.bytes, 0);
}

CTEST_SUITE("mine",
            {"the_table_is_sound_and_every_row_has_its_number", t_the_table_is_sound_and_every_row_has_its_number},
            {"the_next_shift_leads_and_stands_once", t_the_next_shift_leads_and_stands_once},
            {"one_shift_has_no_later_card", t_one_shift_has_no_later_card},
            {"a_cancelled_first_shift_does_not_lead", t_a_cancelled_first_shift_does_not_lead},
            {"a_shift_without_its_event_is_a_row_without_a_press", t_a_shift_without_its_event_is_a_row_without_a_press},
            {"only_cancelled_shifts_have_no_lead", t_only_cancelled_shifts_have_no_lead},
            {"a_long_note_and_a_long_name_are_whole", t_a_long_note_and_a_long_name_are_whole},
            {"an_event_removed_and_back_again_changes_only_its_own_row", t_an_event_removed_and_back_again_changes_only_its_own_row},
            {"no_shift_gives_no_row_and_the_rest_is_handed_on", t_no_shift_gives_no_row_and_the_rest_is_handed_on},
            {"shifts_after_a_delayed_lead_stay_in_later", t_shifts_after_a_delayed_lead_stay_in_later},
            {"twenty_later_shifts_fit_and_twenty_one_sets_rest", t_twenty_later_shifts_fit_and_twenty_one_sets_rest},
            {"null_inputs_do_not_crash", t_null_inputs_do_not_crash})
