#include "apps/club/face/mine/mine.h"

#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { TEST_BYTES = 65536, TEST_WORDS_BYTES = 1024 };

typedef struct test_shift {
    const char *number;
    const char *title;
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

static void test_fill(rows *builder, const void *subject) {
    const test_shifts *asked = subject;
    for (uint32_t index = 0; index < asked->count; index++) {
        const test_shift *shift = &asked->shifts[index];
        rows_begin(builder, VIEW_SHIFTS_SHAPE_MINE);
        rows_text_data(builder, VIEW_SHIFTS_KEY_ROW, core_str_from_cstr(shift->number));
        rows_text_data(builder, VIEW_SHIFTS_KEY_TITLE, core_str_from_cstr(shift->title));
        rows_text_data(builder, VIEW_SHIFTS_KEY_WORK_WORDS, core_str_from_cstr("not shown here"));
        if (shift->link != NULL) rows_text_data(builder, VIEW_SHIFTS_KEY_TO, core_str_from_cstr(shift->link));
        test_note(builder, shift->first_note);
        test_note(builder, shift->second_note);
    }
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

static void t_the_table_is_sound_and_every_row_has_its_number(ctest_t *test) {
    CHECK(test, rows_table_sound(&mine_table) && rows_table_told(&mine_table));
    CHECK(test, rows_table_ids(&mine_table, 2) && rows_table_ids(&mine_table, 4));
}

static void t_a_shift_with_its_event_is_open_and_one_without_is_gone(ctest_t *test) {
    static const test_shift shifts[] = {{.number = "s1", .title = "Lantern Night", .link = "night:2027-01-15", .first_note = "One.", .second_note = "Two."},
                                        {.number = "s2", .title = "(removed)", .first_note = "No longer there."},
                                        {.number = "s3", .title = "Velvet Hour", .link = ""}};
    const char *json = test_run(&(test_shifts){.shifts = shifts, .count = 3});
    CHECK_EQ_STR(test, json,
                 "[{\"id\":\"s1\",\"open\":[{\"id\":\"s1\",\"title\":\"Lantern Night\",\"to\":\"night:2027-01-15\","
                 "\"open_notes\":[{\"text\":\"One.\"},{\"text\":\"Two.\"}]}],\"gone\":[]},"
                 "{\"id\":\"s2\",\"open\":[],\"gone\":[{\"id\":\"s2\",\"gone_notes\":[{\"text\":\"No longer there.\"}]}]},"
                 "{\"id\":\"s3\",\"open\":[],\"gone\":[{\"id\":\"s3\",\"gone_notes\":[]}]}]");
}

static void t_an_event_removed_and_back_again_changes_only_its_own_row(ctest_t *test) {
    test_shift shifts[] = {{.number = "s1", .title = "Lantern Night", .link = "night:2027-01-15"},
                           {.number = "s2", .title = "Velvet Hour", .link = "night:2027-01-16"}};
    const test_shifts asked = {.shifts = shifts, .count = 2};
    CHECK(test, strstr(test_run(&asked), "\"gone\":[{") == NULL);
    shifts[0].link = NULL;
    CHECK(test, strstr(test_run(&asked), "\"open\":[],\"gone\":[{\"id\":\"s1\"") != NULL);
    CHECK(test, strstr(test_json, "night:2027-01-15") == NULL && strstr(test_json, "night:2027-01-16") != NULL);
    shifts[0].link = "night:2027-01-15";
    CHECK(test, strstr(test_run(&asked), "\"gone\":[{") == NULL);
}

static void t_no_shift_gives_no_row_and_the_rest_is_handed_on(ctest_t *test) {
    static const test_shift one = {.number = "s1", .title = "Lantern Night"};
    rows_data data;
    CHECK_EQ_STR(test, test_run(&(test_shifts){0}), "[]");
    (void)test_run(&(test_shifts){.shifts = &one, .count = 1, .rest = 7});
    CHECK(test, rows_data_open(&data, test_joined, test_joined_bytes, &mine_table));
    CHECK_EQ_U64(test, rows_data_rest(&data, (rows_place){.end = data.bytes}, mine_table.shape), 7);
}

CTEST_SUITE("mine", {"the_table_is_sound_and_every_row_has_its_number", t_the_table_is_sound_and_every_row_has_its_number},
            {"a_shift_with_its_event_is_open_and_one_without_is_gone", t_a_shift_with_its_event_is_open_and_one_without_is_gone},
            {"an_event_removed_and_back_again_changes_only_its_own_row", t_an_event_removed_and_back_again_changes_only_its_own_row},
            {"no_shift_gives_no_row_and_the_rest_is_handed_on", t_no_shift_gives_no_row_and_the_rest_is_handed_on})
