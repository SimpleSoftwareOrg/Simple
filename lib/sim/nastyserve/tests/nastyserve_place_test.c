#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/nastyserve/tests/nastyserve_kit.h"

enum { VALUES = 60 };

static const char TANGLED[] = " { \"a\" : [ 1 , \"x]}\\\"\" , [ ] , { } ] , \"b\" : { \"c\" : -2.5e3 , \"d\" : false } } \n";

static bool passes_over(nastyserve_kind kind, const char *answer) {
    nastykit_got got = nastykit_spoiled(kind, 1, answer);
    return nastykit_body_is(&got, answer) && nastykit_nasty.counts.passed_over == 1 && nastykit_nasty.counts.spoiled == 0;
}

static bool becomes(nastyserve_kind kind, uint32_t value, const char *wanted) {
    nastykit_got got = nastykit_spoiled(kind, value, TANGLED);
    return nastykit_body_is(&got, wanted);
}

static void t_strange_data_stays_valid_json(ctest_t *test) {
    const char *const answers[] = {NASTYKIT_ANSWER, TANGLED, "[[\"\\u0041\",0]]", "{\"only\":[\"one\",2]}"};
    CHECK(test, !nastyserve_keeps_json(NASTYSERVE_CUT));
    CHECK(test, !nastyserve_keeps_json(NASTYSERVE_GOOD));
    CHECK(test, !nastyserve_keeps_json(NASTYSERVE_MESSAGE_LATE));
    for (nastyserve_kind kind = NASTYSERVE_EMPTY_LIST; kind <= NASTYSERVE_FOREIGN_LETTERS; kind++) {
        CHECK(test, nastyserve_keeps_json(kind));
        for (uint32_t index = 0; index < VALUES * 4u; index++) {
            nastykit_got got = nastykit_spoiled(kind, index / 4u, answers[index % 4u]);
            CHECK(test, got.outcome == HTTPS_ANSWERED && nastykit_is_json(got.body));
        }
    }
}

static void t_fields_are_removed_with_their_comma(ctest_t *test) {
    CHECK(test, becomes(NASTYSERVE_MISSING_FIELD, 1, " {  \"b\" : { \"c\" : -2.5e3 , \"d\" : false } } \n"));
    CHECK(test, becomes(NASTYSERVE_MISSING_FIELD, 2, " { \"a\" : [ 1 , \"x]}\\\"\" , [ ] , { } ]  } \n"));
    CHECK(test, becomes(NASTYSERVE_MISSING_FIELD, 3,
                        " { \"a\" : [ 1 , \"x]}\\\"\" , [ ] , { } ] , \"b\" : {  \"d\" : false } } \n"));
    CHECK(test, becomes(NASTYSERVE_MISSING_FIELD, 4,
                        " { \"a\" : [ 1 , \"x]}\\\"\" , [ ] , { } ] , \"b\" : { \"c\" : -2.5e3  } } \n"));
}

static void t_the_whole_value_is_replaced(ctest_t *test) {
    CHECK(test, becomes(NASTYSERVE_EMPTY_LIST, 1, " { \"a\" : [] , \"b\" : { \"c\" : -2.5e3 , \"d\" : false } } \n"));
    CHECK(test, becomes(NASTYSERVE_OTHER_TYPE, 1, " { \"a\" : null , \"b\" : { \"c\" : -2.5e3 , \"d\" : false } } \n"));
    CHECK(test, becomes(NASTYSERVE_OTHER_TYPE, 2, " { \"a\" : [ 1 , \"x]}\\\"\" , [ ] , { } ] , \"b\" : null } \n"));
    CHECK(test, becomes(NASTYSERVE_OTHER_TYPE, 8, " { \"a\" : [ 1 , \"x]}\\\"\" , [ ] , { } ] , \"b\" : "
                                                  "{ \"c\" : -2.5e3 , \"d\" : 7 } } \n"));
    CHECK(test, becomes(NASTYSERVE_EDGE_NUMBER, 2, " { \"a\" : [ 1 , \"x]}\\\"\" , [ ] , { } ] , \"b\" : "
                                                   "{ \"c\" : 2147483647 , \"d\" : false } } \n"));
}

static bool type_of_price(uint32_t variant, const char *wanted) {
    nastykit_got got = nastykit_spoiled(NASTYSERVE_OTHER_TYPE, variant, "{\"price\":{}}");
    return nastykit_body_is(&got, wanted);
}

static void t_every_other_type_comes_and_never_its_own(ctest_t *test) {
    nastykit_got got;
    CHECK(test, type_of_price(1, "{\"price\":null}"));
    CHECK(test, type_of_price(2, "{\"price\":true}"));
    CHECK(test, type_of_price(3, "{\"price\":7}"));
    CHECK(test, type_of_price(4, "{\"price\":\"7\"}"));
    CHECK(test, type_of_price(5, "{\"price\":[]}"));
    CHECK(test, type_of_price(6, "{\"price\":null}"));
    got = nastykit_spoiled(NASTYSERVE_OTHER_TYPE, 1, "{\"price\":null}");
    CHECK(test, nastykit_body_is(&got, "{\"price\":true}"));
}

static bool same_answer(nastyserve_kind kind, const char *answer, uint32_t left, uint32_t right) {
    static char kept[NASTYSERVE_NAME_BYTES];
    nastykit_got got = nastykit_spoiled(kind, left, answer);
    const size_t len = got.body.len;
    if (len > sizeof kept) return false;
    memcpy(kept, got.body.ptr, len);
    got = nastykit_spoiled(kind, right, answer);
    return core_str_eq(got.body, (core_str_t){.ptr = kept, .len = len});
}

