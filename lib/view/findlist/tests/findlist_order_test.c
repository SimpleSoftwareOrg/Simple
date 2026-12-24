#include "ctest/ctest.h"
#include "lib/view/findlist/tests/findlist_kit.h"

enum { ORDER_ROWS = 5 };

static findlist_action order_actions[ORDER_ROWS];

static findlist_lists order_lists(const char *const *titles) {
    static const char *const names[ORDER_ROWS] = {"a0", "a1", "a2", "a3", "a4"};
    for (uint32_t index = 0; index < ORDER_ROWS; index++) {
        order_actions[index] =
            (findlist_action){.name = findlist_kit_text(names[index]), .title = findlist_kit_text(titles[index]), .right = FINDLIST_KIT_LEAD};
    }
    return findlist_kit_actions(order_actions, ORDER_ROWS);
}

static void t_whole_title_then_first_word_then_other_words(ctest_t *test) {
    static const char *const titles[ORDER_ROWS] = {"The run", "Run again", "Runs", "Run", "A run"};
    findlist_lists lists = order_lists(titles);
    CHECK(test, findlist_kit_find(&lists, "run"));
    CHECK_EQ_STR(test, findlist_kit_titles(ORDER_ROWS), "Run, Run again, Runs, The run, A run");
}

static void t_a_whole_title_has_the_same_words_and_no_more(ctest_t *test) {
    static const char *const titles[ORDER_ROWS] = {"Run it now", "Run its", "Run-it!", "Runs it", "It run"};
    findlist_lists lists = order_lists(titles);
    CHECK(test, findlist_kit_find(&lists, " RUN  it"));
    CHECK_EQ_STR(test, findlist_kit_titles(ORDER_ROWS), "Run-it!, Run it now, Run its, Runs it, It run");
    CHECK(test, findlist_kit_find(&lists, "run it it"));
    CHECK_EQ_STR(test, findlist_kit_titles(ORDER_ROWS), "Run it now, Run its, Run-it!, Runs it, It run");
}

static void t_the_first_typed_word_decides_what_the_first_word_is(ctest_t *test) {
    static const char *const titles[ORDER_ROWS] = {"Stop release", "Release stop", "Nothing", "Nothing", "Nothing"};
    findlist_lists lists = order_lists(titles);
    CHECK(test, findlist_kit_find(&lists, "rel st"));
    CHECK_EQ_STR(test, findlist_kit_titles(ORDER_ROWS), "Release stop, Stop release");
}

static void t_what_was_used_last_comes_first_among_equals(ctest_t *test) {
    static const char *const titles[ORDER_ROWS] = {"Run one", "Run two", "Run three", "Run", "A run"};
    core_str_t used[] = {findlist_kit_text("do a4"), findlist_kit_text("do a2"), findlist_kit_text("go a0"), findlist_kit_text("do a1")};
    findlist_lists lists = order_lists(titles);
    lists.used = used;
    lists.used_count = 4;
    CHECK(test, findlist_kit_find(&lists, "run"));
    CHECK_EQ_STR(test, findlist_kit_titles(ORDER_ROWS), "Run, Run three, Run two, Run one, A run");
}

static void t_the_last_of_thirty_two_used_still_counts(ctest_t *test) {
    static const char *const titles[ORDER_ROWS] = {"A run", "Run one", "Run two", "Run", "The run"};
    static core_str_t used[FINDLIST_USED_MAX];
    findlist_lists lists = order_lists(titles);
    used[0] = findlist_kit_text("do a0");
    used[FINDLIST_USED_MAX - 1] = findlist_kit_text("do a2");
    lists.used = used;
    lists.used_count = FINDLIST_USED_MAX;
    CHECK(test, findlist_kit_find(&lists, "run"));
    CHECK_EQ_STR(test, findlist_kit_titles(ORDER_ROWS), "Run, Run two, Run one, A run, The run");
}

static void t_groups_stand_in_one_order(ctest_t *test) {
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    lists.found = findlist_kit_hits();
    CHECK(test, findlist_kit_find(&lists, "release notes"));
    CHECK_EQ_STR(test, findlist_kit_titles(9), "Release notes, Request 214, Request 187");
    CHECK(test, findlist_kit_find(&lists, "release"));
    CHECK_EQ_STR(test, findlist_kit_titles(9),
                 "Release to everybody, Stop the release, Send the release back, Releases, Release notes, Request 214, Request 187");
    static const findlist_group groups[] = {FINDLIST_DO,     FINDLIST_DO,    FINDLIST_DO,   FINDLIST_GO_TO,
                                            FINDLIST_PANELS, FINDLIST_FOUND, FINDLIST_FOUND};
    for (uint32_t index = 0; index < findlist_kit_rows.count; index++) {
        CHECK_EQ_U64(test, findlist_kit_rows.rows[index].group, groups[index]);
        CHECK_EQ_U64(test, findlist_kit_rows.rows[index].source, groups[index]);
    }
}

static void t_a_row_carries_note_and_keys(ctest_t *test) {
    findlist_lists lists = findlist_kit_lists(&findlist_kit_lead);
    CHECK(test, findlist_kit_find(&lists, "releases"));
    CHECK(test, findlist_kit_is(findlist_kit_rows.rows[0].note, "3 today"));
    CHECK(test, findlist_kit_is(findlist_kit_rows.rows[0].name, "releases"));
    CHECK_EQ_U64(test, findlist_kit_rows.rows[0].number, 2);
    CHECK(test, findlist_kit_find(&lists, "stop rel"));
    CHECK(test, findlist_kit_is(findlist_kit_rows.rows[0].keys, "Ctrl+."));
    CHECK(test, !findlist_kit_rows.rows[0].grey);
}

CTEST_SUITE("findlist_order", {"whole_title_then_first_word_then_other_words", t_whole_title_then_first_word_then_other_words},
            {"a_whole_title_has_the_same_words_and_no_more", t_a_whole_title_has_the_same_words_and_no_more},
            {"the_first_typed_word_decides_what_the_first_word_is", t_the_first_typed_word_decides_what_the_first_word_is},
            {"what_was_used_last_comes_first_among_equals", t_what_was_used_last_comes_first_among_equals},
            {"the_last_of_thirty_two_used_still_counts", t_the_last_of_thirty_two_used_still_counts},
            {"groups_stand_in_one_order", t_groups_stand_in_one_order},
            {"a_row_carries_note_and_keys", t_a_row_carries_note_and_keys})
