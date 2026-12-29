#include "ctest/ctest.h"
#include "lib/view/blockpage/columns/blockpage_columns.h"

enum { COLUMNS_BYTES = 512 };

static blockpage_columns columns_of(uint32_t count, uint32_t beside, uint32_t aside, bool asked) {
    static const char *const keys[] = {"b1", "b2", "b3"};
    blockpage_columns columns = {.count = count, .beside = beside, .aside = aside, .asked = asked};
    for (uint32_t index = 0; index < count; index++) columns.keys[index] = core_str_from_cstr(keys[index]);
    return columns;
}

static const char *columns_written(const blockpage_columns *columns, bool parts) {
    static char bytes[COLUMNS_BYTES];
    core_buf_t out;
    if (!core_buf_init(&out, bytes, sizeof bytes)) return "no room";
    if (parts) blockpage_columns_parts(&out, columns);
    else blockpage_columns_names(&out, columns);
    return core_buf_cstr(&out);
}

static void t_two_columns_need_a_block_on_each_side_and_the_wish(ctest_t *test) {
    blockpage_columns columns = columns_of(3, 2, 0, true);
    CHECK(test, blockpage_columns_two(&columns));
    columns = columns_of(3, 2, 0, false);
    CHECK(test, !blockpage_columns_two(&columns));
    columns = columns_of(3, 0, 0, true);
    CHECK(test, !blockpage_columns_two(&columns));
    columns = columns_of(3, 7, 0, true);
    CHECK(test, !blockpage_columns_two(&columns));
    columns = columns_of(3, 0, 2, true);
    CHECK(test, blockpage_columns_two(&columns));
    columns = columns_of(0, 0, 0, true);
    CHECK(test, !blockpage_columns_two(&columns));
}

static void t_one_column_names_the_blocks_and_has_no_parts(ctest_t *test) {
    blockpage_columns columns = columns_of(2, 0, 0, true);
    CHECK_EQ_STR(test, columns_written(&columns, false), ",\"_b1\",\"_b2\"");
    CHECK_EQ_STR(test, columns_written(&columns, true), "");
}

static void t_two_columns_keep_the_order_of_each(ctest_t *test) {
    blockpage_columns columns = columns_of(3, 2, 0, true);
    CHECK_EQ_STR(test, columns_written(&columns, false), ",\"_pair\"");
    CHECK_EQ_STR(test, columns_written(&columns, true),
                 ",{\"id\":\"_pair\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"_pair__main\",\"_pair__side\"]}"
                 ",{\"id\":\"_pair__main\",\"component\":\"Column\",\"weight\":1,\"children\":[\"_b1\",\"_b3\"]}"
                 ",{\"id\":\"_pair__side\",\"component\":\"Column\",\"weight\":1,\"children\":[\"_b2\"]}");
}

static void t_halves_keep_every_byte(ctest_t *test) {
    blockpage_columns columns = columns_of(3, 2, 0, true);
    CHECK(test, !blockpage_columns_thirds(&columns));
    CHECK_EQ_STR(test, columns_written(&columns, true),
                 ",{\"id\":\"_pair\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"_pair__main\",\"_pair__side\"]}"
                 ",{\"id\":\"_pair__main\",\"component\":\"Column\",\"weight\":1,\"children\":[\"_b1\",\"_b3\"]}"
                 ",{\"id\":\"_pair__side\",\"component\":\"Column\",\"weight\":1,\"children\":[\"_b2\"]}");
}

static void t_an_empty_left_column_leaves_one_column(ctest_t *test) {
    blockpage_columns columns = columns_of(2, 0, 3, true);
    CHECK(test, !blockpage_columns_two(&columns) && !blockpage_columns_thirds(&columns));
    CHECK_EQ_STR(test, columns_written(&columns, false), ",\"_b1\",\"_b2\"");
    CHECK_EQ_STR(test, columns_written(&columns, true), "");
    columns = columns_of(2, 3, 0, true);
    CHECK(test, !blockpage_columns_two(&columns) && !blockpage_columns_thirds(&columns));
    CHECK_EQ_STR(test, columns_written(&columns, false), ",\"_b1\",\"_b2\"");
    CHECK_EQ_STR(test, columns_written(&columns, true), "");
}

static void t_a_left_column_with_nothing_to_show_leaves_one_column(ctest_t *test) {
    blockpage_columns columns = columns_of(3, 0, 4, true);
    columns.empty = 1;
    CHECK(test, blockpage_columns_thirds(&columns));
    columns.empty = 3;
    CHECK(test, !blockpage_columns_two(&columns) && !blockpage_columns_thirds(&columns));
    CHECK_EQ_STR(test, columns_written(&columns, false), ",\"_b1\",\"_b2\",\"_b3\"");
    columns.empty = 4;
    CHECK(test, blockpage_columns_thirds(&columns));
}

static void t_aside_and_beside_mixed_are_halves(ctest_t *test) {
    blockpage_columns columns = columns_of(3, 2, 4, true);
    CHECK(test, blockpage_columns_two(&columns) && !blockpage_columns_thirds(&columns));
    CHECK_EQ_STR(test, columns_written(&columns, true),
                 ",{\"id\":\"_pair\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"_pair__main\",\"_pair__side\"]}"
                 ",{\"id\":\"_pair__main\",\"component\":\"Column\",\"weight\":1,\"children\":[\"_b1\"]}"
                 ",{\"id\":\"_pair__side\",\"component\":\"Column\",\"weight\":1,\"children\":[\"_b2\",\"_b3\"]}");
}

static void t_aside_columns_are_two_to_one(ctest_t *test) {
    blockpage_columns columns = columns_of(3, 0, 2, true);
    CHECK(test, blockpage_columns_two(&columns) && blockpage_columns_thirds(&columns));
    CHECK_EQ_STR(test, columns_written(&columns, true),
                 ",{\"id\":\"_pair\",\"component\":\"Row\",\"align\":\"start\",\"children\":[\"_pair__main\",\"_pair__side\"]}"
                 ",{\"id\":\"_pair__main\",\"component\":\"Column\",\"weight\":2,\"children\":[\"_b1\",\"_b3\"]}"
                 ",{\"id\":\"_pair__side\",\"component\":\"Column\",\"weight\":1,\"children\":[\"_b2\"]}");
}

CTEST_SUITE("blockpage_columns", {"a_left_column_with_nothing_to_show", t_a_left_column_with_nothing_to_show_leaves_one_column},
            {"two_columns_need_a_block_on_each_side_and_the_wish", t_two_columns_need_a_block_on_each_side_and_the_wish},
            {"one_column_names_the_blocks_and_has_no_parts", t_one_column_names_the_blocks_and_has_no_parts},
            {"two_columns_keep_the_order_of_each", t_two_columns_keep_the_order_of_each},
            {"halves_keep_every_byte", t_halves_keep_every_byte},
            {"an_empty_left_column_leaves_one_column", t_an_empty_left_column_leaves_one_column},
            {"aside_and_beside_mixed_are_halves", t_aside_and_beside_mixed_are_halves},
            {"aside_columns_are_two_to_one", t_aside_columns_are_two_to_one})
