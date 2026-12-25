#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/pageblocks/tests/pageblocks_kit.h"

static blocks_kit *rights_page(void) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_LOANS);
    blocks_kit_block(kit, PART_TEAM);
    blocks_kit_block(kit, PART_ALL);
    return kit;
}

static void t_a_read_the_person_may_not_do_is_never_asked(ctest_t *test) {
    blocks_kit *kit = rights_page();
    kit->reads[BLOCKS_DUTY].title = blocks_kit_mark;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 0);
    CHECK(test, blocks_kit_says("You do not have access to the duty list. An owner can give it to you: Linden."));
    CHECK(test, blocks_kit_says("Winter Hours") && !blocks_kit_leaks());
    blocks_kit_give(kit, BLOCKS_SHELVES);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 1);
    CHECK(test, blocks_kit_leaks());
}

static void t_a_joined_block_is_denied_as_a_whole(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_ALL);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DAYS].calls, 0);
    CHECK_EQ_U64(test, kit->steps, 3);
    CHECK(test, blocks_kit_says("All of it") && blocks_kit_says("You do not have access to all things."));
    CHECK(test, !blocks_kit_says("Winter Hours") && !blocks_kit_says("Nothing."));
}

static void t_a_denied_block_says_the_same_whatever_it_would_hold(ctest_t *test) {
    static char first[PAGEBLOCKS_LINES_BYTES];
    core_buf_t kept;
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_ALL);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, core_buf_init(&kept, first, sizeof first));
    core_buf_put_str(&kept, core_buf_str(&kit->lines));
    kit->reads[BLOCKS_DAYS].count = 0;
    kit->reads[BLOCKS_DUTY].state = PAGEBLOCKS_FAILED;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, blocks_kit_lines(), first);
}

static void t_a_folded_block_that_is_denied_shows_only_who_can_give_it(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_ALL);
    kit->blocks[0].folded = true;
    kit->blocks[0].line = core_str_from_cstr(blocks_kit_mark);
    kit->blocks[0].open = core_str_from_cstr("/loans");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_leaks() && blocks_kit_says("You do not have access to all things. An owner can give it to you: Linden."));
}

static void t_the_line_of_a_folded_block_stands_only_when_every_source_is_open(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_TEAM);
    kit->blocks[0].folded = true;
    kit->blocks[0].line = core_str_from_cstr(blocks_kit_mark);
    kit->blocks[0].open = core_str_from_cstr("/loans");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_leaks() && blocks_kit_says("\"_line\":\"Team\"") && blocks_kit_says("_go./loans"));
    blocks_kit_give(kit, BLOCKS_SHELVES);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_leaks());
    kit->bounds[PART_TEAM].part = NULL;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_leaks() && blocks_kit_says("Team: could not be shown just now."));
}

static void t_a_column_the_person_may_not_see_is_left_out_and_named(ctest_t *test) {
    blocks_kit *kit = rights_page();
    blocks_kit_block(kit, PART_WIDE);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Lantern Book") && !blocks_kit_says("\"fee\":") && !blocks_kit_says("12.34"));
    CHECK(test, !blocks_kit_says("Reader Moss") && !blocks_kit_says("\"readers\":"));
    CHECK_EQ_U64(test, blocks_kit_count("You do not have access to the money. An owner can give it to you: Linden."), 1);
    CHECK_EQ_U64(test, blocks_kit_count("You do not have access to the readers. An owner can give it to you: Linden."), 1);
    blocks_kit_give(kit, BLOCKS_MONEY);
    blocks_kit_give(kit, BLOCKS_READERS);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("\"fee\":\"12.34\u00a0\u20ac\"") && blocks_kit_says("Reader Moss"));
    CHECK(test, !blocks_kit_says("access to the money") && !blocks_kit_leaks());
}

static void t_a_missing_column_is_not_named_where_no_row_stands(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_LOANS);
    kit->reads[BLOCKS_LOANS].count = 0;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("No loans.") && !blocks_kit_says("access to the money"));
}

