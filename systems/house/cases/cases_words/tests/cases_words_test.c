#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "systems/house/cases/cases_words/cases_words.h"

enum { ARENA_BYTES = 65536, TEXT_BYTES = 1024, DAY_2026_12_14 = 20801 };

static _Alignas(16) unsigned char arena_room[ARENA_BYTES];
static char text_room[TEXT_BYTES];
static core_arena_t arena;
static core_buf_t text;
static args_reader reader;
static const char *const levels[] = {"view", "contribute"};

static bool opened(const char *arguments) {
    return core_arena_init(&arena, arena_room, sizeof arena_room) && core_buf_init(&text, text_room, sizeof text_room) &&
           args_open(&reader, &arena, core_str_from_cstr(arguments), &text);
}

static const char *said(void) {
    return core_buf_cstr(&text);
}

static void t_texts_hold_utf8_and_only_long_texts_hold_line_breaks(ctest_t *test) {
    CHECK(test, cases_words_text_holds(core_str_from_cstr("guest-a, Caf\xc3\xa9"), false));
    CHECK(test, !cases_words_text_holds(core_str_from_cstr("two\nlines"), false));
    CHECK(test, cases_words_text_holds(core_str_from_cstr("two\nlines"), true));
    CHECK(test, !cases_words_text_holds(core_str_from_cstr("bell\x07"), true));
    CHECK(test, !cases_words_text_holds(core_str_from_cstr("cut \xc3"), true));
    CHECK(test, cases_words_text_holds((core_str_t){NULL, 0}, false));
}

static void t_an_empty_text_is_given_and_an_absent_one_is_not(ctest_t *test) {
    cases_words_text_rule rule = {.name = "what", .wrong = "what must be at most 4 bytes", .most = 4};
    core_str_t what = {0};
    CHECK(test, opened("{\"what\":\"\"}"));
    what = cases_words_text(&reader, &rule);
    CHECK(test, what.ptr != NULL && what.len == 0u);
    CHECK(test, opened("{}"));
    CHECK(test, cases_words_text(&reader, &rule).ptr == NULL && !args_failing(&reader));
}

static void t_days_and_years_follow_the_venue_clock(ctest_t *test) {
    CHECK_EQ_I64(test, cases_words_today((int64_t)1797199199 * 1000000), DAY_2026_12_14 - 1);
    CHECK_EQ_I64(test, cases_words_today((int64_t)1797199200 * 1000000), DAY_2026_12_14);
    CHECK_EQ_U64(test, cases_words_year(DAY_2026_12_14), 2026);
}

static void t_the_club_night_runs_from_noon_to_noon(ctest_t *test) {
    CHECK_EQ_I64(test, cases_words_tonight((int64_t)1797199200 * 1000000), DAY_2026_12_14 - 1);
    CHECK_EQ_I64(test, cases_words_tonight((int64_t)1797242399 * 1000000), DAY_2026_12_14 - 1);
    CHECK_EQ_I64(test, cases_words_tonight((int64_t)1797242400 * 1000000), DAY_2026_12_14);
}

static void t_ids_and_days_are_read_with_their_limits(ctest_t *test) {
    int32_t day = 0;
    CHECK(test, opened("{\"case\":7,\"due\":\"2026-12-14\",\"offset\":1025}"));
    CHECK_EQ_U64(test, cases_words_id(&reader, "case", true), 7);
    CHECK_EQ_I64(test, cases_words_day(&reader, "due", &day), ARGS_GIVEN);
    CHECK_EQ_I64(test, day, DAY_2026_12_14);
    CHECK_EQ_U64(test, cases_words_id(&reader, "profile", false), 0);
    CHECK(test, !args_failing(&reader));
    CHECK_EQ_U64(test, cases_words_offset(&reader), 0);
    CHECK_EQ_STR(test, said(), "offset must be a number from 0 to 1024");
}

