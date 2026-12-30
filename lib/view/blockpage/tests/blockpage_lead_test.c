#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screenframe/tests/screenframe_page_kit.h"

enum { LEAD_SCRATCH = 1048576, LEAD_READ = 8388608, LEAD_DOC = 8192, LEAD_HOLD = 128 };

static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char lead_scratch_bytes[LEAD_SCRATCH];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char lead_read_bytes[LEAD_READ];
static char lead_lines[BLOCKPAGE_BUFFER_BYTES];
static char lead_plain_lines[BLOCKPAGE_BUFFER_BYTES];
static char lead_hold_surface[BLOCKPAGE_KEY];
static char lead_hold_stamp[BLOCKPAGE_STAMP + 1];
static char lead_doc_two[LEAD_DOC];
static blockpage lead_build;
static blockpage_page lead_page;
static blockpage_block lead_block;
static screenframe_source lead_sources[2];

static core_str_t lead_str(const char *words) {
    return core_str_from_cstr(words);
}

static bool lead_part_is(const blockpage_kit *kit, const char *name, const char *key, const char *word) {
    return core_str_eq(blockpage_kit_setting(kit, name, key), lead_str(word));
}

static blockpage_kit *lead_kit(uint32_t blocks, uint32_t rows, bool quiet) {
    blockpage_kit *kit = blockpage_kit_begin(blocks);
    for (uint32_t index = 0; index < blocks; index++) {
        kit->blocks[index].card = true;
        kit->blocks[index].quiet = quiet ? BLOCKPAGE_QUIET_NAMED : 0;
        kit->blocks[index].leads[0] = lead_str("change not in the till yet");
        kit->blocks[index].leads[1] = lead_str("changes not in the till yet");
    }
    kit->count = rows;
    if (rows == 0) kit->rows.state = SCREENFRAME_NONE;
    return kit;
}

static bool lead_two_sources(uint32_t first_count, screenframe_state first_state, uint32_t second_count, screenframe_state second_state) {
    core_arena_t scratch;
    core_arena_t read_arena;
    core_buf_t lines;
    const char *made = screendoc_kit_small("\"nights\":{\"read\":\"diary.upcoming\"},\"shifts\":{\"read\":\"rota.mine\"}", blockpage_kit_two);
    memcpy(lead_doc_two, made, strlen(made) + 1);
    if (page_kit_begin(lead_doc_two) == NULL) return false;
    lead_page = (blockpage_page){.title = lead_str("Bar"), .route = lead_str("/bar"), .person = lead_str("Ash"), .block_count = 1};
    lead_sources[0] = (screenframe_source){
        .name = lead_str("groups"), .calm = lead_str("No group waits."), .state = (uint8_t)first_state,
        .rows = first_state == SCREENFRAME_ROWS ? page_kit_rows("{\"id\":\"g#\",\"title\":\"G\",\"day_words\":\"F\"}", 0, first_count) : NULL};
    lead_sources[1] = (screenframe_source){
        .name = lead_str("changes"), .calm = lead_str("No change waits."), .state = (uint8_t)second_state,
        .rows = second_state == SCREENFRAME_ROWS ? page_kit_rows("{\"id\":\"c#\",\"position\":\"P\"}", 0, second_count) : NULL};
    lead_block = (blockpage_block){.doc = screendoc_kit_read(), .sources = lead_sources, .source_count = 2, .key = lead_str("b24"),
                                   .title = lead_str("Waiting for the till"), .card = true, .counts = true,
                                   .leads = {lead_str("change not in the till yet"), lead_str("changes not in the till yet")}};
    (void)core_arena_init(&scratch, lead_scratch_bytes, sizeof lead_scratch_bytes);
    (void)core_buf_init(&lines, lead_lines, sizeof lead_lines);
    if (!blockpage_open(&lead_build, &lead_page) || !blockpage_put(&lead_build, 0, &lead_block, &scratch)) return false;
    blockpage_end end = blockpage_close(&lead_build, &lines, &scratch);
    screenframe_room room;
    (void)core_arena_init(&read_arena, lead_read_bytes, sizeof lead_read_bytes);
    return end.verdict == BLOCKPAGE_FITS && screenframe_room_of(&room, core_buf_str(&lines), &read_arena) &&
           screenframe_room_enough(&room) && screenframe_room_at_once(&room);
}

static bool lead_lines_have(const char *words) {
    return strstr(lead_lines, words) != NULL;
}

static void t_four_changes_of_two_sources_make_one_number(ctest_t *test) {
    CHECK(test, lead_two_sources(1, SCREENFRAME_ROWS, 3, SCREENFRAME_ROWS));
    CHECK(test, lead_lines_have("\"_lead\":[{\"text\":\"# 4 changes not in the till yet\"}]"));
    CHECK(test, lead_lines_have("\"_tone\":\"warning\""));
    CHECK(test, lead_lines_have("\"_heads\":[]") && lead_lines_have("\"_boxes\":[{}]"));
    CHECK(test, lead_lines_have("\"_calm\":[]") && !lead_lines_have("_count"));
}

