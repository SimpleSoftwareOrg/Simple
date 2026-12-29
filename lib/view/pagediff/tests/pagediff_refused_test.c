#include "ctest/ctest.h"
#include "lib/view/pagediff/tests/pagediff_kit.h"

static pagediff_room refused_room;
static pagediff_answer refused_answer;
static char refused_text[16384];

static void check_both_refused(ctest_t *test, core_str_t page, const char *expected) {
    CHECK_EQ_STR(test, pagediff_kit_said(page, page), expected);
    CHECK(test, !pagediff_kit_answer()->equal);
    CHECK_EQ_U64(test, pagediff_kit_answer()->counted, 0);
}

static void check_extra_line(ctest_t *test, const char *line, const char *expected) {
    core_str_t agreed = pagediff_kit_page(0, pagediff_kit_parts, pagediff_kit_data);
    core_str_t base = pagediff_kit_page(1, pagediff_kit_parts, pagediff_kit_data);
    core_buf_t out;
    (void)core_buf_init(&out, refused_text, sizeof refused_text);
    core_buf_put_str(&out, base);
    core_buf_put_str(&out, core_str_from_cstr(line));
    core_buf_put_char(&out, '\n');
    CHECK_EQ_STR(test, pagediff_kit_said(agreed, core_buf_str(&out)), expected);
}

static void t_a_page_that_cannot_be_read_is_never_equal(ctest_t *test) {
    static const char head[] = "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"cart\",\"catalogId\":\"c\"}}\n";
    static const char twice[] =
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"cart\",\"catalogId\":\"c\"}}\n"
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"cart\",\"catalogId\":\"c\"}}\n";
    core_str_t base = pagediff_kit_page(0, pagediff_kit_parts, pagediff_kit_data);
    core_buf_t out;
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    check_both_refused(test, core_str_from_cstr(""), "agreed not a page");
    check_both_refused(test, core_str_from_cstr(head), "agreed no root");
    check_both_refused(test, (core_str_t){head, sizeof head - 4}, "agreed not json 1");
    (void)core_buf_init(&out, refused_text, sizeof refused_text);
    core_buf_put_str(&out, base);
    refused_text[core_str_find(base, core_str_from_cstr("\"1.0\",\"updateD")) + 3] = '1';
    check_both_refused(test, core_buf_str(&out), "agreed not a page 3");
    check_both_refused(test, core_str_from_cstr(twice), "agreed not a page 2");
}

static void t_a_page_without_root_is_never_equal(ctest_t *test) {
    core_str_t base = pagediff_kit_page(0, pagediff_kit_parts, pagediff_kit_data);
    core_buf_t out;
    size_t place = core_str_find(base, core_str_from_cstr("\"root\""));
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    (void)core_buf_init(&out, refused_text, sizeof refused_text);
    core_buf_put(&out, base.ptr, place);
    core_buf_put_str(&out, core_str_from_cstr("\"stem\""));
    core_buf_put(&out, base.ptr + place + 6, base.len - place - 6);
    check_both_refused(test, core_buf_str(&out), "agreed no root");
}

static void t_what_the_tree_refuses(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    CHECK_EQ_STR(test, pagediff_kit_changed("\"title\",\"lines\"", "\"title\",\"title\""), "finished two places");
    CHECK_EQ_STR(test, pagediff_kit_changed("\"title\",\"lines\"", "\"title\",\"root\""), "finished two places");
    CHECK_EQ_STR(test, pagediff_kit_changed("\"title\",\"lines\"", "\"title\",\"nobody\""), "finished not a page");
    CHECK_EQ_STR(test, pagediff_kit_changed("\"Divider\"},{\"id\":\"pay\"", "\"Balloon\"},{\"id\":\"pay\""), "finished not known 2");
}

static void t_what_a_line_may_not_be(ctest_t *test) {
    pagediff_kit_loose(NULL);
    pagediff_kit_weights(PAGEDIFF_PROMISE | PAGEDIFF_DETAIL);
    check_extra_line(test, "5", "finished not a page 4");
    check_extra_line(test, "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"cart\"}}", "finished not a page 4");
    check_extra_line(test, "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"other\",\"path\":\"/a\",\"value\":1}}",
                     "finished not a page 4");
    check_extra_line(test, "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"x\",\"value\":1}}",
                     "finished not a page 4");
    check_extra_line(test, "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"/a//b\",\"value\":1}}",
                     "finished not a page 4");
    check_extra_line(test, "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"/a~1b\",\"value\":1}}",
                     "finished not a page 4");
    check_extra_line(test, "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"cart\",\"path\":\"/lines/3\",\"value\":1}}",
                     "finished not a page 4");
    check_extra_line(test,
                     "{\"version\":\"1.0\",\"updateComponents\":{\"surfaceId\":\"cart\",\"components\":"
                     "[{\"id\":\"dup\",\"component\":\"Divider\",\"id\":\"dup\"}]}}",
                     "finished not json 4");
    CHECK_EQ_STR(test, pagediff_kit_changed("\"Cart\"", "{\"@path\":\".\"}"), "finished not a page");
}

static void t_a_wrong_question_is_never_equal(ctest_t *test) {
    core_str_t base = pagediff_kit_page(0, pagediff_kit_parts, pagediff_kit_data);
    static core_str_t loose[PAGEDIFF_LOOSE_MOST + 1];
    pagediff_ask ask = {.agreed = base, .finished = base, .weights = 0};
    CHECK(test, !pagediff_compare(&ask, &refused_room, &refused_answer));
    ask.weights = 4;
    CHECK(test, !pagediff_compare(&ask, &refused_room, &refused_answer));
    ask.weights = PAGEDIFF_PROMISE;
    ask.loose = loose;
    ask.loose_count = PAGEDIFF_LOOSE_MOST + 1;
    CHECK(test, !pagediff_compare(&ask, &refused_room, &refused_answer));
    CHECK(test, !pagediff_compare(NULL, &refused_room, &refused_answer));
}

CTEST_SUITE("pagediff_refused",
            {"a_page_that_cannot_be_read_is_never_equal", t_a_page_that_cannot_be_read_is_never_equal},
            {"a_page_without_root_is_never_equal", t_a_page_without_root_is_never_equal},
            {"what_the_tree_refuses", t_what_the_tree_refuses},
            {"what_a_line_may_not_be", t_what_a_line_may_not_be},
            {"a_wrong_question_is_never_equal", t_a_wrong_question_is_never_equal})
