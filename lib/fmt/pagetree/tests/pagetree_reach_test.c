#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/pagetree/pagetree.h"

static pagetree_reader ptreach_reader;
static pagetree_doc ptreach_doc;
static char ptreach_input[4096];

static pagetree_code ptreach_parse(const char *head, const char *rows, const char *end) {
    size_t used = 0u;
    const char *const parts[] = {"{\"page\":2,\"ask\":7,\"url\":\"https://a.test.example/\",", head, "}\n", rows, end};
    for (size_t index = 0u; index < sizeof parts / sizeof parts[0]; index++) {
        size_t length = strlen(parts[index]);
        memcpy(ptreach_input + used, parts[index], length);
        used += length;
    }
    return pagetree_parse(&ptreach_reader, &ptreach_doc, (core_str_t){ptreach_input, used});
}

static pagetree_code ptreach_at(const char *head) {
    return ptreach_parse(head, "", "{\"end\":0}\n");
}

static pagetree_code ptreach_row(const char *row) {
    return ptreach_parse("\"items\":1,\"at\":[120,28]", row, "{\"end\":1}\n");
}

static pagetree_reach_status ptreach_asks(uint32_t index, uint32_t point_x, uint32_t point_y) {
    return pagetree_reaches(&ptreach_doc, index, point_x, point_y);
}

static const char ptreach_page[] =
    "{\"role\":\"link\",\"name\":\"a\",\"box\":[20,20,200,16],\"hit\":true}\n"
    "{\"role\":\"link\",\"name\":\"b\",\"box\":[20,20,200,16]}\n"
    "{\"role\":\"button\",\"name\":\"c\",\"box\":[21,21,199,15],\"hit\":true}\n"
    "{\"role\":\"other\",\"name\":\"w\",\"box\":[0,0,240,56]}\n"
    "{\"role\":\"link\",\"name\":\"d\",\"box\":[20,100,200,16]}\n";