static void t_one_change_takes_the_word_for_one(ctest_t *test) {
    blockpage_kit *kit = lead_kit(1, 1, false);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_lead/0/text"), "# 1 change not in the till yet");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_tone"), "warning");
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/_heads")), 0);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/_boxes")), 1);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/_calm")), 0);
}

static void t_a_cut_list_with_a_known_rest_says_the_whole_number(ctest_t *test) {
    blockpage_kit *kit = lead_kit(1, 5, false);
    kit->rows.cut = true;
    kit->rows.rest = 6;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_lead/0/text"), "# 11 changes not in the till yet");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_tone"), "warning");
}

static void t_a_cut_list_without_a_known_rest_says_more_than(ctest_t *test) {
    blockpage_kit *kit = lead_kit(1, 5, false);
    kit->rows.cut = true;
    kit->rows.rest = 0;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_lead/0/text"), "# More than 5 changes not in the till yet");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_tone"), "warning");
}

static void t_the_next_rows_keep_the_same_number(ctest_t *test) {
    blockpage_kit *kit = lead_kit(1, 5, false);
    kit->rows.before = 5;
    kit->rows.cut = true;
    kit->rows.rest = 1;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_lead/0/text"), "# 11 changes not in the till yet");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_tone"), "warning");
}

static void lead_check_case_three(ctest_t *test) {
    CHECK(test, lead_lines_have("\"_lead\":[]"));
    CHECK(test, lead_lines_have("\"_tone\":\"\""));
    CHECK(test, lead_lines_have("\"_heads\":[{}]"));
    CHECK(test, lead_lines_have("\"_boxes\":[{}]"));
}

static void t_a_failed_source_leaves_no_number_and_no_yellow(ctest_t *test) {
    CHECK(test, lead_two_sources(2, SCREENFRAME_ROWS, 0, SCREENFRAME_FAILED));
    lead_check_case_three(test);
    CHECK(test, lead_lines_have("\"_calm\":[]"));
    CHECK(test, !lead_lines_have("\"# 0 "));
    CHECK(test, !lead_lines_have("\"# 2 "));
    CHECK(test, lead_two_sources(2, SCREENFRAME_ROWS, 0, SCREENFRAME_DENIED));
    lead_check_case_three(test);
}

static void t_nothing_waits_leaves_no_card(ctest_t *test) {
    CHECK(test, lead_two_sources(0, SCREENFRAME_NONE, 0, SCREENFRAME_NONE));
    CHECK(test, lead_lines_have("\"_lead\":[]") && lead_lines_have("\"_boxes\":[]"));
    CHECK(test, lead_lines_have("\"_heads\":[]") && lead_lines_have("\"_tone\":\"\""));
    CHECK(test, lead_lines_have("\"_calm\":[{\"text\":\"No group waits.\"}]"));
}

static void t_a_quiet_leading_block_with_nothing_is_not_drawn(ctest_t *test) {
    blockpage_kit *kit = lead_kit(1, 0, true);
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, lead_part_is(kit, "_b1", "component", "Column"));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/_seen")), 0);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/_lead")), 0);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/_boxes")), 0);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_tone"), "");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "Nothing now: Coming nights.");
}

static void t_a_denied_leading_block_looks_as_today(ctest_t *test) {
    blockpage_kit *kit = lead_kit(1, 2, false);
    kit->denied = 1;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, lead_part_is(kit, "_b1", "component", "Card") && lead_part_is(kit, "_b1", "child", "_b1__in"));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1__in"), "_b1__title _b1__state");
    CHECK(test, blockpage_kit_part(kit, "_b1__lead") == NULL && !blockpage_kit_shows(kit, "\"juiTone\":\"warning\""));
    CHECK(test, !blockpage_kit_shows(kit, "_tone"));
}

static void t_a_folded_leading_block_looks_as_today(ctest_t *test) {
    blockpage_kit *kit = lead_kit(1, 2, false);
    kit->blocks[0].folded = true;
    kit->blocks[0].line = lead_str("2 changes waiting");
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, lead_part_is(kit, "_b1", "component", "Card") && lead_part_is(kit, "_b1", "child", "_b1__in"));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_b1__in"), "_b1__line");
    CHECK(test, blockpage_kit_part(kit, "_b1__lead") == NULL && !blockpage_kit_shows(kit, "\"juiTone\":\"warning\""));
    CHECK(test, !blockpage_kit_shows(kit, "_tone"));
}

