#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"

static core_str_t lists_str(const char *words) {
    return core_str_from_cstr(words);
}

static void t_a_longer_list_offers_the_next_rows(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->count = 40;
    kit->rows.cut = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/rows")), 40);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/words"), "More nights.");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/next/0/block"), "b1");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/next/0/source"), "nights");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/next/0/after"), "n39");
    CHECK(test, blockpage_kit_shows(kit, "{\"name\":\"_next\",\"context\":{\"block\":{\"@path\":\"block\"}"));
    kit->page.next_answered = false;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/nights/more/0/words"), "More nights. Ask Claude for the whole list.");
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/more/0/next")), 0);
    kit->rows.cut = false;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "b1/nights/more")), 0);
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
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/nights/head/0/first/0/block"), "b2");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "b2/nights/head/0/first/0/source"), "nights");
    CHECK(test, blockpage_kit_shows(kit, "{\"name\":\"_first\",\"context\":{\"block\":{\"@path\":\"block\"}"));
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

static void t_six_notes_stand_and_seven_do_not(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    lists_notes(kit, 6);
    CHECK(test, blockpage_kit_write(kit) && json_len(blockpage_kit_at(kit, "_/notes")) == 6);
    kit->page.note_count = 7;
    CHECK(test, !blockpage_kit_write(kit));
}

static void t_a_note_that_says_nothing_or_presses_nothing_is_refused(ctest_t *test) {
    static const blockpage_note wrong[] = {
        {.name = {"Try", 3}, .words = {"Words", 5}},
        {.name = {"alerts", 6}, .words = {"Words", 5}},
        {.name = {"try", 3}},
        {.name = {"try", 3}, .words = {"Words", 5}, .buttons = {{.words = {"Show", 4}}}},
        {.name = {"try", 3}, .words = {"Words", 5}, .buttons = {{.action = {"show", 4}}}},
        {.name = {"try", 3}, .words = {"Words", 5}, .buttons = {{.words = {"Show", 4}, .action = {"Show it", 7}}}},
        {.name = {"try", 3}, .words = {"Words", 5}, .buttons = {{.words = {0}}, {.words = {"Show", 4}, .action = {"show", 4}}}},
    };
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) {
        blockpage_kit *kit = blockpage_kit_begin(1);
        lists_notes(kit, 2);
        CHECK(test, blockpage_kit_write(kit));
        kit->notes[1] = wrong[index];
        CHECK(test, !blockpage_kit_write(kit));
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
        bool stands;
    } cases[] = {{32, 512, 64, true}, {33, 512, 64, false}, {32, 513, 64, false}, {32, 512, 65, false}};
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        blockpage_kit *kit = blockpage_kit_begin(1);
        kit->notes[0] = (blockpage_note){.name = lists_long(cases[index].name), .words = lists_long(cases[index].words)};
        kit->notes[0].buttons[0] = (blockpage_button){.words = lists_str("Show"), .action = lists_long(cases[index].action)};
        kit->page.note_count = 1;
        CHECK(test, blockpage_kit_write(kit) == cases[index].stands);
    }
}

CTEST_SUITE("blockpage_lists", {"a_longer_list_offers_the_next_rows", t_a_longer_list_offers_the_next_rows},
            {"a_list_of_forty_one_rows_could_not_be_read", t_a_list_of_forty_one_rows_could_not_be_read},
            {"a_list_that_starts_later_says_where", t_a_list_that_starts_later_says_where},
            {"the_next_rows_do_not_change_the_page", t_the_next_rows_do_not_change_the_page},
            {"pictures_are_counted_over_the_whole_page", t_pictures_are_counted_over_the_whole_page},
            {"a_note_has_up_to_two_buttons", t_a_note_has_up_to_two_buttons},
            {"six_notes_stand_and_seven_do_not", t_six_notes_stand_and_seven_do_not},
            {"the_words_of_a_note_have_their_limits", t_the_words_of_a_note_have_their_limits},
            {"a_note_that_says_nothing_or_presses_nothing_is_refused", t_a_note_that_says_nothing_or_presses_nothing_is_refused})
