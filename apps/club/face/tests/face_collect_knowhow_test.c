#include <string.h>

#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/looks.h"
#include "apps/club/face/tests/face_know_stage.h"
#include "ctest/ctest.h"

enum { KNOW_ANSWER_BYTES = 65488, KNOW_ARENA_BYTES = 65536, KNOW_ROWS = 40, KNOW_STATES = 4 };

static face_day_stage *know_stage;
static face_day_scratch know_scratch;
static _Alignas(16) unsigned char know_place[KNOW_ANSWER_BYTES];
static _Alignas(16) unsigned char know_arena[KNOW_ARENA_BYTES];
static face_day_answer know_answer;
static uint32_t know_capacity = KNOW_ANSWER_BYTES;

static const face_look *const know_looks[] = {&club_look_knowhow_list, &club_look_knowhow_get};
static const char *const know_good[] = {"{}", "{\"article\":\"101\"}"};

static bool know_begin(invented_words words) {
    know_stage = face_day_stage_begin();
    know_capacity = KNOW_ANSWER_BYTES;
    return face_know_stage_begin(know_stage, words);
}

static const rows_table *know_table;

static bool know_collect(face_day_ask ask, const char *arguments) {
    face_day_from from = {.context = know_stage, .state = face_day_stage_state, .scratch = &know_scratch};
    core_arena_t arena;
    if (!core_arena_init(&arena, know_arena, sizeof know_arena)) return false;
    if (json_parse(&arena, core_str_from_cstr(arguments), NULL, &ask.arguments, NULL) != JSON_OK) return false;
    know_table = ask.look->thing;
    if (ask.rows == 0) ask.rows = KNOW_ROWS;
    if (ask.person == 0) ask.person = KNOW_STAGE_STAFF;
    know_answer = (face_day_answer){.place = know_place, .capacity = know_capacity};
    return face_collect_day(&from, &ask, &know_answer);
}

static bool know_asked(const face_look *look, const char *arguments) {
    return know_collect((face_day_ask){.look = look}, arguments);
}

static uint32_t know_rows(void) {
    rows_data data;
    rows_place place = {0};
    uint32_t count = 0;
    if (know_answer.bytes == 0) return 0;
    if (!rows_data_open(&data, know_answer.place, know_answer.bytes, know_table)) return UINT32_MAX;
    while (rows_data_next(&data, &place)) count++;
    return count;
}

static void t_both_looks_are_sound_and_quiet(ctest_t *test) {
    CHECK(test, know_begin(INVENTED_SHORT));
    for (uint32_t index = 0; index < 2; index++) {
        CHECK_EQ_U64(test, face_look_check(know_looks[index]), FACE_SOUND);
        CHECK_EQ_U64(test, know_looks[index]->class, FACE_QUIET);
        CHECK(test, know_asked(know_looks[index], know_good[index]) && know_rows() > 0);
        CHECK(test, !know_answer.gone && know_answer.before == 0);
    }
}

static void know_check_rows(ctest_t *test, const char *args, uint32_t want) {
    CHECK(test, know_asked(&club_look_knowhow_list, args));
    CHECK_EQ_U64(test, know_rows(), want);
}

static void t_only_what_is_unread_when_asked(ctest_t *test) {
    CHECK(test, know_begin(INVENTED_SHORT));
    know_check_rows(test, "{}", 3);
    know_check_rows(test, "{\"to_read\":0}", 3);
    know_check_rows(test, "{\"to_read\":1}", 2);
    know_check_rows(test, "{\"to_read\":2}", 1);
    CHECK(test, know_collect((face_day_ask){.look = &club_look_knowhow_list, .rows = 1}, "{}"));
    CHECK_EQ_U64(test, know_rows(), 1);
}

static void t_a_wrong_argument_is_refused(ctest_t *test) {
    static const char *const lists[] = {"{\"to_read\":3}", "{\"to_read\":-1}", "{\"to_read\":\"1\"}", "{\"to_read\":true}"};
    static const char *const articles[] = {"{}", "{\"article\":101}", "{\"article\":null}"};
    CHECK(test, know_begin(INVENTED_SHORT));
    for (size_t index = 0; index < sizeof lists / sizeof lists[0]; index++) CHECK(test, !know_asked(&club_look_knowhow_list, lists[index]));
    for (size_t index = 0; index < sizeof articles / sizeof articles[0]; index++) CHECK(test, !know_asked(&club_look_knowhow_get, articles[index]));
    CHECK(test, know_asked(&club_look_knowhow_get, "{\"article\":\"999\"}") && know_answer.bytes == 0);
    CHECK(test, know_asked(&club_look_knowhow_get, "{\"article\":\"1x\"}") && know_answer.bytes == 0);
}

