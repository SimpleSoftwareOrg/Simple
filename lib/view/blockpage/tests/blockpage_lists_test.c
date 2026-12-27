#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"

enum { LISTS_WORDS_BYTES = 40 };

static core_str_t lists_str(const char *words) {
    return core_str_from_cstr(words);
}

static void t_a_longer_list_offers_the_next_rows(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->count = 40;
    kit->rows.cut = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/rows")), 40);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/next/0/words"), "Show the next 40");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/next/0/list"), "b1");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/next/0/after"), "n39");
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/more/0/note")), 0);
    CHECK(test, blockpage_kit_shows(kit, "\"id\":\"_next\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"_next__t\","
                                         "\"action\":{\"event\":{\"name\":\"_next\",\"context\":"
                                         "{\"list\":{\"@path\":\"list\"},\"after\":{\"@path\":\"after\"}}}}"));
    kit->page.next_answered = false;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/words"), "There are more nights. Ask Claude for the whole list.");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/note/0/words"), "There are more nights. Ask Claude for the whole list.");
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/more/0/next")), 0);
    kit->rows.cut = false;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/more")), 0);
}

static void t_a_known_rest_is_said_as_a_number(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->count = 5;
    kit->rows.cut = true;
    kit->rows.rest = 17;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/next/0/words"), "Show 17 more");
    kit->rows.rest = 1;
    kit->page.next_answered = false;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/words"), "1 more night. Ask Claude for the whole list.");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/note/0/words"), "1 more night. Ask Claude for the whole list.");
}

static void t_rows_left_out_here_count_with_the_rest(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(12);
    kit->rows.cut = true;
    kit->rows.rest = 60;
    kit->count = 40;
    CHECK(test, blockpage_kit_write(kit));
    size_t shown = json_len(blockpage_kit_at(kit, "b1/nights/rows"));
    CHECK(test, shown < 40);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/next/0/words"), "Show the next 40");
}

static void t_more_button_counts_zero_one_two_twelve_forty_and_forty_one(ctest_t *test) {
    static const struct {
        uint32_t rest;
        const char *words;
    } cases[] = {{1, "Show 1 more"}, {2, "Show 2 more"}, {12, "Show 12 more"}, {40, "Show 40 more"}, {41, "Show the next 40"}};
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->count = 5;
    kit->rows.cut = false;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/more")), 0);
    kit->rows.cut = true;
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        kit->rows.rest = cases[index].rest;
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/next/0/words"), cases[index].words);
        CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/next/0/list"), "b1");
        CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/next/0/after"), "n4");
    }
}

static void t_an_id_that_fits_no_address_has_no_button(ctest_t *test) {
    static const char *const odd[] = {"n:#", "n/#", "n #", "n#?", "n#&", "n#%", "caf\xc3\xa9#",
                                      "n0123456789012345678901234567890123456789012345678901234567890123#"};
    for (size_t index = 0; index < sizeof odd / sizeof odd[0]; index++) {
        char unit[256];
        blockpage_kit *kit = blockpage_kit_begin(1);
        CHECK(test, snprintf(unit, sizeof unit, "{\"id\":\"%s\",\"title\":\"Night #\"}", odd[index]) > 0);
        kit->unit = unit;
        kit->count = 5;
        kit->rows.cut = true;
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/rows")), 5);
        CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/words"), "There are more nights. Ask Claude for the whole list.");
        CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/more/0/next")), 0);
    }
}

static void t_a_list_of_forty_one_rows_could_not_be_read(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->count = 41;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/rows")), 0);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/_state")), 1);
}

static void t_a_list_that_starts_later_says_where(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(2);
    kit->rows.before = 8;
    kit->changed = 1;
    kit->count = 3;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "b2__list"), "b2__list__head b2__list__rows b2__list__more");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "b1__list"), "b1__list__head b1__list__rows b1__list__more");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/nights/head/0/words"), "You see 9 to 11 of 11.");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/nights/head/0/first/0/list"), "b2");
    CHECK(test, blockpage_kit_shows(kit, "{\"name\":\"_first\",\"context\":{\"list\":{\"@path\":\"list\"}"));
    kit->rows.before = 0;
    kit->rows.gone = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/nights/head/0/words"),
                 "This list has changed, so it starts at the first one again. You see 1 to 3 of 3.");
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b2/nights/head/0/first")), 0);
}