static void t_an_argument_the_person_may_not_use_denies_the_block(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_NIGHT);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 0);
    CHECK(test, blocks_kit_says("You do not have access to the shelves."));
    blocks_kit_give(kit, BLOCKS_SHELVES);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Lantern Book"));
}

static void t_an_argument_without_a_row_of_rights_denies_the_block(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    may_needs needs = *kit->rules.needs;
    blocks_kit_block(kit, PART_NIGHT);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    needs.argument_count = 1;
    kit->rules.needs = &needs;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls, 0);
    CHECK(test, blocks_kit_says("You do not have access to the shelves."));
}

static void t_the_length_of_a_closed_column_changes_nothing(ctest_t *test) {
    static char first[PAGEBLOCKS_LINES_BYTES];
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_WIDE);
    kit->reads[BLOCKS_LOANS].count = 40;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Lantern Book"));
    memcpy(first, blocks_kit_lines(), sizeof first);
    kit->reads[BLOCKS_LOANS].reader_repeat = 2900 / 11;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_STR(test, blocks_kit_lines(), first);
    blocks_kit_give(kit, BLOCKS_MONEY);
    blocks_kit_give(kit, BLOCKS_READERS);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("The loans could not be read just now."));
}

static void t_an_answer_that_holds_a_closed_column_is_not_whole(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_WIDE);
    kit->reads[BLOCKS_LOANS].careless = true;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("The loans could not be read just now.") && !blocks_kit_says("Lantern Book"));
}

static void t_a_right_that_has_ended_is_no_right(ctest_t *test) {
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_TEAM);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    kit->person.rights[0].until_s = kit->asking.now_s - 1;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 0);
}

static void t_a_value_out_of_a_closed_column_is_not_handed_on(ctest_t *test) {
    static screenblock_need classes[SCREENBLOCK_CLASSES];
    blocks_kit *kit = rights_page();
    for (uint32_t index = 0; index < SCREENBLOCK_CLASSES; index++) classes[index] = kit->rules.classes[index];
    classes[ROWS_CLASS_STAFF - 1] = classes[ROWS_CLASS_MONEY - 1];
    kit->rules.classes = classes;
    blocks_kit_give(kit, BLOCKS_SHELVES);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 0);
    CHECK(test, blocks_kit_says("You do not have access to the duty list."));
}

static void t_a_closed_column_of_one_source_denies_the_joined_block(ctest_t *test) {
    static screenblock_need classes[SCREENBLOCK_CLASSES];
    static face_source sources[2];
    static screenblock_drawn drawn;
    static pageblocks_part own;
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[PAGEBLOCKS_ARENA_BYTES];
    core_arena_t arena;
    blocks_kit *kit = blocks_kit_begin();
    blocks_kit_block(kit, PART_ALL);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    drawn = *blocks_kit_part(PART_ALL)->drawn;
    sources[0] = blocks_kit_part(PART_LOANS)->drawn->sources[0];
    sources[1] = drawn.sources[0];
    drawn.sources = sources;
    own = (pageblocks_part){.drawn = &drawn, .words = blocks_kit_part(PART_ALL)->words};
    CHECK(test, core_arena_init(&arena, bytes, sizeof bytes) && pageblocks_bind(&kit->bounds[PART_ALL], &own, &blocks_kit_documents, &arena));
    for (uint32_t index = 0; index < SCREENBLOCK_CLASSES; index++) classes[index] = kit->rules.classes[index];
    classes[ROWS_CLASS_GUEST - 1] = classes[ROWS_CLASS_MONEY - 1];
    classes[ROWS_CLASS_MONEY - 1] = classes[ROWS_CLASS_OPEN - 1];
    kit->rules.classes = classes;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_LOANS].calls + kit->reads[BLOCKS_DAYS].calls, 0);
    CHECK(test, blocks_kit_says("You do not have access to all things.") && !blocks_kit_says("Winter Hours"));
    blocks_kit_give(kit, BLOCKS_MONEY);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, blocks_kit_says("Winter Hours") && blocks_kit_says("Lantern Book"));
}

