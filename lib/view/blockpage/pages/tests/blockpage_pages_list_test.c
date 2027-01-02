#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/pages/blockpage_pages.h"

enum { PAGES_TEST_OUT = 4096, PAGES_TEST_WORDS = 1024 };

static char pages_test_out[PAGES_TEST_OUT];
static char pages_test_words[PAGES_TEST_WORDS];

static const char *blockpage_pages_list_head(uint32_t count) {
    core_buf_t out;
    if (!core_buf_init(&out, pages_test_out, sizeof pages_test_out - 1u)) return "";
    blockpage_pages_head(&out, count);
    pages_test_out[core_buf_len(&out)] = '\0';
    return pages_test_out;
}

static const char *blockpage_pages_list_row(uint32_t index, const blockpage_pages_item *item) {
    core_buf_t out;
    core_buf_t words;
    if (!core_buf_init(&out, pages_test_out, sizeof pages_test_out - 1u)) return "";
    if (!core_buf_init(&words, pages_test_words, sizeof pages_test_words - 1u)) return "";
    blockpage_pages_row(&out, &words, index, item);
    pages_test_out[core_buf_len(&out)] = '\0';
    return pages_test_out;
}

static void t_blockpage_pages_head_wraps_card_and_caps_at_fifteen(ctest_t *test) {
    CHECK_EQ_STR(test, blockpage_pages_list_head(0), "");
    const char *two = blockpage_pages_list_head(2);
    CHECK(test, strstr(two, "\"id\":\"_pages\",\"component\":\"Card\",\"child\":\"_pages__in\"") != NULL);
    CHECK(test, strstr(two, "\"id\":\"_pages__in\",\"component\":\"Column\",\"juiRows\":true,\"children\":[\"_page__0\",\"_page__1\"]") != NULL);
    const char *sixteen = blockpage_pages_list_head(16);
    CHECK(test, strstr(sixteen, "\"_page__14\"") != NULL && strstr(sixteen, "\"_page__15\"") == NULL);
}

static void t_blockpage_pages_row_with_and_without_line(ctest_t *test) {
    blockpage_pages_item item = {.address = core_str_from_cstr("/knowhow"),
                                 .title = core_str_from_cstr("Know-how"),
                                 .says = core_str_from_cstr("How we run the bar and the door"),
                                 .show_says = true};
    const char *with_line = blockpage_pages_list_row(0, &item);
    CHECK(test, strstr(with_line, "\"@accessibility\":{\"label\":\"Know-how, How we run the bar and the door\"}") != NULL);
    CHECK(test, strstr(with_line, "\"id\":\"_page__0__s\",\"component\":\"Text\",\"variant\":\"caption\",\"juiTone\":\"quiet\",\"juiVerbatim\":true") != NULL);
    CHECK(test, strstr(with_line, "\"id\":\"_page__0__go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"") != NULL);
    item.show_says = false;
    const char *dropped = blockpage_pages_list_row(0, &item);
    CHECK(test, strstr(dropped, "_page__0__s") == NULL && strstr(dropped, "@accessibility") == NULL);
    CHECK(test, strstr(dropped, "\"id\":\"_page__0__go\",\"component\":\"Icon\",\"name\":\"arrowForward\",\"juiTone\":\"quiet\"") != NULL);
    item.show_says = true;
    item.says = core_str_from_cstr("\n\u200b");
    const char *hidden = blockpage_pages_list_row(1, &item);
    CHECK(test, strstr(hidden, "_page__1__s") == NULL && strstr(hidden, "@accessibility") == NULL);
}

static void t_a_number_stands_before_the_arrow(ctest_t *test) {
    blockpage_pages_item item = {.address = core_str_from_cstr("/knowhow"),
                                 .title = core_str_from_cstr("Know-how"),
                                 .says = core_str_from_cstr("How we run the bar"),
                                 .badge = 2,
                                 .show_says = true};
    const char *row = blockpage_pages_list_row(0, &item);
    CHECK(test, strstr(row, "\"children\":[\"_page__0__text\",\"_page__0__n\",\"_page__0__go\"]") != NULL);
    CHECK(test, strstr(row, "\"id\":\"_page__0__n\",\"component\":\"Text\",\"juiTone\":\"warning\",\"text\":\"2\"}") != NULL);
    CHECK(test, strstr(row, "\"label\":\"Know-how, How we run the bar, 2\"") != NULL);
    item.show_says = false;
    row = blockpage_pages_list_row(0, &item);
    CHECK(test, strstr(row, "\"children\":[\"_page__0__t\",\"_page__0__n\",\"_page__0__go\"]") != NULL);
    item.badge = 0;
    CHECK(test, strstr(blockpage_pages_list_row(0, &item), "_page__0__n") == NULL);
}

static void t_blockpage_pages_row_cleans_and_limits_long_line(ctest_t *test) {
    static char long_says[162];
    memset(long_says, 'x', 161);
    blockpage_pages_item item = {.address = core_str_from_cstr("/x"),
                                 .title = core_str_from_cstr("Title"),
                                 .says = {.ptr = long_says, .len = 161},
                                 .show_says = true};
    const char *cut = blockpage_pages_list_row(0, &item);
    CHECK(test, strstr(cut, "\xe2\x80\xa6") != NULL);
    item.says = core_str_from_cstr("Line\n[go](/bar) \"q\"");
    const char *clean = blockpage_pages_list_row(0, &item);
    CHECK(test, strstr(clean, "\"text\":\"Line [go](/bar) \\\"q\\\"\"") != NULL);
}

CTEST_SUITE("blockpage_pages_list",
            {"head_wraps_card_and_caps_at_fifteen", t_blockpage_pages_head_wraps_card_and_caps_at_fifteen},
            {"row_with_and_without_line", t_blockpage_pages_row_with_and_without_line},
            {"a_number_stands_before_the_arrow", t_a_number_stands_before_the_arrow},
            {"row_cleans_and_limits_long_line", t_blockpage_pages_row_cleans_and_limits_long_line})