static void t_a_day_outside_the_century_is_refused(ctest_t *test) {
    int32_t day = 0;
    CHECK(test, opened("{\"due\":\"1999-12-31\"}"));
    CHECK_EQ_I64(test, cases_words_day(&reader, "due", &day), ARGS_FAILED);
    CHECK_EQ_STR(test, said(), "due must be a day from 2000-01-01 to 2099-12-31 written YYYY-MM-DD");
}

static void t_choices_texts_and_flags_are_read_by_name(ctest_t *test) {
    cases_words_choice choice = {.name = "level", .words = levels, .wrong = "level must be view or contribute", .count = 2, .first = 1};
    cases_words_text_rule rule = {.name = "what", .wrong = "what must be 1 to 4 bytes", .least = 1, .most = 4};
    core_str_t what = {0};
    CHECK(test, opened("{\"level\":\"contribute\",\"what\":\"Ring\",\"done\":true}"));
    CHECK_EQ_U64(test, cases_words_pick(&reader, &choice), 2);
    what = cases_words_text(&reader, &rule);
    CHECK(test, what.len == 4u && memcmp(what.ptr, "Ring", 4) == 0);
    CHECK(test, cases_words_flag(&reader, "done", false) && cases_words_flag(&reader, "related", true));
    CHECK(test, !cases_words_flag(&reader, "related", false) && !args_failing(&reader));
}

static void t_a_long_text_and_a_wrong_choice_are_refused(ctest_t *test) {
    cases_words_choice choice = {.name = "level", .words = levels, .wrong = "level must be view or contribute", .count = 2, .first = 1};
    cases_words_text_rule rule = {.name = "what", .wrong = "what must be 1 to 4 bytes", .least = 1, .most = 4};
    CHECK(test, opened("{\"level\":\"boss\",\"what\":\"Ring twice\"}"));
    CHECK_EQ_U64(test, cases_words_pick(&reader, &choice), 0);
    CHECK(test, cases_words_text(&reader, &rule).ptr == NULL && args_failing(&reader));
    CHECK(test, strstr(said(), "level must be view or contribute") != NULL);
    CHECK(test, opened("{\"what\":\"Ring twice\"}"));
    CHECK(test, cases_words_text(&reader, &rule).ptr == NULL);
    CHECK_EQ_STR(test, said(), "what must be 1 to 4 bytes");
}

static void t_a_flag_that_is_no_flag_is_refused_by_its_name(ctest_t *test) {
    CHECK(test, opened("{\"done\":5}"));
    CHECK(test, cases_words_flag(&reader, "done", true) && args_failing(&reader));
    CHECK_EQ_STR(test, said(), "done must be true or false");
    CHECK(test, opened("{\"related\":5}"));
    CHECK(test, !cases_words_flag(&reader, "related", false) && args_failing(&reader));
    CHECK_EQ_STR(test, said(), "related must be true or false");
}

CTEST_SUITE("cases_words", {"texts_hold_utf8_and_only_long_texts_hold_line_breaks", t_texts_hold_utf8_and_only_long_texts_hold_line_breaks},
            {"an_empty_text_is_given_and_an_absent_one_is_not", t_an_empty_text_is_given_and_an_absent_one_is_not},
            {"days_and_years_follow_the_venue_clock", t_days_and_years_follow_the_venue_clock},
            {"the_club_night_runs_from_noon_to_noon", t_the_club_night_runs_from_noon_to_noon},
            {"ids_and_days_are_read_with_their_limits", t_ids_and_days_are_read_with_their_limits},
            {"a_day_outside_the_century_is_refused", t_a_day_outside_the_century_is_refused},
            {"choices_texts_and_flags_are_read_by_name", t_choices_texts_and_flags_are_read_by_name},
            {"a_long_text_and_a_wrong_choice_are_refused", t_a_long_text_and_a_wrong_choice_are_refused},
            {"a_flag_that_is_no_flag_is_refused_by_its_name", t_a_flag_that_is_no_flag_is_refused_by_its_name})
