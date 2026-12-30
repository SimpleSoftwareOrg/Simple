#include <string.h>

#include "apps/club/clubd/tests/page_screens_kit.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"

static const char place_twelve[] =
    "{\"block\":\"short_nights\"},{\"block\":\"other_nights\"},{\"block\":\"short_nights\"},{\"block\":\"other_nights\"},"
    "{\"block\":\"short_nights\"},{\"block\":\"other_nights\"},{\"block\":\"short_nights\"},{\"block\":\"other_nights\"},"
    "{\"block\":\"short_nights\"},{\"block\":\"other_nights\"},{\"block\":\"short_nights\"},{\"block\":\"other_nights\"}";

static uint32_t place_nights(void) {
    uint32_t count = 0;
    for (const char *rest = strstr(page_kit_reply, "\"title_short\":"); rest != NULL; rest = strstr(rest + 1, "\"title_short\":")) count++;
    return count;
}

static void t_a_tried_block_without_a_place_is_named(ctest_t *test) {
    static const page_screens_look_case looks[] = {
        {"/nights?try=4", "page01", "The tried block \\\"third_nights\\\" finds no place here: this page has 12 blocks already.", "Third nights as a list"},
        {"/nights?try=4", "page02", "Short nights as a list", "third_nights"},
        {"/?try=4", "page01", "Third nights as a list", "finds no place"},
    };
    CHECK(test, page_screens_start());
    CHECK(test, page_screens_try_nights("short_nights", "Short nights", "basic") && page_screens_keep(1));
    CHECK(test, page_screens_try_nights("other_nights", "Other nights", "basic") && page_screens_keep(2));
    CHECK_EQ_STR(test, page_screens_kept_nights(place_twelve, 3, 0) ? "kept" : keys_kit_reply, "kept");
    CHECK(test, page_screens_try_nights("third_nights", "Third nights", "basic"));
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
}

static void t_a_block_in_a_narrow_column_takes_its_narrow_form(ctest_t *test) {
    static const page_screens_look_case wide[] = {{"/nights", "page02", "past_start", "past_dot"}};
    static const page_screens_look_case narrow[] = {{"/nights", "page02", "past_dot", "There is no such page"}};
    CHECK(test, page_screens_start());
    page_screens_all(test, wide, 1);
    CHECK(test, page_screens_kept_nights("{\"block\":\"coming\"},{\"block\":\"earlier_nights\",\"width\":\"third\"}", 1, 0));
    page_screens_all(test, narrow, 1);
}

static void t_a_block_stands_twice_with_values_of_its_own(ctest_t *test) {
    static const char blocks[] = "{\"block\":\"coming\",\"title\":\"First look\",\"settings\":{\"rows\":\"3\"}},"
                                 "{\"block\":\"coming\",\"title\":\"Second look\",\"settings\":{\"rows\":\"4\"}}";
    static const page_screens_look_case looks[] = {
        {"/nights", "page02", "First look", "There is no such page"},
        {"/nights", "page02", "Second look", "There is no such page"},
        {"/nights", "page02", "\"b4__root\"", "There is no such page"},
        {"/nights", "page02", "\"b4x2__root\"", "There is no such page"},
    };
    CHECK(test, page_screens_start());
    CHECK_EQ_STR(test, page_screens_kept_nights(blocks, 1, 0) ? "kept" : keys_kit_reply, "kept");
    page_screens_all(test, looks, sizeof looks / sizeof looks[0]);
    CHECK_EQ_U64(test, place_nights(), 7);
}

static void t_a_value_the_setting_does_not_take_gives_way_to_its_first(ctest_t *test) {
    CHECK(test, page_screens_start());
    CHECK(test, page_screens_kept_nights("{\"block\":\"coming\",\"settings\":{\"rows\":\"3\"}}", 1, 0));
    CHECK(test, page_screens_shows("/nights", "page02", "b4__root"));
    CHECK_EQ_U64(test, place_nights(), 3);
    CHECK(test, page_screens_spoil(SCREENBOOK_PAGE, "nights", "3\"}"));
    CHECK(test, page_screens_shows("/nights", "page02", "b4__root"));
    CHECK_EQ_U64(test, place_nights(), 5);
}

CTEST_SUITE("page_screens_place",
            {"a_tried_block_without_a_place_is_named", t_a_tried_block_without_a_place_is_named},
            {"a_block_in_a_narrow_column_takes_its_narrow_form", t_a_block_in_a_narrow_column_takes_its_narrow_form},
            {"a_block_stands_twice_with_values_of_its_own", t_a_block_stands_twice_with_values_of_its_own},
            {"a_value_the_setting_does_not_take_gives_way_to_its_first", t_a_value_the_setting_does_not_take_gives_way_to_its_first}, )
