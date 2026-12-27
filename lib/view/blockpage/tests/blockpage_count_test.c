#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"

enum { COUNT_MOST = 10, COUNT_LONG = 12, COUNT_HOLD = 128 };

static char count_hold[COUNT_HOLD];
static char count_surface[BLOCKPAGE_KEY];
static char count_stamp[BLOCKPAGE_STAMP + 1];

static core_str_t count_str(const char *words) {
    return core_str_from_cstr(words);
}

static bool count_make_hold(blockpage_kit *kit) {
    const screenframe_held *room = &blockpage_kit_build()->room;
    int written;
    if (strlen(blockpage_kit_build()->surface) >= sizeof count_surface) return false;
    memcpy(count_surface, blockpage_kit_build()->surface, strlen(blockpage_kit_build()->surface) + 1);
    memcpy(count_stamp, blockpage_kit_stamp(), BLOCKPAGE_STAMP + 1);
    written = snprintf(count_hold, sizeof count_hold, "%s.%s.%llu.%llu.%llu.%llu", count_surface, count_stamp,
                       (unsigned long long)room->components, (unsigned long long)room->values, (unsigned long long)room->bytes,
                       (unsigned long long)room->kept);
    if (written <= 0 || (size_t)written >= sizeof count_hold) return false;
    kit->page.surfaces[0] = count_str(count_surface);
    kit->page.held[0] = *room;
    kit->page.surface_count = 1;
    kit->page.same = 1;
    kit->page.stamp = count_str(count_stamp);
    return true;
}

static const char *count_of(blockpage_kit *kit, uint32_t rows, bool cut, screenframe_state state) {
    kit->blocks[0].counts = true;
    kit->count = rows;
    kit->rows.state = state & UINT8_MAX;
    kit->rows.cut = cut;
    if (!blockpage_kit_write(kit)) return "failed";
    return blockpage_kit_words(kit, "b1/_count");
}

static void t_no_count_keeps_heading_and_data_unchanged(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1"), "_b1__title _b1__state b1__root");
    CHECK(test, blockpage_kit_part(kit, "_b1__head") == NULL && blockpage_kit_part(kit, "_b1__count") == NULL);
    CHECK(test, blockpage_kit_at(kit, "b1/_count") == NULL);
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_b1__title", "component"), count_str("Text")));
    CHECK(test, json_obj_get(blockpage_kit_part(kit, "_b1__title"), count_str("weight")) == NULL);
}

static void t_heading_row_has_weighted_title_and_quiet_count(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    int64_t weight = 0;
    CHECK_EQ_STR(test, count_of(kit, 3, false, SCREENFRAME_ROWS), "3");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1"), "_b1__head _b1__state b1__root");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1__head"), "_b1__title _b1__count");
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_b1__head", "component"), count_str("Row")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_b1__title", "component"), count_str("Text")));
    CHECK(test, json_get_i64(json_obj_get(blockpage_kit_part(kit, "_b1__title"), count_str("weight")), &weight));
    CHECK_EQ_I64(test, weight, 1);
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_b1__count", "component"), count_str("Text")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_b1__count", "juiTone"), count_str("quiet")));
    CHECK(test, json_obj_get(blockpage_kit_part(kit, "_b1__count"), count_str("@accessibility")) == NULL);
    CHECK(test, blockpage_kit_shows(kit, "\"text\":{\"@path\":\"/b1/_count\"}"));
}

static void t_count_one_ten_cut_zero_and_unread(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    CHECK_EQ_STR(test, count_of(kit, 1, false, SCREENFRAME_ROWS), "1");
    kit = blockpage_kit_begin(1);
    CHECK_EQ_STR(test, count_of(kit, COUNT_MOST, false, SCREENFRAME_ROWS), "10");
    kit = blockpage_kit_begin(1);
    CHECK_EQ_STR(test, count_of(kit, COUNT_MOST, true, SCREENFRAME_ROWS), "10+");
    kit = blockpage_kit_begin(1);
    CHECK_EQ_STR(test, count_of(kit, 0, false, SCREENFRAME_NONE), "");
    kit = blockpage_kit_begin(1);
    CHECK_EQ_STR(test, count_of(kit, 0, false, SCREENFRAME_FAILED), "");
    kit = blockpage_kit_begin(1);
    CHECK_EQ_STR(test, count_of(kit, 4, true, SCREENFRAME_FAILED), "");
}

static void t_a_later_page_counts_from_the_first_row(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->rows.before = 5;
    CHECK_EQ_STR(test, count_of(kit, 5, true, SCREENFRAME_ROWS), "10+");
    kit = blockpage_kit_begin(1);
    kit->rows.before = 15;
    CHECK_EQ_STR(test, count_of(kit, 3, false, SCREENFRAME_ROWS), "18");
}