static void t_the_next_rows_do_not_change_the_page(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(2);
    CHECK(test, blockpage_kit_write(kit));
    const char *stamp = blockpage_kit_stamp();
    CHECK_EQ_U64(test, json_type(blockpage_kit_at(kit, "b2/nights/head")), JSON_ARRAY);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b2/nights/head")), 0);
    kit->rows.before = 8;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_stamp(), stamp);
    kit->rows.before = 0;
    kit->rows.gone = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_stamp(), stamp);
}

static void t_pictures_are_counted_over_the_whole_page(ctest_t *test) {
    static const char picture[] = "{\"id\":\"n#\",\"title\":\"Night #\",\"pictures\":[{\"picture\":\"a\"}],\"picture_note\":[]}";
    blockpage_kit *kit = blockpage_kit_begin(3);
    kit->unit = picture;
    kit->documents[1] = kit->documents[0];
    kit->count = 5;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b2/nights/rows/4/pictures")), 1);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b3/nights/rows/1/pictures")), 1);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b3/nights/rows/2/pictures")), 0);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b3/nights/rows/2/picture_note/0/text"), "Its picture is shown when you open it.");
}

static void lists_notes(blockpage_kit *kit, uint32_t count) {
    static const char *const names[] = {"alerts", "try", "changed", "unsure", "unseen", "signs", "more"};
    for (uint32_t index = 0; index < BLOCKPAGE_KIT_NOTES; index++) {
        kit->notes[index] = (blockpage_note){.name = lists_str(names[index]), .words = lists_str("Something stands here.")};
    }
    kit->page.note_count = count;
}

static void t_a_note_has_up_to_two_buttons(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    lists_notes(kit, 2);
    kit->notes[0].warns = true;
    kit->notes[0].buttons[0] = (blockpage_button){.words = lists_str("Show"), .action = lists_str("alerts.show")};
    kit->notes[0].buttons[1] = (blockpage_button){.words = lists_str("Later"), .action = lists_str("alerts.later")};
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/notes/0/warns")), 1);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/notes/1/warns")), 0);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/notes/0/buttons/1/press"), "alerts.later");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/notes/0/buttons/1/note"), "alerts");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/notes/0/buttons/1/words"), "Later");
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/notes/1/buttons")), 0);
    CHECK(test, blockpage_kit_shows(kit, "{\"name\":\"_note\",\"context\":{\"note\":{\"@path\":\"note\"},\"press\":{\"@path\":\"press\"}}}"));
}

static void t_a_seventh_note_is_left_out_with_a_word(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    lists_notes(kit, 6);
    CHECK(test, blockpage_kit_write(kit) && json_len(blockpage_kit_at(kit, "_/notes")) == 6);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/quiet")), 0);
    kit->page.note_count = 7;
    CHECK(test, blockpage_kit_write(kit) && json_len(blockpage_kit_at(kit, "_/notes")) == 6);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "Left out here: 1 note.");
}

static void t_a_note_that_is_not_sound_leaves_the_page_whole(ctest_t *test) {
    static const blockpage_note wrong[] = {
        {.name = {"Try", 3}, .words = {"Words", 5}},
        {.name = {"alerts", 6}, .words = {"Words", 5}},
        {.name = {"try", 3}},
        {.name = {"try", 3}, .words = {"\n", 1}},
    };
    static const blockpage_button silent[] = {
        {.words = {"Show", 4}}, {.action = {"show", 4}}, {.words = {"Show", 4}, .action = {"Show it", 7}}, {.words = {"\t", 1}, .action = {"show", 4}}};
    for (size_t index = 0; index < 4; index++) {
        blockpage_kit *kit = blockpage_kit_begin(1);
        lists_notes(kit, 3);
        kit->notes[1] = wrong[index];
        CHECK(test, blockpage_kit_write(kit) && json_len(blockpage_kit_at(kit, "_/notes")) == 2);
        CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "Left out here: 1 note.");
        lists_notes(kit, 2);
        kit->notes[1].buttons[0] = silent[index];
        kit->notes[1].buttons[1] = (blockpage_button){.words = lists_str("La\nter"), .action = lists_str("later")};
        CHECK(test, blockpage_kit_write(kit) && json_len(blockpage_kit_at(kit, "_/notes/1/buttons")) == 1);
        CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/notes/1/buttons/0/words"), "La ter");
        CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "Left out here: 1 button.");
    }
}

static core_str_t lists_long(size_t bytes) {
    static char words[600];
    memset(words, 'a', sizeof words);
    return (core_str_t){.ptr = words, .len = bytes};
}

