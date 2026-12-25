#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "apps/club/face/tests/invented/invented.h"
#include "ctest/ctest.h"

enum { ROOM = 512 };

static char g_room[ROOM];
static core_buf_t g_buffer;

static core_buf_t *fresh(size_t capacity) {
    if (!core_buf_init(&g_buffer, g_room, capacity)) {
        return NULL;
    }
    return &g_buffer;
}

static bool whole_utf8(core_str_t text) {
    size_t index = 0;
    while (index < text.len) {
        unsigned char lead = (unsigned char)text.ptr[index];
        size_t follow = lead >= 0xF0 ? 3 : lead >= 0xE0 ? 2 : lead >= 0xC0 ? 1 : 0;
        index += follow + 1;
    }
    return index == text.len;
}

static void t_short_long_and_empty_names_have_these_sizes(ctest_t *test) {
    CHECK_EQ_I64(test, invented_name(INVENTED_SHORT).len, 13);
    CHECK_EQ_I64(test, invented_name(INVENTED_LONG).len, 80);
    CHECK_EQ_I64(test, invented_name(INVENTED_FULL).len, 80);
    CHECK_EQ_I64(test, invented_name(INVENTED_EMPTY).len, 0);
    CHECK_EQ_I64(test, invented_word(INVENTED_LONG).len, 78);
    CHECK_EQ_I64(test, invented_word(INVENTED_EMPTY).len, 0);
    CHECK(test, core_str_find(invented_word(INVENTED_LONG), core_str_from_cstr(" ")) == CORE_NPOS);
    CHECK(test, core_str_eq(invented_name(INVENTED_HOSTILE), core_str_from_cstr("# Cancelled")));
}

static void t_a_long_sentence_fills_the_bytes_without_cutting_a_letter(ctest_t *test) {
    core_str_t even = invented_sentence(INVENTED_LONG, 200, fresh(ROOM));
    CHECK(test, even.len >= 199 && even.len <= 200);
    CHECK(test, whole_utf8(even));
    core_str_t one = invented_sentence(INVENTED_LONG, 1, fresh(ROOM));
    CHECK_EQ_I64(test, one.len, 0);
    CHECK_EQ_I64(test, invented_sentence(INVENTED_LONG, 2, fresh(ROOM)).len, 2);
    CHECK_EQ_I64(test, invented_sentence(INVENTED_SHORT, 5, fresh(ROOM)).len, 5);
    CHECK_EQ_I64(test, invented_sentence(INVENTED_EMPTY, 200, fresh(ROOM)).len, 0);
}

static void t_a_room_too_small_gives_nothing(ctest_t *test) {
    CHECK_EQ_I64(test, invented_sentence(INVENTED_LONG, 200, fresh(16)).len, 0);
    CHECK_EQ_I64(test, invented_hostile(1, 200, fresh(8)).len, 0);
}

static void t_there_are_twenty_hostile_texts(ctest_t *test) {
    for (uint32_t number = 1; number <= 20; number++) {
        CHECK(test, invented_hostile(number, 200, fresh(ROOM)).len > 0);
    }
    CHECK_EQ_I64(test, invented_hostile(0, 200, fresh(ROOM)).len, 0);
    CHECK_EQ_I64(test, invented_hostile(21, 200, fresh(ROOM)).len, 0);
}

static void t_the_longest_text_and_the_marks_stop_at_the_bytes_of_the_field(ctest_t *test) {
    CHECK_EQ_I64(test, invented_hostile(11, 200, fresh(ROOM)).len, 157);
    CHECK_EQ_I64(test, invented_hostile(11, 100, fresh(ROOM)).len, 99);
    CHECK_EQ_I64(test, invented_hostile(12, 200, fresh(ROOM)).len, 200);
    CHECK_EQ_I64(test, invented_hostile(12, 201, fresh(ROOM)).len, 200);
    CHECK_EQ_I64(test, invented_hostile(13, 200, fresh(ROOM)).len, 81);
    CHECK_EQ_I64(test, invented_hostile(13, 4, fresh(ROOM)).len, 3);
}

static void t_the_broken_bytes_stay_as_they_are(ctest_t *test) {
    core_str_t broken = invented_hostile(15, 200, fresh(ROOM));
    CHECK_EQ_I64(test, broken.len, 4);
    CHECK(test, memcmp(broken.ptr, "\xC3\x28\x00\x1B", 4) == 0);
}

static void t_a_day_is_counted_from_the_night_of_the_moment(ctest_t *test) {
    CHECK(test, core_str_eq(invented_day(INVENTED_NOW_S, 0, fresh(ROOM)), core_str_from_cstr("2027-01-15")));
    CHECK(test, core_str_eq(invented_day(INVENTED_NOW_S, -1, fresh(ROOM)), core_str_from_cstr("2027-01-14")));
    CHECK(test, core_str_eq(invented_day(INVENTED_NOW_S, 9, fresh(ROOM)), core_str_from_cstr("2027-01-24")));
    CHECK_EQ_I64(test, invented_day(INVENTED_NOW_S, 400, fresh(ROOM)).len, 10);
    CHECK_EQ_I64(test, invented_day(INVENTED_NOW_S, 401, fresh(ROOM)).len, 0);
    CHECK_EQ_I64(test, invented_day(INVENTED_NOW_S, -401, fresh(ROOM)).len, 0);
}

CTEST_SUITE("invented_words",
            {"short_long_and_empty_names_have_these_sizes", t_short_long_and_empty_names_have_these_sizes},
            {"a_long_sentence_fills_the_bytes_without_cutting_a_letter",
             t_a_long_sentence_fills_the_bytes_without_cutting_a_letter},
            {"a_room_too_small_gives_nothing", t_a_room_too_small_gives_nothing},
            {"there_are_twenty_hostile_texts", t_there_are_twenty_hostile_texts},
            {"the_longest_text_and_the_marks_stop_at_the_bytes_of_the_field",
             t_the_longest_text_and_the_marks_stop_at_the_bytes_of_the_field},
            {"the_broken_bytes_stay_as_they_are", t_the_broken_bytes_stay_as_they_are},
            {"a_day_is_counted_from_the_night_of_the_moment", t_a_day_is_counted_from_the_night_of_the_moment})
