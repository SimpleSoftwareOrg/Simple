#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

static blocks_kit *read_page(uint32_t part) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, part);
    blocks_kit_block(kit, PART_LOANS);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    blocks_kit_give(kit, BLOCKS_MONEY);
    blocks_kit_give(kit, BLOCKS_READERS);
    return kit;
}

static void t_a_question_takes_its_value_from_the_first_row_of_another(ctest_t *test) {
    blocks_kit *kit = read_page(PART_TEAM);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, kit->reads[BLOCKS_DUTY].asked, "{\"night\":\"2025-12-26\"}");
    CHECK(test, blocks_kit_says("Fern"));
}

static void t_without_a_first_row_the_other_question_is_not_asked(ctest_t *test) {
    blocks_kit *kit = read_page(PART_TEAM);
    kit->reads[BLOCKS_DAYS].count = 0;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 0);
    CHECK(test, !blocks_kit_says("Fern") && !blocks_kit_says("could not be read") && blocks_kit_says("Lantern Book"));
    kit->reads[BLOCKS_DAYS].count = 1;
    kit->reads[BLOCKS_DAYS].day = 0;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 0);
    CHECK(test, !blocks_kit_says("The duty could not be read"));
    kit->reads[BLOCKS_DAYS].state = PAGEBLOCKS_FAILED;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("The day could not be read just now.") && blocks_kit_says("The duty could not be read just now."));
}

static face_source read_sources[2];

static bool read_own_bound(blocks_kit *kit, uint32_t part) {
    static screenblock_drawn drawn;
    static pageblocks_part own;
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[PAGEBLOCKS_ARENA_BYTES];
    core_arena_t arena;
    drawn = *blocks_kit_part(part)->drawn;
    drawn.sources = read_sources;
    own = (pageblocks_part){.drawn = &drawn, .words = blocks_kit_part(part)->words};
    return core_arena_init(&arena, bytes, sizeof bytes) && pageblocks_bind(&kit->bounds[part], &own, &blocks_kit_documents, &arena);
}

static void read_own_sources(uint32_t part) {
    for (uint32_t index = 0; index < 2; index++) read_sources[index] = blocks_kit_part(part)->drawn->sources[index];
}

static void t_a_value_handed_on_has_64_bytes_at_most(ctest_t *test) {
    static const face_from from[] = {{.argument = "night", .source = "day", .column = "title"}};
    blocks_kit *kit = read_page(PART_TEAM);
    read_own_sources(PART_TEAM);
    read_sources[1].from = from;
    CHECK(test, read_own_bound(kit, PART_TEAM));
    kit->reads[BLOCKS_DAYS].title = "12345678";
    kit->reads[BLOCKS_DAYS].title_repeat = 8;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 1);
    CHECK_EQ_U64(test, core_str_from_cstr(kit->reads[BLOCKS_DUTY].asked).len, 64 + 12);
    kit->reads[BLOCKS_DAYS].title = "abcdefghijklm";
    kit->reads[BLOCKS_DAYS].title_repeat = 5;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 1);
    CHECK(test, blocks_kit_says("The duty could not be read just now."));
}

static void t_one_thing_is_found_by_its_id(ctest_t *test) {
    blocks_kit *kit = read_page(PART_CASE);
    kit->reads[BLOCKS_CASE].count = 3;
    kit->thing = core_str_from_cstr("2");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, core_str_eq(kit->reads[BLOCKS_CASE].only, kit->thing));
    CHECK_EQ_U64(test, blocks_kit_count("Case Book"), 1);
    kit->thing = core_str_from_cstr("9");
    kit->reads[BLOCKS_CASE].calls = 0;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("Case Book") && !blocks_kit_says("The case could not be read"));
    kit->reads[BLOCKS_CASE].rest = 1;
    kit->reads[BLOCKS_CASE].calls = 0;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("The case could not be read just now."));
    kit->thing = (core_str_t){0};
    kit->reads[BLOCKS_CASE].rest = 0;
    kit->reads[BLOCKS_CASE].calls = 0;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("Case Book"));
}

static void t_one_thing_and_the_whole_list_are_two_questions(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_LOANS);
    blocks_kit_block(kit, PART_WIDE);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 1);
    read_sources[0] = blocks_kit_part(PART_WIDE)->drawn->sources[0];
    read_sources[0].only = true;
    CHECK(test, read_own_bound(kit, PART_WIDE));
    kit->thing = core_str_from_cstr("2");
    kit->reads[BLOCKS_LOANS].calls = 0;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 2);
    CHECK(test, core_str_eq(kit->reads[BLOCKS_LOANS].only, kit->thing));
    CHECK_EQ_U64(test, blocks_kit_count("Lantern Book"), 3);
}

static const pageblocks_asks_ops *read_base_ops;

static bool read_base_now(void *ctx, const pageblocks_ask *ask, pageblocks_moment *moment) {
    return read_base_ops->now(ctx, ask, moment);
}