static void ptreach_test_three_answers(ctest_t *test) {
    CHECK_EQ_I64(test, ptreach_parse("\"items\":5,\"at\":[120,28]", ptreach_page, "{\"end\":5}\n"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_asks(0u, 120u, 28u), PAGETREE_REACH_YES);
    CHECK_EQ_I64(test, ptreach_asks(1u, 120u, 28u), PAGETREE_REACH_COVERED);
    CHECK_EQ_I64(test, ptreach_asks(2u, 120u, 28u), PAGETREE_REACH_YES);
    CHECK_EQ_I64(test, ptreach_asks(3u, 120u, 28u), PAGETREE_REACH_COVERED);
    CHECK_EQ_I64(test, ptreach_asks(4u, 120u, 108u), PAGETREE_REACH_NOT_KNOWN);
    CHECK_EQ_I64(test, ptreach_asks(4u, 120u, 28u), PAGETREE_REACH_NOT_KNOWN);
    CHECK_EQ_I64(test, ptreach_asks(5u, 120u, 28u), PAGETREE_REACH_NOT_KNOWN);
}

static void ptreach_test_one_pixel_beside(ctest_t *test) {
    CHECK_EQ_I64(test, ptreach_parse("\"items\":5,\"at\":[121,28]", ptreach_page, "{\"end\":5}\n"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_asks(0u, 121u, 28u), PAGETREE_REACH_NOT_KNOWN);
    CHECK_EQ_I64(test, ptreach_asks(0u, 120u, 28u), PAGETREE_REACH_NOT_KNOWN);
    CHECK_EQ_I64(test, ptreach_parse("\"items\":5,\"at\":[120,29]", ptreach_page, "{\"end\":5}\n"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_asks(0u, 120u, 29u), PAGETREE_REACH_NOT_KNOWN);
}

static void ptreach_test_only_the_wrapper(ctest_t *test) {
    const char *rows = "{\"role\":\"link\",\"name\":\"a\",\"box\":[20,20,200,16]}\n"
                       "{\"role\":\"other\",\"name\":\"w\",\"box\":[20,20,200,16],\"hit\":true}\n";
    CHECK_EQ_I64(test, ptreach_parse("\"items\":2,\"at\":[120,28]", rows, "{\"end\":2}\n"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_asks(0u, 120u, 28u), PAGETREE_REACH_COVERED);
}

static void ptreach_test_a_button_inside_a_link(ctest_t *test) {
    const char *rows = "{\"role\":\"link\",\"name\":\"a\",\"box\":[20,20,200,16]}\n"
                       "{\"role\":\"button\",\"name\":\"b\",\"box\":[110,20,20,16],\"hit\":true}\n";
    CHECK_EQ_I64(test, ptreach_parse("\"items\":2,\"at\":[120,28]", rows, "{\"end\":2}\n"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_asks(0u, 120u, 28u), PAGETREE_REACH_COVERED);
    CHECK_EQ_I64(test, ptreach_asks(1u, 120u, 28u), PAGETREE_REACH_YES);
}

static void ptreach_test_a_window_of_the_browser(ctest_t *test) {
    const char *rows = "{\"role\":\"link\",\"name\":\"a\",\"box\":[20,20,200,16]}\n"
                       "{\"role\":\"button\",\"name\":\"b\",\"box\":[110,20,20,16]}\n";
    CHECK_EQ_I64(test, ptreach_parse("\"items\":2,\"at\":[120,28]", rows, "{\"end\":2}\n"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_asks(0u, 120u, 28u), PAGETREE_REACH_COVERED);
    CHECK_EQ_I64(test, ptreach_asks(1u, 120u, 28u), PAGETREE_REACH_COVERED);
}

static void ptreach_test_centres(ctest_t *test) {
    CHECK_EQ_I64(test, ptreach_row("{\"role\":\"link\",\"name\":\"a\",\"box\":[113,21,15,15],\"hit\":true}\n"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_asks(0u, 120u, 28u), PAGETREE_REACH_YES);
    CHECK_EQ_I64(test, ptreach_row("{\"role\":\"link\",\"name\":\"a\",\"box\":[-60,-12,361,81],\"hit\":true}\n"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_asks(0u, 120u, 28u), PAGETREE_REACH_YES);
    static const char *const empty[] = {"{\"role\":\"link\",\"name\":\"a\",\"box\":[120,28,0,0],\"hit\":true}\n",
                                        "{\"role\":\"link\",\"name\":\"a\",\"box\":[121,28,-2,1],\"hit\":true}\n",
                                        "{\"role\":\"link\",\"name\":\"a\",\"box\":[120,29,1,-2],\"hit\":true}\n",
                                        "{\"role\":\"link\",\"name\":\"a\",\"box\":[2147483647,28,2147483647,1],\"hit\":true}\n"};
    for (size_t index = 0u; index < sizeof empty / sizeof empty[0]; index++) {
        CHECK_EQ_I64(test, ptreach_row(empty[index]), PAGETREE_OK);
        CHECK_EQ_I64(test, ptreach_asks(0u, 120u, 28u), PAGETREE_REACH_NOT_KNOWN);
    }
}

static void ptreach_test_no_point_is_not_known(ctest_t *test) {
    const char *row = "{\"role\":\"link\",\"name\":\"a\",\"box\":[0,0,1,1]}\n";
    CHECK_EQ_I64(test, ptreach_parse("\"items\":1", row, "{\"end\":1}\n"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_asks(0u, 0u, 0u), PAGETREE_REACH_NOT_KNOWN);
    CHECK_EQ_I64(test, ptreach_parse("\"items\":1,\"at\":[0,0]", row, "{\"end\":1}\n"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_asks(0u, 0u, 0u), PAGETREE_REACH_COVERED);
    CHECK_EQ_I64(test, ptreach_parse("\"items\":1,\"at\":[0,0]", row, ""), PAGETREE_E_MISSING_END);
    CHECK_EQ_I64(test, ptreach_asks(0u, 0u, 0u), PAGETREE_REACH_NOT_KNOWN);
    CHECK_EQ_I64(test, pagetree_reaches(NULL, 0u, 0u, 0u), PAGETREE_REACH_NOT_KNOWN);
}

static void ptreach_test_point_limits(ctest_t *test) {
    CHECK_EQ_I64(test, ptreach_at("\"items\":0,\"at\":[0,0]"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_at("\"at\":[1279,799],\"items\":0"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_at("\"items\":0,\"at\":[1280,0]"), PAGETREE_E_BAD_AT);
    CHECK_EQ_I64(test, ptreach_at("\"items\":0,\"at\":[0,800]"), PAGETREE_E_BAD_AT);
    CHECK_EQ_I64(test, ptreach_at("\"items\":0,\"at\":[4294967296,0]"), PAGETREE_E_BAD_AT);
    CHECK_EQ_I64(test, ptreach_at("\"items\":0,\"at\":[0,0],\"at\":[0,0]"), PAGETREE_E_DUP_MEMBER);
}

static void ptreach_test_point_values(ctest_t *test) {
    static const char *const refused[] = {
        "\"items\":0,\"at\":null", "\"items\":0,\"at\":true", "\"items\":0,\"at\":7", "\"items\":0,\"at\":\"1,2\"",
        "\"items\":0,\"at\":{}", "\"items\":0,\"at\":[]", "\"items\":0,\"at\":[1]", "\"items\":0,\"at\":[1,2,3]",
        "\"items\":0,\"at\":[-1,0]", "\"items\":0,\"at\":[-0,0]", "\"items\":0,\"at\":[1.0,2]",
        "\"items\":0,\"at\":[1,2e0]", "\"items\":0,\"at\":[\"1\",2]", "\"items\":0,\"at\":[1,null]",
        "\"items\":0,\"at\":[[1],2]"};
    for (size_t index = 0u; index < sizeof refused / sizeof refused[0]; index++) {
        CHECK_EQ_I64(test, ptreach_at(refused[index]), PAGETREE_E_BAD_AT);
        CHECK_EQ_I64(test, ptreach_asks(0u, 1u, 2u), PAGETREE_REACH_NOT_KNOWN);
    }
}

static void ptreach_test_point_and_cut(ctest_t *test) {
    CHECK_EQ_I64(test, ptreach_parse("\"items\":0,\"at\":[1,2]", "{\"cut\":true}\n", ""), PAGETREE_E_BAD_AT);
    CHECK_EQ_I64(test, ptreach_parse("\"items\":0", "{\"cut\":true}\n", ""), PAGETREE_E_CUT);
    CHECK_EQ_I64(test, ptreach_parse("\"items\":1", "{\"at\":[1,2]}\n", ""), PAGETREE_E_UNKNOWN_MEMBER);
}

static void ptreach_test_mark_values(ctest_t *test) {
    static const char *const refused[] = {"false", "1", "0", "\"yes\"", "\"true\"", "null", "[true]", "{}"};
    for (size_t index = 0u; index < sizeof refused / sizeof refused[0]; index++) {
        char row[128] = "{\"role\":\"link\",\"name\":\"a\",\"box\":[1,2,3,4],\"hit\":";
        size_t used = strlen(row);
        size_t length = strlen(refused[index]);
        memcpy(row + used, refused[index], length);
        memcpy(row + used + length, "}\n", 3u);
        CHECK_EQ_I64(test, ptreach_row(row), PAGETREE_E_BAD_HIT);
        CHECK_EQ_I64(test, ptreach_asks(0u, 2u, 4u), PAGETREE_REACH_NOT_KNOWN);
    }
}

static void ptreach_test_mark_needs_a_point_and_stands_once(ctest_t *test) {
    const char *row = "{\"role\":\"link\",\"name\":\"a\",\"box\":[1,2,3,4],\"hit\":true}\n";
    CHECK_EQ_I64(test, ptreach_parse("\"items\":1", row, "{\"end\":1}\n"), PAGETREE_E_BAD_HIT);
    CHECK_EQ_I64(test, ptreach_row("{\"role\":\"link\",\"name\":\"a\",\"box\":[1,2,3,4],\"hit\":true,\"hit\":true}\n"),
                 PAGETREE_E_DUP_MEMBER);
    CHECK_EQ_I64(test, ptreach_at("\"items\":0,\"hit\":true"), PAGETREE_E_UNKNOWN_MEMBER);
}

static void ptreach_test_every_role_takes_the_mark(ctest_t *test) {
    CHECK_EQ_I64(test, ptreach_row("{\"role\":\"text\",\"name\":\"a\",\"box\":[20,20,200,16],\"hit\":true}\n"), PAGETREE_OK);
    CHECK_EQ_I64(test, ptreach_asks(0u, 120u, 28u), PAGETREE_REACH_YES);
}

CTEST_SUITE("pagetree_reach",
            {"three_answers", ptreach_test_three_answers},
            {"one_pixel_beside", ptreach_test_one_pixel_beside},
            {"only_the_wrapper", ptreach_test_only_the_wrapper},
            {"a_button_inside_a_link", ptreach_test_a_button_inside_a_link},
            {"a_window_of_the_browser", ptreach_test_a_window_of_the_browser},
            {"centres", ptreach_test_centres},
            {"no_point_is_not_known", ptreach_test_no_point_is_not_known},
            {"point_limits", ptreach_test_point_limits},
            {"point_values", ptreach_test_point_values},
            {"point_and_cut", ptreach_test_point_and_cut},
            {"mark_values", ptreach_test_mark_values},
            {"mark_needs_a_point_and_stands_once", ptreach_test_mark_needs_a_point_and_stands_once},
            {"every_role_takes_the_mark", ptreach_test_every_role_takes_the_mark})
