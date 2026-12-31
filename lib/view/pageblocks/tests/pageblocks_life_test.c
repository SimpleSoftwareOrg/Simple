#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

enum { LIFE_ROWS = 40, LIFE_LONG = 5, LIFE_READERS = 6, LIFE_ARENA_MOST = 400000 };

static blocks_kit *life_page(void) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_LOANS);
    blocks_kit_block(kit, PART_TEAM);
    blocks_kit_block(kit, PART_ALL);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    blocks_kit_give(kit, BLOCKS_MONEY);
    blocks_kit_give(kit, BLOCKS_READERS);
    return kit;
}

static void t_a_closed_connection_leaves_nothing_at_any_step(ctest_t *test) {
    blocks_kit *kit = life_page();
    kit->measures = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_clean());
    uint32_t steps = kit->steps;
    for (uint32_t last = 0; last < steps; last++) {
        CHECK(test, blocks_kit_start(kit));
        for (uint32_t step = 0; step < last; step++) CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_MORE);
        pageblocks_drop(blocks_kit_held());
        CHECK(test, blocks_kit_clean());
        CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_BROKEN);
    }
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
}

static void t_two_looks_in_turn_share_one_arena(ctest_t *test) {
    static pageblocks looks[2];
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[PAGEBLOCKS_ARENA_BYTES];
    static char texts[2][PAGEBLOCKS_LINES_BYTES];
    core_buf_t lines[2];
    pageblocks_turn turns[2] = {PAGEBLOCKS_MORE, PAGEBLOCKS_MORE};
    blocks_kit *kit = life_page();
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    for (uint32_t look = 0; look < 2; look++) {
        CHECK(test, core_buf_init(&lines[look], texts[look], sizeof texts[look]));
        CHECK(test, pageblocks_open(&looks[look], bytes, sizeof bytes) && pageblocks_begin(&looks[look], &kit->ask, &kit->asks));
    }
    for (uint32_t step = 0; step < BLOCKS_STEPS_MAX; step++) {
        uint32_t look = step % 3 == 0 ? 0 : 1;
        if (turns[look] == PAGEBLOCKS_MORE) turns[look] = pageblocks_step(&looks[look], &lines[look]);
    }
    CHECK_EQ_U64(test, turns[0], PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, turns[1], PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, texts[0], blocks_kit_lines());
    CHECK_EQ_STR(test, texts[1], blocks_kit_lines());
}

static const pageblocks_asks_ops *life_base_ops;

static bool life_now(void *ctx, const pageblocks_ask *ask, pageblocks_moment *moment) {
    return life_base_ops->now(ctx, ask, moment);
}

static pageblocks_found life_plan(void *ctx, const pageaddress *addr, const pageblocks_ask *ask, pageblocks_plan *plan) {
    return life_base_ops->plan(ctx, addr, ask, plan);
}

static pageblocks_state life_read(void *ctx, const pageblocks_ask *ask, const pageblocks_source *src, pageblocks_answer *ans) {
    return life_base_ops->read(ctx, ask, src, ans);
}

static void life_check_missing_asks(ctest_t *test, blocks_kit *kit) {
    static const pageblocks_asks_ops no_read = {.now = life_now, .plan = life_plan};
    static const pageblocks_asks_ops no_plan = {.now = life_now, .read = life_read};
    static const pageblocks_asks_ops no_now = {.plan = life_plan, .read = life_read};
    kit->asks.ops = NULL;
    CHECK(test, !blocks_kit_start(kit));
    kit->asks.ops = &no_read;
    CHECK(test, !blocks_kit_start(kit));
    kit->asks.ops = &no_plan;
    CHECK(test, !blocks_kit_start(kit));
    kit->asks.ops = &no_now;
    CHECK(test, !blocks_kit_start(kit));
}

static void t_nothing_begins_when_something_is_missing(ctest_t *test) {
    blocks_kit *kit = life_page();
    pageblocks_asks asks = kit->asks;
    pageblocks_rules rules = kit->rules;
    life_base_ops = asks.ops;
    kit->ask.asking = NULL;
    CHECK(test, !blocks_kit_start(kit));
    kit->ask.asking = &kit->asking;
    life_check_missing_asks(test, kit);
    kit->asks = asks;
    kit->rules.needs = NULL;
    CHECK(test, !blocks_kit_start(kit));
    kit->rules = rules;
    kit->rules.classes = NULL;
    CHECK(test, !blocks_kit_start(kit));
    kit->rules = rules;
    CHECK(test, blocks_kit_start(kit));
    CHECK(test, !pageblocks_open(NULL, NULL, 0) && !pageblocks_begin(NULL, &kit->ask, &kit->asks));
    CHECK_EQ_U64(test, pageblocks_step(NULL, &kit->lines), PAGEBLOCKS_BROKEN);
}