static void t_denied_block_shows_no_count_part_or_data(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->blocks[0].counts = true;
    kit->denied = 1;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1"), "_b1__title _b1__state");
    CHECK(test, blockpage_kit_part(kit, "_b1__head") == NULL && blockpage_kit_part(kit, "_b1__count") == NULL);
    CHECK(test, !blockpage_kit_shows(kit, "_count"));
}

static void t_two_renders_keep_no_count_from_the_first(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    CHECK_EQ_STR(test, count_of(kit, 5, true, SCREENFRAME_ROWS), "5+");
    kit = blockpage_kit_begin(1);
    CHECK_EQ_STR(test, count_of(kit, 0, false, SCREENFRAME_NONE), "");
    kit = blockpage_kit_begin(1);
    CHECK(test, blockpage_kit_write(kit) && !blockpage_kit_shows(kit, "_count"));
}

static void t_refresh_in_place_updates_count_and_rows(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->blocks[0].counts = true;
    kit->count = 3;
    CHECK(test, blockpage_kit_write(kit));
    const char *first_stamp = blockpage_kit_stamp();
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_count"), "3");
    CHECK(test, count_make_hold(kit));
    kit->count = 2;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_stamp(), first_stamp);
    CHECK_EQ_U64(test, blockpage_kit_build()->how, SCREENFRAME_STAY);
    CHECK(test, blockpage_kit_shows(kit, "\"updateDataModel\"") && !blockpage_kit_shows(kit, "\"createSurface\""));
    CHECK(test, blockpage_kit_shows(kit, "\"_count\":\"2\"") && blockpage_kit_shows(kit, "\"Night 1\""));
    CHECK(test, !blockpage_kit_shows(kit, "\"Night 2\""));
}

static void t_count_heading_is_weighed_in_room(ctest_t *test) {
    blockpage_kit *plain_kit = blockpage_kit_begin(1);
    plain_kit->count = 3;
    CHECK(test, blockpage_kit_write(plain_kit));
    screenframe_held plain = blockpage_kit_build()->room;
    blockpage_kit *counted_kit = blockpage_kit_begin(1);
    CHECK_EQ_STR(test, count_of(counted_kit, 3, false, SCREENFRAME_ROWS), "3");
    screenframe_held counted = blockpage_kit_build()->room;
    CHECK_EQ_U64(test, counted.components, plain.components + 2);
    CHECK_EQ_U64(test, counted.values, plain.values + 1);
    CHECK(test, counted.bytes > plain.bytes && counted.kept > plain.kept);
}

static void t_full_page_with_counts_keeps_true_room(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(COUNT_LONG);
    kit->count = 10;
    kit->rows.cut = true;
    for (uint32_t index = 0; index < COUNT_LONG; index++) kit->blocks[index].counts = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_build()->room.components <= SCREENFRAME_ROOM_COMPONENTS);
    CHECK(test, blockpage_kit_build()->room.values <= SCREENFRAME_ROOM_VALUES);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_count"), "10+");
}

static void t_self_titled_and_folded_omit_count_heading(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(2);
    kit->blocks[0].counts = true;
    kit->blocks[0].self_titled = true;
    kit->blocks[1].counts = true;
    kit->blocks[1].folded = true;
    kit->blocks[1].line = count_str("One line");
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_part(kit, "_b1__head") == NULL && blockpage_kit_part(kit, "_b1__count") == NULL);
    CHECK(test, blockpage_kit_part(kit, "_b2__head") == NULL && blockpage_kit_part(kit, "_b2__count") == NULL);
    CHECK(test, !blockpage_kit_shows(kit, "_count"));
}

CTEST_SUITE("blockpage_count", {"no_count_keeps_heading_and_data_unchanged", t_no_count_keeps_heading_and_data_unchanged},
            {"heading_row_has_weighted_title_and_quiet_count", t_heading_row_has_weighted_title_and_quiet_count},
            {"count_one_ten_cut_zero_and_unread", t_count_one_ten_cut_zero_and_unread},
            {"a_later_page_counts_from_the_first_row", t_a_later_page_counts_from_the_first_row},
            {"denied_block_shows_no_count_part_or_data", t_denied_block_shows_no_count_part_or_data},
            {"two_renders_keep_no_count_from_the_first", t_two_renders_keep_no_count_from_the_first},
            {"refresh_in_place_updates_count_and_rows", t_refresh_in_place_updates_count_and_rows},
            {"count_heading_is_weighed_in_room", t_count_heading_is_weighed_in_room},
            {"full_page_with_counts_keeps_true_room", t_full_page_with_counts_keeps_true_room},
            {"self_titled_and_folded_omit_count_heading", t_self_titled_and_folded_omit_count_heading})