static pageblocks_found read_base_plan(void *ctx, const pageaddress *addr, const pageblocks_ask *ask, pageblocks_plan *plan) {
    return read_base_ops->plan(ctx, addr, ask, plan);
}

static pageblocks_state read_base_read(void *ctx, const pageblocks_ask *ask, const pageblocks_source *src, pageblocks_answer *ans) {
    return read_base_ops->read(ctx, ask, src, ans);
}

static bool read_base_opened(void *ctx, const pageblocks_ask *ask, const pageblocks_source *src) {
    return read_base_ops->opened(ctx, ask, src);
}

static bool read_base_leads(void *ctx, const pageblocks_ask *ask, const pageaddress_row *page) {
    return read_base_ops->leads(ctx, ask, page);
}

static bool read_base_late(void *ctx) {
    return read_base_ops->late(ctx);
}

static const pageblocks_asks_ops read_no_opened_ops = {
    .now = read_base_now, .plan = read_base_plan, .read = read_base_read, .leads = read_base_leads, .late = read_base_late};
static const pageblocks_asks_ops read_no_late_ops = {
    .now = read_base_now, .plan = read_base_plan, .read = read_base_read, .opened = read_base_opened, .leads = read_base_leads};

static void t_a_stored_look_is_read_only_after_it_is_written_down(ctest_t *test) {
    blocks_kit *kit = read_page(PART_CASE);
    kit->thing = core_str_from_cstr("1");
    kit->reads[BLOCKS_CASE].later = 1;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->opened, 1);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_CASE].calls, 2);
    CHECK(test, blocks_kit_says("Case Book"));
    kit->opens = false;
    kit->reads[BLOCKS_CASE].calls = 0;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_CASE].calls, 0);
    CHECK(test, blocks_kit_says("The case could not be read just now.") && blocks_kit_says("Lantern Book"));
    read_base_ops = kit->asks.ops;
    kit->asks.ops = &read_no_opened_ops;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_CASE].calls, 0);
}

static void t_an_ordinary_look_is_not_written_down(ctest_t *test) {
    blocks_kit *kit = read_page(PART_TEAM);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->opened, 0);
}

static void t_a_slow_answer_goes_behind_the_others(ctest_t *test) {
    blocks_kit *kit = read_page(PART_TEAM);
    kit->reads[BLOCKS_DAYS].later = 5;
    CHECK(test, blocks_kit_start(kit));
    for (uint32_t step = 0; step < 3; step++) CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_MORE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 1);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DAYS].calls, 1);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Winter Hours") && blocks_kit_says("Fern") && blocks_kit_says("Lantern Book"));
}

static void t_an_answer_that_never_comes_ends_with_the_time(ctest_t *test) {
    blocks_kit *kit = read_page(PART_TEAM);
    kit->reads[BLOCKS_DAYS].later = BLOCKS_STEPS_MAX;
    kit->late_after = 9;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->steps, 14);
    CHECK(test, blocks_kit_says("The day could not be read just now.") && blocks_kit_says("Lantern Book"));
    kit = read_page(PART_TEAM);
    kit->reads[BLOCKS_DAYS].later = BLOCKS_STEPS_MAX;
    read_base_ops = kit->asks.ops;
    kit->asks.ops = &read_no_late_ops;
    kit->wait_ms = 250;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->now_ms, 1001);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DAYS].calls, 6);
    CHECK(test, blocks_kit_says("The day could not be read just now."));
}

static void t_only_a_page_that_has_nothing_else_to_do_waits(ctest_t *test) {
    blocks_kit *kit = read_page(PART_TEAM);
    kit->reads[BLOCKS_DAYS].later = 3;
    CHECK(test, blocks_kit_start(kit));
    CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_MORE);
    CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_MORE);
    CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_MORE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 1);
    CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_WAITS);
    CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_WAITS);
    CHECK_EQ_U64(test, blocks_kit_step(kit), PAGEBLOCKS_MORE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DAYS].calls, 4);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->waits, 0);
}

static void t_an_answer_just_before_a_second_is_over_is_shown(ctest_t *test) {
    blocks_kit *kit = read_page(PART_TEAM);
    kit->reads[BLOCKS_DAYS].later = 2;
    kit->wait_ms = 1000;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Winter Hours"));
    kit->reads[BLOCKS_DAYS].later = 3;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("The day could not be read just now.") && !blocks_kit_says("Winter Hours"));
    kit->reads[BLOCKS_DAYS].later = 3;
    kit->wait_ms = 999;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Winter Hours"));
}

static void t_when_the_time_is_over_nothing_more_is_asked(ctest_t *test) {
    blocks_kit *kit = read_page(PART_TEAM);
    kit->late_after = 2;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DAYS].calls, 1);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls + kit->reads[BLOCKS_DUTY].calls, 0);
    CHECK(test, blocks_kit_says("Winter Hours") && blocks_kit_says("The loans could not be read just now."));
}

