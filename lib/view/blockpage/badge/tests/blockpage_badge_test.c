#include "lib/view/blockpage/badge/blockpage_badge.h"

#include "ctest/ctest.h"

static char badge_room[128];

static const char *badge_word(uint32_t badge, bool marked) {
    core_buf_t out;
    if (!core_buf_init(&out, badge_room, sizeof badge_room)) return "no room";
    blockpage_badge_word(&out, 3, badge, marked);
    return core_buf_cstr(&out);
}

static void t_a_part_only_names_the_word(ctest_t *test) {
    core_buf_t out;
    CHECK(test, core_buf_init(&out, badge_room, sizeof badge_room));
    blockpage_badge_part(&out, 12);
    CHECK_EQ_STR(test, core_buf_cstr(&out), ",\"badge\":{\"@path\":\"/_/badge__12\"}");
}

static void t_the_word_has_at_most_two_digits(ctest_t *test) {
    CHECK_EQ_STR(test, badge_word(0, false), "\"badge__3\":\"\",");
    CHECK_EQ_STR(test, badge_word(7, false), "\"badge__3\":\"7\",");
    CHECK_EQ_STR(test, badge_word(99, false), "\"badge__3\":\"99\",");
    CHECK_EQ_STR(test, badge_word(100, false), "\"badge__3\":\"99+\",");
}

static void t_a_mark_stands_behind_the_number(ctest_t *test) {
    CHECK_EQ_STR(test, badge_word(0, true), "\"badge__3\":\"\u2022\",");
    CHECK_EQ_STR(test, badge_word(7, true), "\"badge__3\":\"7 \u2022\",");
}

static void t_a_sum_does_not_begin_again_at_zero(ctest_t *test) {
    CHECK_EQ_U64(test, blockpage_badge_sum(2, 3), 5);
    CHECK_EQ_U64(test, blockpage_badge_sum(UINT32_MAX, 1), UINT32_MAX);
}

CTEST_SUITE("blockpage_badge",
            {"a_part_only_names_the_word", t_a_part_only_names_the_word},
            {"the_word_has_at_most_two_digits", t_the_word_has_at_most_two_digits},
            {"a_mark_stands_behind_the_number", t_a_mark_stands_behind_the_number},
            {"a_sum_does_not_begin_again_at_zero", t_a_sum_does_not_begin_again_at_zero})