static bool lead_hold(blockpage_kit *kit) {
    const screenframe_held *room = &blockpage_kit_build()->room;
    size_t name_len = strlen(blockpage_kit_build()->surface);
    if (name_len >= sizeof lead_hold_surface) return false;
    memcpy(lead_hold_surface, blockpage_kit_build()->surface, name_len + 1);
    memcpy(lead_hold_stamp, blockpage_kit_stamp(), BLOCKPAGE_STAMP + 1);
    kit->page.surfaces[0] = lead_str(lead_hold_surface);
    kit->page.held[0] = *room;
    kit->page.surface_count = 1;
    kit->page.same = 1;
    kit->page.stamp = lead_str(lead_hold_stamp);
    return true;
}

static void t_the_stamp_stays_from_four_to_none(ctest_t *test) {
    blockpage_kit *kit = lead_kit(1, 4, false);
    CHECK(test, blockpage_kit_write(kit));
    const char *stamp = blockpage_kit_stamp();
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_lead/0/text"), "# 4 changes not in the till yet");
    CHECK(test, lead_hold(kit));
    kit->count = 3;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_stamp(), stamp);
    CHECK_EQ_U64(test, blockpage_kit_build()->how, SCREENFRAME_STAY);
    CHECK(test, lead_hold(kit));
    kit->count = 0;
    kit->rows.state = SCREENFRAME_NONE;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_stamp(), stamp);
    CHECK_EQ_U64(test, blockpage_kit_build()->how, SCREENFRAME_STAY);
}

static void t_two_leading_blocks_have_ids_of_their_own(ctest_t *test) {
    blockpage_kit *kit = lead_kit(2, 2, false);
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_part(kit, "_b1__lead") != NULL && blockpage_kit_part(kit, "_b2__lead") != NULL);
    CHECK(test, blockpage_kit_part(kit, "_b1__card") != NULL && blockpage_kit_part(kit, "_b2__card") != NULL);
    CHECK(test, blockpage_kit_part(kit, "_b2__rule") == NULL && blockpage_kit_part(kit, "_b2__ruled") == NULL);
}

static void t_a_block_without_leads_keeps_every_byte(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->blocks[0].card = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, !blockpage_kit_shows(kit, "_lead") && !blockpage_kit_shows(kit, "_tone"));
    kit = blockpage_kit_begin(1);
    kit->blocks[0].card = true;
    kit->blocks[0].self_titled = true;
    CHECK(test, blockpage_kit_write(kit));
    memcpy(lead_plain_lines, kit->lines, strlen(kit->lines) + 1);
    kit = blockpage_kit_begin(1);
    kit->blocks[0].card = true;
    kit->blocks[0].self_titled = true;
    kit->blocks[0].leads[0] = lead_str("item waits");
    kit->blocks[0].leads[1] = lead_str("items wait");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, kit->lines, lead_plain_lines);
    kit = blockpage_kit_begin(1);
    CHECK(test, blockpage_kit_write(kit));
    memcpy(lead_plain_lines, kit->lines, strlen(kit->lines) + 1);
    kit = blockpage_kit_begin(1);
    kit->blocks[0].leads[0] = lead_str("item waits");
    kit->blocks[0].leads[1] = lead_str("items wait");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, kit->lines, lead_plain_lines);
}

CTEST_SUITE("blockpage_lead", {"four_changes_of_two_sources_make_one_number", t_four_changes_of_two_sources_make_one_number},
            {"one_change_takes_the_word_for_one", t_one_change_takes_the_word_for_one},
            {"a_cut_list_with_a_known_rest_says_the_whole_number", t_a_cut_list_with_a_known_rest_says_the_whole_number},
            {"a_cut_list_without_a_known_rest_says_more_than", t_a_cut_list_without_a_known_rest_says_more_than},
            {"the_next_rows_keep_the_same_number", t_the_next_rows_keep_the_same_number},
            {"a_failed_source_leaves_no_number_and_no_yellow", t_a_failed_source_leaves_no_number_and_no_yellow},
            {"nothing_waits_leaves_no_card", t_nothing_waits_leaves_no_card},
            {"a_quiet_leading_block_with_nothing_is_not_drawn", t_a_quiet_leading_block_with_nothing_is_not_drawn},
            {"a_denied_leading_block_looks_as_today", t_a_denied_leading_block_looks_as_today},
            {"a_folded_leading_block_looks_as_today", t_a_folded_leading_block_looks_as_today},
            {"the_stamp_stays_from_four_to_none", t_the_stamp_stays_from_four_to_none},
            {"two_leading_blocks_have_ids_of_their_own", t_two_leading_blocks_have_ids_of_their_own},
            {"a_block_without_leads_keeps_every_byte", t_a_block_without_leads_keeps_every_byte})