static uint32_t variants_of(nastyserve_kind kind, const char *answer) {
    uint32_t count = 1;
    while (count < VALUES && !same_answer(kind, answer, 1, count + 1u)) count++;
    for (uint32_t left = 2; left < count; left++) {
        for (uint32_t right = left + 1u; right <= count; right++) {
            if (same_answer(kind, answer, left, right)) return 0;
        }
    }
    return count;
}

static void t_every_variant_comes_before_one_comes_again(ctest_t *test) {
    CHECK_EQ_U64(test, variants_of(NASTYSERVE_EDGE_NUMBER, "{\"price\":5}"), 7);
    CHECK_EQ_U64(test, variants_of(NASTYSERVE_FOREIGN_LETTERS, "{\"name\":\"tea\"}"), 4);
    CHECK_EQ_U64(test, variants_of(NASTYSERVE_OTHER_TYPE, "[{\"a\":1},{\"b\":true}]"), 10);
}

static void t_an_answer_without_such_a_place_stays_good(ctest_t *test) {
    CHECK(test, passes_over(NASTYSERVE_EMPTY_LIST, "{\"items\":[]}"));
    CHECK(test, passes_over(NASTYSERVE_MISSING_FIELD, "[1]"));
    CHECK(test, passes_over(NASTYSERVE_OTHER_TYPE, "[1]"));
    CHECK(test, passes_over(NASTYSERVE_EDGE_NUMBER, "{\"a\":\"1\"}"));
    CHECK(test, passes_over(NASTYSERVE_LONG_TEXT, "{\"a\":1}"));
    CHECK(test, passes_over(NASTYSERVE_CUT, " \n"));
    CHECK(test, passes_over(NASTYSERVE_CUT, ""));
}

static void t_an_answer_that_is_no_json_is_only_cut(ctest_t *test) {
    nastykit_got got = nastykit_spoiled(NASTYSERVE_CUT, 5, "<p>\"a\"</p>");
    CHECK(test, nastykit_body_is(&got, "<p>\""));
    CHECK(test, passes_over(NASTYSERVE_LONG_TEXT, "[\"a\",]"));
    CHECK(test, passes_over(NASTYSERVE_LONG_TEXT, "[\"a\"] x"));
}

static void t_a_cut_answer_always_loses_a_sign_of_its_text(ctest_t *test) {
    nastykit_got got = nastykit_spoiled(NASTYSERVE_CUT, 7, "[1,2] \n");
    CHECK(test, nastykit_body_is(&got, "["));
    got = nastykit_spoiled(NASTYSERVE_CUT, 5, "[1,2] \n");
    CHECK(test, nastykit_body_is(&got, "[1,2"));
    got = nastykit_spoiled(NASTYSERVE_CUT, 1, "[1,2] \n");
    CHECK(test, nastykit_body_is(&got, ""));
}

static nastykit_got long_text_in(size_t capacity) {
    static const nastyserve_order order = {.host = NASTYKIT_SHOP, .kind = NASTYSERVE_LONG_TEXT, .number = 1};
    (void)nastykit_open(&order, 1);
    nastykit_shop.answer = core_str_from_cstr("[\"abc\",1]");
    return nastykit_send(&(nastykit_ask){.method = "POST", .host = NASTYKIT_SHOP, .path = "/orders", .body = "{}",
                                         .capacity = capacity});
}

static void t_strange_data_fits_into_the_room_or_does_not_come(ctest_t *test) {
    const size_t bytes = strlen("[\"\",1]") + NASTYSERVE_LETTERS;
    nastykit_got got = long_text_in(bytes);
    CHECK_EQ_U64(test, got.body.len, bytes);
    CHECK(test, core_str_starts_with(got.body, core_str_from_cstr("[\"xx")));
    CHECK(test, nastykit_is_json(got.body));
    CHECK_EQ_U64(test, nastykit_nasty.counts.spoiled, 1);
    got = long_text_in(bytes - 1u);
    CHECK(test, nastykit_body_is(&got, "[\"abc\",1]"));
    CHECK_EQ_U64(test, nastykit_nasty.counts.passed_over, 1);
    CHECK(test, nastyserve_log_at(&nastykit_nasty, 0) == NULL);
}

CTEST_SUITE("nastyserve_place", {"strange_data_stays_valid_json", t_strange_data_stays_valid_json},
            {"fields_are_removed_with_their_comma", t_fields_are_removed_with_their_comma},
            {"the_whole_value_is_replaced", t_the_whole_value_is_replaced},
            {"every_other_type_comes_and_never_its_own", t_every_other_type_comes_and_never_its_own},
            {"every_variant_comes_before_one_comes_again", t_every_variant_comes_before_one_comes_again},
            {"an_answer_without_such_a_place_stays_good", t_an_answer_without_such_a_place_stays_good},
            {"an_answer_that_is_no_json_is_only_cut", t_an_answer_that_is_no_json_is_only_cut},
            {"a_cut_answer_always_loses_a_sign_of_its_text", t_a_cut_answer_always_loses_a_sign_of_its_text},
            {"strange_data_fits_into_the_room_or_does_not_come", t_strange_data_fits_into_the_room_or_does_not_come})
