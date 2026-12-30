#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_crowd_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

static const char crowd_many[] = "\"nights\":{\"read\":\"diary.upcoming\"}";
static const char crowd_two[] = "\"nights\":{\"read\":\"diary.upcoming\",\"rows\":2}";
static const char crowd_shown[] = "\"juiShown\":{\"@call\":\"required\",\"args\":{\"value\":{\"@path\":\"title\"}}},";
static const char crowd_says[] =
    "part night: is a row of too many parts. A page shows at least 3 rows of a list (fewer only when \"rows\" of its source says so), and with "
    "them this screen draws more than 240 parts. Take parts out of the row.\n";

static const char *crowd_reasons(const char *source, const char *setting, uint32_t beside) {
    const screendoc_kit_crowded one = {.source = source, .setting = setting, .beside = beside};
    return screendoc_kit_reasons(screendoc_kit_crowd(&one), "today");
}

static void t_a_screen_draws_at_most_240_parts_with_3_rows_of_each_list(ctest_t *test) {
    CHECK_EQ_STR(test, crowd_reasons(crowd_many, "", 1), "");
    CHECK_EQ_STR(test, crowd_reasons(crowd_many, "", 2), crowd_says);
}

static void t_fewer_rows_and_parts_that_may_be_hidden_count_less(ctest_t *test) {
    CHECK_EQ_STR(test, crowd_reasons(crowd_two, "", 20), "");
    CHECK_EQ_STR(test, crowd_reasons(crowd_many, crowd_shown, 20), "");
}

static const char *crowd_filled(const char *second) {
    const char *action = ",\"action\":{\"event\":{\"name\":\"screens.open\",\"context\":{\"screen\":\"week\"}}}},";
    const char *first = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"one\",\"two\"]},"
                                             "{\"id\":\"one\",\"component\":\"Button\",\"variant\":\"primary\",\"child\":\"one_t\"",
                                             action, "{\"id\":\"one_t\",\"component\":\"Text\",\"text\":\"One\"},");
    const char *other = screendoc_kit_joined("{\"id\":\"two\",\"component\":\"Button\",", second, "\"child\":\"two_t\"");
    const char *rest = screendoc_kit_joined(other, action, "{\"id\":\"two_t\",\"component\":\"Text\",\"text\":\"Two\"}");
    return screendoc_kit_reasons(screendoc_kit_small("", screendoc_kit_joined(first, rest, "")), "today");
}

static void t_a_screen_fills_one_button(ctest_t *test) {
    CHECK_EQ_STR(test, crowd_filled(""), "");
    CHECK_EQ_STR(test, crowd_filled("\"variant\":\"borderless\","), "");
    CHECK_EQ_STR(test, crowd_filled("\"variant\":\"primary\","),
                 "part two: is a second \"primary\" button beside \"one\". A screen has at most 1. Give it another variant, or none.\n");
}

CTEST_SUITE("screendoc_crowd", {"a_screen_draws_at_most_240_parts_with_3_rows_of_each_list", t_a_screen_draws_at_most_240_parts_with_3_rows_of_each_list},
            {"fewer_rows_and_parts_that_may_be_hidden_count_less", t_fewer_rows_and_parts_that_may_be_hidden_count_less},
            {"a_screen_fills_one_button", t_a_screen_fills_one_button})