static void t_two_reads_become_one_list(ctest_t *test) {
    blocks_kit *kit = read_page(PART_ALL);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("{\"id\":\"d1\",\"title\":\"Winter Hours\"}") && blocks_kit_says("{\"id\":\"u2\",\"title\":\"Fern\"}"));
    CHECK(test, !blocks_kit_says("Some of this could not be read"));
}

static void t_a_joined_list_with_one_read_missing_says_so(ctest_t *test) {
    blocks_kit *kit = read_page(PART_ALL);
    kit->reads[BLOCKS_DUTY].state = PAGEBLOCKS_FAILED;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Winter Hours") && blocks_kit_says("Some of this could not be read just now. Load the page again."));
    kit->reads[BLOCKS_DUTY].state = PAGEBLOCKS_READ;
    kit->reads[BLOCKS_DUTY].count = 0;
    kit->reads[BLOCKS_DAYS].state = PAGEBLOCKS_FAILED;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("All things could not be read just now.") && !blocks_kit_says("Nothing."));
}

static void t_a_joined_list_without_rows_is_nothing_only_when_all_was_read(ctest_t *test) {
    blocks_kit *kit = read_page(PART_ALL);
    read_own_sources(PART_ALL);
    read_sources[1].from_count = 0;
    read_sources[1].look = blocks_kit_part(PART_LOANS)->drawn->sources[0].look;
    CHECK(test, read_own_bound(kit, PART_ALL));
    kit->reads[BLOCKS_DAYS].count = 0;
    kit->reads[BLOCKS_LOANS].state = PAGEBLOCKS_FAILED;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DAYS].calls, 1);
    CHECK(test, blocks_kit_says("All things could not be read just now.") && !blocks_kit_says("Some of this"));
    kit->reads[BLOCKS_LOANS].state = PAGEBLOCKS_READ;
    kit->reads[BLOCKS_LOANS].count = 0;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("All things could not be read just now."));
}

static void t_a_joined_list_that_was_cut_says_that_there_are_more(ctest_t *test) {
    blocks_kit *kit = read_page(PART_ALL);
    kit->reads[BLOCKS_DAYS].rest = 4;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("There are more things. Ask an owner of the club."));
    kit->reads[BLOCKS_DAYS].rest = 0;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_says("more things"));
}

static void t_rows_with_buttons_have_ids_of_their_own(ctest_t *test) {
    blocks_kit *kit = read_page(PART_NEXT);
    kit->reads[BLOCKS_LOANS].same_ids = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("The loans could not be read just now.") && !blocks_kit_says("The next loan could not be read"));
    CHECK_EQ_U64(test, blocks_kit_count("Lantern Book"), 1);
}

CTEST_SUITE("pageblocks_read",
            {"a_question_takes_its_value_from_the_first_row_of_another", t_a_question_takes_its_value_from_the_first_row_of_another},
            {"without_a_first_row_the_other_question_is_not_asked", t_without_a_first_row_the_other_question_is_not_asked},
            {"a_value_handed_on_has_64_bytes_at_most", t_a_value_handed_on_has_64_bytes_at_most},
            {"one_thing_is_found_by_its_id", t_one_thing_is_found_by_its_id},
            {"one_thing_and_the_whole_list_are_two_questions", t_one_thing_and_the_whole_list_are_two_questions},
            {"a_stored_look_is_read_only_after_it_is_written_down", t_a_stored_look_is_read_only_after_it_is_written_down},
            {"an_ordinary_look_is_not_written_down", t_an_ordinary_look_is_not_written_down},
            {"a_slow_answer_goes_behind_the_others", t_a_slow_answer_goes_behind_the_others},
            {"an_answer_that_never_comes_ends_with_the_time", t_an_answer_that_never_comes_ends_with_the_time},
            {"only_a_page_that_has_nothing_else_to_do_waits", t_only_a_page_that_has_nothing_else_to_do_waits},
            {"an_answer_just_before_a_second_is_over_is_shown", t_an_answer_just_before_a_second_is_over_is_shown},
            {"when_the_time_is_over_nothing_more_is_asked", t_when_the_time_is_over_nothing_more_is_asked},
            {"two_reads_become_one_list", t_two_reads_become_one_list},
            {"a_joined_list_with_one_read_missing_says_so", t_a_joined_list_with_one_read_missing_says_so},
            {"a_joined_list_without_rows_is_nothing_only_when_all_was_read", t_a_joined_list_without_rows_is_nothing_only_when_all_was_read},
            {"a_joined_list_that_was_cut_says_that_there_are_more", t_a_joined_list_that_was_cut_says_that_there_are_more},
            {"rows_with_buttons_have_ids_of_their_own", t_rows_with_buttons_have_ids_of_their_own})