static void t_what_depends_on_a_denied_read_is_denied_with_it(ctest_t *test) {
    static may_need rows[4];
    static const may_need *const parts[] = {rows};
    blocks_kit *kit = blocks_kit_begin();
    may_needs needs = *kit->rules.needs;
    for (size_t index = 0; index < sizeof rows / sizeof rows[0]; index++) rows[index] = needs.parts[0][index];
    CHECK_EQ_STR(test, rows[1].action, "library.days");
    rows[1].kind = MAY_AREA;
    rows[1].term[0] = (may_term){.area = BLOCKS_MONEY, .level = MAY_SEE};
    needs.parts = parts;
    kit->rules.needs = &needs;
    blocks_kit_block(kit, PART_TEAM);
    blocks_kit_give(kit, BLOCKS_SHELVES);
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->steps, 3);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DAYS].calls + kit->reads[BLOCKS_DUTY].calls, 0);
    kit->blocks[0].folded = true;
    kit->blocks[0].line = core_str_from_cstr(blocks_kit_mark);
    kit->blocks[0].open = core_str_from_cstr("/loans");
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK(test, !blocks_kit_leaks() && blocks_kit_says("You do not have access to the days."));
}

static void t_a_read_that_denies_itself_is_a_denied_block(ctest_t *test) {
    blocks_kit *kit = rights_page();
    blocks_kit_give(kit, BLOCKS_SHELVES);
    kit->reads[BLOCKS_DAYS].state = PAGEBLOCKS_DENIED;
    CHECK_EQ_U64(test, blocks_kit_run(kit), PAGEBLOCKS_DONE);
    CHECK_EQ_U64(test, kit->reads[BLOCKS_DUTY].calls, 0);
    CHECK(test, blocks_kit_says("access to all things") && blocks_kit_says("access to the days") && blocks_kit_says("access to the duty list"));
    CHECK(test, blocks_kit_says("Lantern Book"));
}

CTEST_SUITE("pageblocks_rights", {"a_read_the_person_may_not_do_is_never_asked", t_a_read_the_person_may_not_do_is_never_asked},
            {"a_joined_block_is_denied_as_a_whole", t_a_joined_block_is_denied_as_a_whole},
            {"a_denied_block_says_the_same_whatever_it_would_hold", t_a_denied_block_says_the_same_whatever_it_would_hold},
            {"a_folded_block_that_is_denied_shows_only_who_can_give_it", t_a_folded_block_that_is_denied_shows_only_who_can_give_it},
            {"the_line_of_a_folded_block_stands_only_when_every_source_is_open", t_the_line_of_a_folded_block_stands_only_when_every_source_is_open},
            {"a_closed_column_of_one_source_denies_the_joined_block", t_a_closed_column_of_one_source_denies_the_joined_block},
            {"a_column_the_person_may_not_see_is_left_out_and_named", t_a_column_the_person_may_not_see_is_left_out_and_named},
            {"a_missing_column_is_not_named_where_no_row_stands", t_a_missing_column_is_not_named_where_no_row_stands},
            {"an_argument_the_person_may_not_use_denies_the_block", t_an_argument_the_person_may_not_use_denies_the_block},
            {"an_argument_without_a_row_of_rights_denies_the_block", t_an_argument_without_a_row_of_rights_denies_the_block},
            {"the_length_of_a_closed_column_changes_nothing", t_the_length_of_a_closed_column_changes_nothing},
            {"an_answer_that_holds_a_closed_column_is_not_whole", t_an_answer_that_holds_a_closed_column_is_not_whole},
            {"a_right_that_has_ended_is_no_right", t_a_right_that_has_ended_is_no_right},
            {"a_value_out_of_a_closed_column_is_not_handed_on", t_a_value_out_of_a_closed_column_is_not_handed_on},
            {"what_depends_on_a_denied_read_is_denied_with_it", t_what_depends_on_a_denied_read_is_denied_with_it},
            {"a_read_that_denies_itself_is_a_denied_block", t_a_read_that_denies_itself_is_a_denied_block})