static void t_twelve_long_blocks_stay_in_the_memory(ctest_t *test) {
    blocks_kit *kit = life_page();
    kit->measures = true;
    while (kit->block_count < BLOCKPAGE_BLOCKS) blocks_kit_block(kit, kit->block_count % 2 == 0 ? PART_WIDE : PART_TEAM);
    for (uint32_t index = 0; index < BLOCKS_READS; index++) {
        kit->reads[index].count = LIFE_ROWS;
        kit->reads[index].title_repeat = LIFE_LONG;
        kit->reads[index].readers = LIFE_READERS;
    }
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_sound() && blocks_kit_says("Lantern Book") && blocks_kit_says("Fern"));
    CHECK(test, kit->arena_most > 0 && kit->arena_most < LIFE_ARENA_MOST);
}

static void t_without_memory_the_page_is_broken_and_nothing_stays(ctest_t *test) {
    blocks_kit *kit = life_page();
    kit->arena = 65536;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_BROKEN);
    CHECK_EQ_U64(test, core_buf_len(&kit->lines), 0);
    CHECK(test, blocks_kit_clean());
}

static void t_a_source_holds_1000_values_at_most(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_WIDE);
    blocks_kit_give(kit, BLOCKS_READERS);
    kit->reads[BLOCKS_LOANS].count = 38;
    kit->reads[BLOCKS_LOANS].readers = 11;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Reader Moss") && !kit->cut);
    kit->reads[BLOCKS_LOANS].count = 39;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Reader Moss") && kit->cut && blocks_kit_says("\"Show "));
    kit->reads[BLOCKS_LOANS].readers = 1001;
    kit->reads[BLOCKS_LOANS].count = 1;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("The loans could not be read just now."));
}

static void t_a_source_keeps_16384_bytes_at_most(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_LOANS);
    kit->reads[BLOCKS_LOANS].count = LIFE_ROWS;
    kit->reads[BLOCKS_LOANS].title = "abcdefghi ";
    kit->reads[BLOCKS_LOANS].title_repeat = 38;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("abcdefghi ") && !kit->cut);
    kit->reads[BLOCKS_LOANS].title_repeat = 40;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("abcdefghi ") && kit->cut && blocks_kit_says("\"Show "));
}

static void t_a_long_neighbour_takes_no_room_from_a_short_one(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_give(kit, BLOCKS_SHELVES);
    for (uint32_t block = 0; block < 6; block++) blocks_kit_block(kit, PART_LOANS);
    blocks_kit_block(kit, PART_TEAM);
    kit->reads[BLOCKS_LOANS].count = 40;
    kit->reads[BLOCKS_LOANS].title_repeat = 80;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Winter Hours") && blocks_kit_sound());
}

static void t_a_thirteenth_open_source_is_not_read(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_give(kit, BLOCKS_SHELVES);
    for (uint32_t block = 0; block < 6; block++) blocks_kit_block(kit, PART_TEAM);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->steps, 2 + 12 + 6);
    CHECK(test, !blocks_kit_says("could not be read"));
    blocks_kit_block(kit, PART_LOANS);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 0);
    CHECK_EQ_U64(test, blocks_kit_count("could not be read just now."), 1);
}

CTEST_SUITE("pageblocks_life", {"a_closed_connection_leaves_nothing_at_any_step", t_a_closed_connection_leaves_nothing_at_any_step},
            {"two_looks_in_turn_share_one_arena", t_two_looks_in_turn_share_one_arena},
            {"nothing_begins_when_something_is_missing", t_nothing_begins_when_something_is_missing},
            {"twelve_long_blocks_stay_in_the_memory", t_twelve_long_blocks_stay_in_the_memory},
            {"without_memory_the_page_is_broken_and_nothing_stays", t_without_memory_the_page_is_broken_and_nothing_stays},
            {"a_source_holds_1000_values_at_most", t_a_source_holds_1000_values_at_most},
            {"a_source_keeps_16384_bytes_at_most", t_a_source_keeps_16384_bytes_at_most},
            {"a_long_neighbour_takes_no_room_from_a_short_one", t_a_long_neighbour_takes_no_room_from_a_short_one},
            {"a_thirteenth_open_source_is_not_read", t_a_thirteenth_open_source_is_not_read})
