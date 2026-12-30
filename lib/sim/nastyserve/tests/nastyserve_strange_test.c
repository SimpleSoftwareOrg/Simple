#include "ctest/ctest.h"
#include "lib/sim/nastyserve/tests/nastyserve_toy.h"

static bool told_is(const nastytoy_answer *answer, const char *text) {
    if (answer->fixed.outcome != HTTPS_ANSWERED || answer->fixed.status != 200) return false;
    return core_str_eq(answer->body, core_str_from_cstr(text));
}

static void t_the_answer_is_cut_short(ctest_t *test) {
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_CUT, 11, &answer));
    CHECK(test, told_is(&answer, "{\"order\":\""));
    CHECK_EQ_U64(test, nastykit_shop.done, 1);
}

static void t_a_list_is_empty(ctest_t *test) {
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_EMPTY_LIST, 1, &answer));
    CHECK(test, told_is(&answer, "{\"order\":\"tea-1\",\"price\":1200,\"items\":[],\"state\":\"paid\"}"));
}

static void t_a_field_is_missing(ctest_t *test) {
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_MISSING_FIELD, 1, &answer));
    CHECK(test, told_is(&answer, "{\"price\":1200,\"items\":[\"tea\",\"cake\"],\"state\":\"paid\"}"));
    CHECK(test, nastytoy_one(NASTYSERVE_MISSING_FIELD, 4, &answer));
    CHECK(test, told_is(&answer, "{\"order\":\"tea-1\",\"price\":1200,\"items\":[\"tea\",\"cake\"]}"));
}

static void t_a_field_has_another_type(ctest_t *test) {
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_OTHER_TYPE, 10, &answer));
    CHECK(test, told_is(&answer, "{\"order\":\"tea-1\",\"price\":\"7\",\"items\":[\"tea\",\"cake\"],\"state\":\"paid\"}"));
    CHECK(test, nastytoy_one(NASTYSERVE_OTHER_TYPE, 3, &answer));
    CHECK(test, told_is(&answer, "{\"order\":\"tea-1\",\"price\":1200,\"items\":null,\"state\":\"paid\"}"));
}

static void t_a_text_has_ten_thousand_letters(ctest_t *test) {
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_LONG_TEXT, 1, &answer));
    CHECK_EQ_U64(test, answer.body.len, nastykit_shop.answer.len - sizeof "tea-1" + 1u + 10000u);
    CHECK_EQ_U64(test, core_str_find(answer.body, core_str_from_cstr("\",\"price\":1200,")), 10 + 10000);
    CHECK(test, nastykit_is_json(answer.body));
}

static void t_a_number_is_at_the_edge_of_its_type(ctest_t *test) {
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_EDGE_NUMBER, 5, &answer));
    CHECK(test, told_is(&answer, "{\"order\":\"tea-1\",\"price\":-9223372036854775808,\"items\":[\"tea\",\"cake\"],"
                                 "\"state\":\"paid\"}"));
}

static void t_a_text_has_foreign_letters(ctest_t *test) {
    nastytoy_answer answer;
    CHECK(test, nastytoy_one(NASTYSERVE_FOREIGN_LETTERS, 12, &answer));
    CHECK(test, told_is(&answer, "{\"order\":\"tea-1\",\"price\":1200,\"items\":[\"tea\",\"cake\"],"
                                 "\"state\":\"\u6f22\u5b57\u304b\u306a\ud55c\uae00\"}"));
}

static void t_the_app_stores_what_it_made_of_it(ctest_t *test) {
    const nastyserve_order orders[] = {
        {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_MISSING_FIELD, .number = 2, .value = 4},
        {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_LOST, .number = 3}};
    const nastytoy_plan plan = {.host = NASTYKIT_SHOP, .path = "/orders", .orders = 4};
    nastyserve_config config = nastykit_config(orders, 2);
    CHECK(test, nastytoy_open(&plan, &config));
    CHECK(test, nastytoy_run());
    CHECK_EQ_U64(test, nastytoy_book_of()->paid, 2);
    CHECK_EQ_U64(test, nastytoy_book_of()->failed, 1);
    CHECK_EQ_U64(test, nastytoy_book_of()->timed_out, 1);
}

CTEST_SUITE("nastyserve_strange", {"the_answer_is_cut_short", t_the_answer_is_cut_short},
            {"a_list_is_empty", t_a_list_is_empty}, {"a_field_is_missing", t_a_field_is_missing},
            {"a_field_has_another_type", t_a_field_has_another_type},
            {"a_text_has_ten_thousand_letters", t_a_text_has_ten_thousand_letters},
            {"a_number_is_at_the_edge_of_its_type", t_a_number_is_at_the_edge_of_its_type},
            {"a_text_has_foreign_letters", t_a_text_has_foreign_letters},
            {"the_app_stores_what_it_made_of_it", t_the_app_stores_what_it_made_of_it})
