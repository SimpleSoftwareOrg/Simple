#include <stddef.h>
#include <string.h>

#include "apps/club/face/reach/face_blocks_at.h"
#include "apps/club/face/looks.h"
#include "ctest/ctest.h"

static const face_look unlisted = {.read = "money.not_listed"};
static const face_look nameless = {.read = NULL};

static bool gets(const face_source *sources, uint8_t count) {
    const screenblock_drawn drawn = {.name = "invented", .sources = sources, .source_count = count};
    return face_viewer_gets_drawn(&drawn);
}

static void t_one_read_off_the_list_closes_the_block(ctest_t *test) {
    const face_source listed[] = {{.name = "money", .look = &club_look_money_night}};
    const face_source other[] = {{.name = "money", .look = &unlisted}};
    CHECK(test, gets(listed, 1));
    CHECK(test, !gets(other, 1));
}

static void t_the_second_read_counts_as_much(ctest_t *test) {
    const face_source sources[] = {{.name = "money", .look = &club_look_money_night}, {.name = "more", .look = &unlisted}};
    CHECK(test, gets(sources, 1));
    CHECK(test, !gets(sources, 2));
}

static void t_an_unknown_read_closes(ctest_t *test) {
    const face_source without_look[] = {{.name = "money", .look = NULL}};
    const face_source without_name[] = {{.name = "money", .look = &nameless}};
    CHECK(test, !gets(without_look, 1));
    CHECK(test, !gets(without_name, 1));
    CHECK(test, !face_viewer_gets("no_such_block"));
    CHECK(test, !face_viewer_gets_drawn(NULL));
}

static bool sold(const char *name) {
    static const char *const closed[] = {"night_bar", "night_door", "night_costs", "night_left", "night_tips",
                                         "month_below", "month_left", "month_lines", "month_nights"};
    for (size_t index = 0; index < sizeof closed / sizeof closed[0]; index++) {
        if (strcmp(name, closed[index]) == 0) return true;
    }
    return false;
}

static bool of_the_keys(const char *name) {
    return strcmp(name, "keys_wrong") == 0 || strcmp(name, "keys_fine") == 0 || strcmp(name, "keys_now") == 0;
}

static void t_only_the_links_have_no_read(ctest_t *test) {
    for (uint32_t index = 0; index < FACE_BLOCKS_ALL; index++) {
        const screenblock_drawn *drawn = face_block_at(index);
        if (drawn->source_count > 0) continue;
        CHECK_EQ_STR(test, drawn->name, "links");
    }
}

static void t_every_block_of_today_stays(ctest_t *test) {
    for (uint32_t index = 0; index < FACE_BLOCKS_ALL; index++) {
        const screenblock_drawn *drawn = face_block_at(index);
        CHECK_EQ_STR(test, face_viewer_gets(drawn->name) || sold(drawn->name) || of_the_keys(drawn->name) ? "" : drawn->name, "");
        CHECK(test, !of_the_keys(drawn->name) || !face_viewer_gets(drawn->name));
    }
}

static void t_the_cards_of_what_was_sold_are_closed(ctest_t *test) {
    CHECK(test, !face_viewer_gets("night_bar"));
    CHECK(test, !face_viewer_gets("night_door"));
    CHECK(test, !face_viewer_gets("night_costs"));
    CHECK(test, !face_viewer_gets("night_left"));
    CHECK(test, !face_viewer_gets("night_tips"));
}

static void t_an_extra_read_off_the_list_closes_nothing(ctest_t *test) {
    const face_source extra[] = {{.name = "money", .look = &club_look_money_night}, {.name = "more", .look = &unlisted, .extra = true}};
    const face_source first[] = {{.name = "money", .look = &unlisted}, {.name = "more", .look = &club_look_money_night, .extra = true}};
    CHECK(test, gets(extra, 2));
    CHECK(test, !gets(first, 2));
}

CTEST_SUITE("face_viewer", {"one_read_off_the_list_closes_the_block", t_one_read_off_the_list_closes_the_block},
            {"the_second_read_counts_as_much", t_the_second_read_counts_as_much},
            {"an_unknown_read_closes", t_an_unknown_read_closes},
            {"every_block_of_today_stays", t_every_block_of_today_stays},
            {"the_cards_of_what_was_sold_are_closed", t_the_cards_of_what_was_sold_are_closed},
            {"only_the_links_have_no_read", t_only_the_links_have_no_read},
            {"an_extra_read_off_the_list_closes_nothing", t_an_extra_read_off_the_list_closes_nothing})