static void t_the_words_of_a_note_have_their_limits(ctest_t *test) {
    static const struct {
        size_t name;
        size_t words;
        size_t action;
        size_t notes;
        size_t buttons;
        const char *end;
    } cases[] = {{32, 512, 64, 1, 1, "aa"}, {33, 512, 64, 0, 0, ""}, {32, 513, 64, 1, 1, "\u2026"}, {32, 512, 65, 1, 0, "aa"}};
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        blockpage_kit *kit = blockpage_kit_begin(1);
        kit->notes[0] = (blockpage_note){.name = lists_long(cases[index].name), .words = lists_long(cases[index].words)};
        kit->notes[0].buttons[0] = (blockpage_button){.words = lists_str("Show"), .action = lists_long(cases[index].action)};
        kit->page.note_count = 1;
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/notes")), cases[index].notes);
        CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/notes/0/buttons")), cases[index].buttons);
        const char *words = blockpage_kit_words(kit, "_/notes/0/words");
        CHECK_EQ_U64(test, strlen(words), cases[index].notes * 512);
        CHECK_EQ_STR(test, words + strlen(words) - strlen(cases[index].end), cases[index].end);
    }
}

static void t_a_line_break_in_a_note_is_a_space(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    lists_notes(kit, 1);
    kit->notes[0].words = lists_str("Something\r\nstands\u202e here.");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/notes/0/words"), "Something stands here.");
}

static void t_the_second_list_of_a_block_has_a_name_of_its_own(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(2);
    kit->rows.cut = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/nights/more/0/next/0/list"), "b2");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/shifts/more/0/next/0/list"), "b2_shifts");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/shifts/more/0/next/0/after"), "n1");
    kit->rows.many = (core_str_t){0};
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/shifts/more/0/next/0/list"), "b2");
}

static void t_a_list_nobody_can_go_on_with_has_no_button(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(2);
    kit->rows.cut = true;
    kit->blocks[1].ends_here = 1;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/more/0/next")), 1);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b2/nights/more/0/next")), 0);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/nights/more/0/words"), "There are more nights. Ask Claude for the whole list.");
}

static void t_a_list_made_shorter_goes_on_though_its_end_is_here(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(12);
    kit->rows.cut = true;
    kit->count = 40;
    for (uint32_t index = 0; index < 12; index++) kit->blocks[index].ends_here = 1;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, kit->turns > 0 && json_len(blockpage_kit_at(kit, "b1/nights/rows")) < 40);
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/more/0/next")), 1);
}

CTEST_SUITE("blockpage_lists", {"a_list_nobody_can_go_on_with_has_no_button", t_a_list_nobody_can_go_on_with_has_no_button},
            {"a_known_rest_is_said_as_a_number", t_a_known_rest_is_said_as_a_number},
            {"more_button_counts_zero_one_two_twelve_forty_and_forty_one", t_more_button_counts_zero_one_two_twelve_forty_and_forty_one},
            {"rows_left_out_here_count_with_the_rest", t_rows_left_out_here_count_with_the_rest},
            {"a_longer_list_offers_the_next_rows", t_a_longer_list_offers_the_next_rows},
            {"an_id_that_fits_no_address_has_no_button", t_an_id_that_fits_no_address_has_no_button},
            {"a_list_of_forty_one_rows_could_not_be_read", t_a_list_of_forty_one_rows_could_not_be_read},
            {"a_list_that_starts_later_says_where", t_a_list_that_starts_later_says_where},
            {"the_next_rows_do_not_change_the_page", t_the_next_rows_do_not_change_the_page},
            {"pictures_are_counted_over_the_whole_page", t_pictures_are_counted_over_the_whole_page},
            {"a_note_has_up_to_two_buttons", t_a_note_has_up_to_two_buttons},
            {"a_seventh_note_is_left_out_with_a_word", t_a_seventh_note_is_left_out_with_a_word},
            {"the_words_of_a_note_have_their_limits", t_the_words_of_a_note_have_their_limits},
            {"a_line_break_in_a_note_is_a_space", t_a_line_break_in_a_note_is_a_space},
            {"a_note_that_is_not_sound_leaves_the_page_whole", t_a_note_that_is_not_sound_leaves_the_page_whole},
            {"the_second_list_of_a_block_has_a_name_of_its_own", t_the_second_list_of_a_block_has_a_name_of_its_own},
            {"a_list_made_shorter_goes_on_though_its_end_is_here", t_a_list_made_shorter_goes_on_though_its_end_is_here})