static void t_an_article_can_be_read_from_a_line_on(ctest_t *test) {
    CHECK(test, know_begin(INVENTED_LONG) && know_asked(&club_look_knowhow_get, "{\"article\":\"105\"}"));
    uint32_t bytes = know_answer.bytes;
    static unsigned char first[KNOW_ANSWER_BYTES];
    memcpy(first, know_place, bytes);
    CHECK(test, know_asked(&club_look_knowhow_get, "{\"article\":\"105.3\"}") && know_rows() == 1);
    CHECK(test, know_answer.bytes != bytes || memcmp(first, know_place, bytes) != 0);
}

static void t_a_list_goes_on_after_an_article(ctest_t *test) {
    face_day_ask ask = {.look = &club_look_knowhow_list, .after = core_str_from_cstr("102")};
    CHECK(test, know_begin(INVENTED_FULL) && know_collect(ask, "{}"));
    CHECK(test, !know_answer.gone && know_answer.before == 40 && know_rows() == 1);
    ask.after = core_str_from_cstr("9999");
    CHECK(test, know_collect(ask, "{}") && know_answer.gone && know_answer.before == 0 && know_rows() == 40);
}

static void t_a_missing_or_strange_state_or_too_little_room_is_no_answer(ctest_t *test) {
    static const char *const names[KNOW_STATES] = {"house.roles", "knowhow.book", "knowhow.text", "knowhow.receipts"};
    for (uint32_t index = 0; index < KNOW_STATES * 2; index++) {
        const face_look *look = know_looks[index % 2];
        CHECK(test, know_begin(INVENTED_SHORT));
        know_stage->without = names[index / 2];
        CHECK(test, !know_asked(look, know_good[index % 2]) && know_answer.bytes == 0);
        know_stage->without = "";
        know_stage->short_by_one = names[index / 2];
        CHECK(test, !know_asked(look, know_good[index % 2]) && know_answer.bytes == 0);
        know_stage->short_by_one = "";
        know_capacity = 16;
        CHECK(test, !know_asked(look, know_good[index % 2]));
    }
}

typedef struct know_line {
    const char *tags;
    const char *other_year;
} know_line;

static void know_check_next_line(ctest_t *test, const rows_data *data, rows_place *place, know_line want) {
    char digits[ROWS_DIGITS_BYTES];
    CHECK(test, rows_data_next(data, place));
    core_str_t tags = rows_data_text(data, *place, core_str_from_cstr("tags"), digits);
    CHECK(test, core_str_eq(tags, core_str_from_cstr(want.tags)));
    core_str_t other = rows_data_text(data, *place, core_str_from_cstr("other_year"), digits);
    CHECK(test, core_str_eq(other, core_str_from_cstr(want.other_year)));
}

static void t_a_day_of_another_year_is_told_by_now_utc(ctest_t *test) {
    rows_data data;
    rows_place place = {0};
    CHECK(test, know_begin(INVENTED_SHORT));
    CHECK(test, face_know_stage_set_time(INVENTED_ART_CLOSING, 1769083200000000));
    CHECK(test, face_know_stage_set_time(INVENTED_ART_BARREL, 1737547200000000));
    face_day_ask ask = {.look = &club_look_knowhow_list, .now_utc = 1798459200};
    CHECK(test, know_collect(ask, "{\"to_read\":1}"));
    CHECK(test, rows_data_open(&data, know_answer.place, know_answer.bytes, club_look_knowhow_list.thing));
    know_check_next_line(test, &data, &place, (know_line){"bar, closing", "0"});
    know_check_next_line(test, &data, &place, (know_line){"bar, cellar", "1"});
}

CTEST_SUITE("face_collect_knowhow", {"both_looks_are_sound_and_quiet", t_both_looks_are_sound_and_quiet},
            {"only_what_is_unread_when_asked", t_only_what_is_unread_when_asked}, {"a_wrong_argument_is_refused", t_a_wrong_argument_is_refused},
            {"an_article_can_be_read_from_a_line_on", t_an_article_can_be_read_from_a_line_on},
            {"a_list_goes_on_after_an_article", t_a_list_goes_on_after_an_article},
            {"a_day_of_another_year_is_told_by_now_utc", t_a_day_of_another_year_is_told_by_now_utc},
            {"a_missing_or_strange_state_or_too_little_room_is_no_answer", t_a_missing_or_strange_state_or_too_little_room_is_no_answer})
