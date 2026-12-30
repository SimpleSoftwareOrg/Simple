#include "ctest/ctest.h"
#include "lib/view/pageblocks/holds/pageblocks_holds.h"

static bool holds_test_parse(const char *text, blockpage_page *page) {
    *page = (blockpage_page){0};
    return pageblocks_holds_read(core_str_from_cstr(text), page);
}

static void t_empty_and_one_entry_weights(ctest_t *test) {
    static blockpage_page page;
    CHECK(test, holds_test_parse("", &page));
    CHECK_EQ_U64(test, page.surface_count, 0);
    CHECK(test, holds_test_parse("p1.0123456789abcdef.10.20.30", &page));
    CHECK_EQ_U64(test, page.surface_count, 1);
    CHECK_EQ_MEM(test, page.surfaces[0].ptr, page.surfaces[0].len, "p1", 2);
    CHECK_EQ_MEM(test, page.stamp.ptr, page.stamp.len, "0123456789abcdef", 16);
    CHECK_EQ_U64(test, page.held[0].components, 10);
    CHECK_EQ_U64(test, page.held[0].values, 20);
    CHECK_EQ_U64(test, page.held[0].bytes, 30);
    CHECK_EQ_U64(test, page.held[0].kept, SCREENFRAME_ROOM_KEPT);
    CHECK(test, holds_test_parse("p1.0123456789abcdef.10.20.30.40", &page));
    CHECK_EQ_U64(test, page.held[0].kept, 40);
}

static void t_two_entries_and_three_rejected(ctest_t *test) {
    static blockpage_page page;
    CHECK(test, holds_test_parse("p1.0123456789abcdef.1.2.3.4,p2.fedcba9876543210.5.6.7.8", &page));
    CHECK_EQ_U64(test, page.surface_count, 2);
    CHECK_EQ_MEM(test, page.surfaces[1].ptr, page.surfaces[1].len, "p2", 2);
    CHECK_EQ_MEM(test, page.stamp.ptr, page.stamp.len, "fedcba9876543210", 16);
    CHECK_EQ_U64(test, page.held[1].kept, 8);
    CHECK(test, !holds_test_parse("p1.0123456789abcdef.1.2.3,p2.0123456789abcdef.1.2.3,p3.0123456789abcdef.1.2.3", &page));
}

static void t_bad_stamps_weights_and_delimiters(ctest_t *test) {
    static blockpage_page page;
    CHECK(test, !holds_test_parse("p1.0123456789abcde.1.2.3", &page));
    CHECK(test, !holds_test_parse("p1.0123456789abcdef0.1.2.3", &page));
    CHECK(test, !holds_test_parse("p1.0123456789abcdef.1.2", &page));
    CHECK(test, !holds_test_parse("p1.0123456789abcdef.1.2.3.4.5", &page));
    CHECK(test, !holds_test_parse("p1.0123456789abcdef.1.2.3,", &page));
    CHECK(test, !holds_test_parse("p1.0123456789abcdef.1.x.3", &page));
}

CTEST_SUITE("pageblocks_holds", {"empty_and_one_entry_weights", t_empty_and_one_entry_weights},
            {"two_entries_and_three_rejected", t_two_entries_and_three_rejected},
            {"bad_stamps_weights_and_delimiters", t_bad_stamps_weights_and_delimiters})
