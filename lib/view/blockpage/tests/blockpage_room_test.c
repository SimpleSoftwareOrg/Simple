#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screenframe/tests/screenframe_page_kit.h"

enum { ROOM_ROWS = 40, ROOM_DRAWN_ROWS = 30 };

static core_str_t room_str(const char *words) {
    return core_str_from_cstr(words);
}

static const char *room_words(uint32_t bytes) {
    static char unit[16384];
    core_buf_t out;
    core_buf_init(&out, unit, sizeof unit);
    core_buf_put_str(&out, room_str("{\"id\":\"n#\",\"title\":\""));
    for (uint32_t index = 0; index < bytes; index++) core_buf_put_char(&out, 'a');
    core_buf_put_str(&out, room_str("\",\"position\":\"Host\",\"day_words\":\"Friday\"}"));
    return core_buf_cstr(&out);
}

static blockpage_kit *room_with(uint32_t blocks, uint32_t heavy, uint32_t bytes) {
    blockpage_kit *kit = blockpage_kit_begin(blocks);
    kit->units[heavy] = room_words(bytes);
    kit->counts[heavy] = 1;
    return kit;
}

static void t_a_text_over_the_limit_of_the_renderer_stays_in_its_block(ctest_t *test) {
    blockpage_kit *kit = room_with(3, 2, 8192);
    CHECK(test, blockpage_kit_write(kit) && json_len(blockpage_kit_at(kit, "b3/nights/rows")) == 1);
    kit = room_with(3, 2, 8193);
    CHECK(test, blockpage_kit_write(kit) && kit->turns == 0 && kit->folds == 0);
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b3"), "_b3__rule _b3__line");
    CHECK(test, blockpage_kit_shows(kit, "Coming nights: too long for this page now."));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/rows")), 2);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b2/shifts/rows")), 2);
}

static void t_twelve_full_lists_give_a_page(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(12);
    kit->count = ROOM_ROWS;
    kit->unit = "{\"id\":\"n#\",\"title\":\"Night #\"}";
    for (uint32_t index = 0; index < 12; index++) kit->documents[index] = kit->documents[0];
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, kit->turns >= 1 && kit->turns <= 4 && kit->folds == 0);
    size_t rows = json_len(blockpage_kit_at(kit, "b1/nights/rows"));
    CHECK(test, rows >= 3 && rows < ROOM_ROWS);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b2/nights/rows")), rows);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b12/nights/rows")), rows);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b12/nights/more")), 1);
}

static void t_long_rows_are_cut_and_the_last_blocks_fold(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(12);
    kit->count = ROOM_ROWS;
    kit->unit = room_words(900);
    kit->blocks[11].open = room_str("/nights/list");
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, kit->turns <= 4 && kit->folds > 0 && kit->folds < 12);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/rows")), 3);
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_b12__line", "text"), room_str("Coming nights: too long for this page now.")));
    CHECK(test, blockpage_kit_part(kit, "_b12__open") != NULL && blockpage_kit_part(kit, "_b11__open") == NULL);
}

static void t_the_first_block_is_never_folded(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->count = ROOM_ROWS;
    kit->unit = room_words(8100);
    CHECK(test, !blockpage_kit_write(kit));
    CHECK(test, kit->end.verdict == BLOCKPAGE_SPOILT && kit->folds == 0);
    kit->unit = room_words(6000);
    CHECK(test, blockpage_kit_write(kit) && json_len(blockpage_kit_at(kit, "b1/nights/rows")) == 3);
}

static void t_large_documents_fold_from_the_end(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(12);
    for (uint32_t index = 0; index < 12; index++) kit->documents[index] = page_kit_today();
    kit->count = 1;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, kit->turns, 0);
    CHECK(test, kit->folds > 0);
    CHECK(test, blockpage_kit_part(kit, "b1__root") != NULL);
    CHECK(test, blockpage_kit_part(kit, "_b12__line") != NULL);
}

static void t_drawn_parts_are_counted_with_their_rows(ctest_t *test) {
    static const char parts[] =
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/nights/rows\",\"componentId\":\"night\"}},"
        "{\"id\":\"night\",\"component\":\"Column\",\"children\":[\"name\",\"one\",\"two\",\"three\",\"four\",\"five\",\"six\",\"seven\",\"eight\",\"nine\"]},"
        "{\"id\":\"name\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}},"
        "{\"id\":\"one\",\"component\":\"Divider\"},{\"id\":\"two\",\"component\":\"Divider\"},{\"id\":\"three\",\"component\":\"Divider\"},"
        "{\"id\":\"four\",\"component\":\"Divider\"},{\"id\":\"five\",\"component\":\"Divider\"},{\"id\":\"six\",\"component\":\"Divider\"},"
        "{\"id\":\"seven\",\"component\":\"Divider\"},{\"id\":\"eight\",\"component\":\"Divider\"},{\"id\":\"nine\",\"component\":\"Divider\"}";
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->documents[0] = screendoc_kit_small("\"nights\":{\"read\":\"diary.upcoming\"}", parts);
    kit->unit = "{\"id\":\"n#\",\"title\":\"Night #\"}";
    kit->count = ROOM_ROWS;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/rows")), ROOM_DRAWN_ROWS);
    CHECK(test, blockpage_kit_build()->room.components < 100);
}

static uint32_t room_turns(uint32_t count) {
    blockpage_kit *kit = blockpage_kit_begin(9);
    kit->count = count;
    return blockpage_kit_write(kit) ? kit->turns : ROOM_ROWS;
}

static void t_a_page_that_is_full_to_the_last_value_stands(ctest_t *test) {
    uint32_t most = 1;
    while (most < ROOM_ROWS && room_turns(most + 1) == 0) most++;
    CHECK(test, most > 3);
    CHECK(test, most < ROOM_ROWS);
    CHECK_EQ_U64(test, room_turns(most), 0);
    CHECK(test, blockpage_kit_build()->room.values <= 1000);
    uint32_t turns = room_turns(most + 1);
    CHECK(test, turns >= 1);
    CHECK(test, turns <= 4);
}

CTEST_SUITE("blockpage_room", {"a_text_over_the_limit_of_the_renderer_stays_in_its_block", t_a_text_over_the_limit_of_the_renderer_stays_in_its_block},
            {"twelve_full_lists_give_a_page", t_twelve_full_lists_give_a_page},
            {"long_rows_are_cut_and_the_last_blocks_fold", t_long_rows_are_cut_and_the_last_blocks_fold},
            {"the_first_block_is_never_folded", t_the_first_block_is_never_folded},
            {"large_documents_fold_from_the_end", t_large_documents_fold_from_the_end},
            {"drawn_parts_are_counted_with_their_rows", t_drawn_parts_are_counted_with_their_rows},
            {"a_page_that_is_full_to_the_last_value_stands", t_a_page_that_is_full_to_the_last_value_stands})
