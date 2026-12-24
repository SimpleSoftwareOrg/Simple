#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/findlist/tests/findlist_kit.h"

enum { LIMITS_NAMES = FINDLIST_ACTIONS_MAX + 1, LIMITS_NAME = 4 };

static char limits_names[LIMITS_NAMES][LIMITS_NAME];
static findlist_action limits_actions[LIMITS_NAMES];
static findlist_place limits_places[LIMITS_NAMES];
static core_str_t limits_used[LIMITS_NAMES];

static findlist_lists limits_lists(size_t actions, size_t screens, size_t panels, size_t found) {
    static const char digits[] = "0123456789";
    for (uint32_t index = 0; index < LIMITS_NAMES; index++) {
        limits_names[index][0] = 'n';
        limits_names[index][1] = digits[index / 100u];
        limits_names[index][2] = digits[index / 10u % 10u];
        limits_names[index][3] = digits[index % 10u];
        core_str_t name = {.ptr = limits_names[index], .len = LIMITS_NAME};
        limits_actions[index] = (findlist_action){.name = name, .title = name, .right = FINDLIST_KIT_LEAD};
        limits_places[index] = (findlist_place){.name = name, .title = name};
        limits_used[index] = name;
    }
    findlist_lists lists = findlist_kit_actions(limits_actions, actions);
    lists.screens = (findlist_places){.rows = limits_places, .count = screens};
    lists.panels = (findlist_places){.rows = limits_places, .count = panels};
    lists.found = (findlist_places){.rows = limits_places, .count = found};
    lists.used = limits_used;
    return lists;
}

static uint32_t limits_in(uint32_t group) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < findlist_kit_rows.count; index++) count += findlist_kit_rows.rows[index].group == group ? 1u : 0u;
    return count;
}

static void limits_check(ctest_t *test, const findlist_lists *lists, bool fits) {
    CHECK(test, findlist_kit_find(lists, "n") == fits);
    CHECK(test, (findlist_kit_rows.count != 0) == fits);
    CHECK(test, (findlist_kit_choose(lists, "go n000").deed == FINDLIST_OPEN_SCREEN) == fits);
}

static void t_every_list_has_its_limit(ctest_t *test) {
    findlist_lists lists = limits_lists(200, 64, 64, 40);
    lists.used_count = 32;
    limits_check(test, &lists, true);
    lists.used_count = 33;
    limits_check(test, &lists, false);
    lists = limits_lists(201, 64, 64, 40);
    limits_check(test, &lists, false);
    lists = limits_lists(200, 65, 64, 40);
    limits_check(test, &lists, false);
    lists = limits_lists(200, 64, 65, 40);
    limits_check(test, &lists, false);
    lists = limits_lists(200, 64, 64, 41);
    limits_check(test, &lists, false);
}

static void t_sixty_rows_and_no_group_is_pushed_out(ctest_t *test) {
    findlist_lists lists = limits_lists(200, 64, 64, 40);
    CHECK(test, findlist_kit_find(&lists, "n"));
    CHECK_EQ_U64(test, findlist_kit_rows.count, 60);
    CHECK_EQ_U64(test, findlist_kit_rows.left_out, 308);
    for (uint32_t group = 0; group < FINDLIST_LAST; group++) CHECK_EQ_U64(test, limits_in(group), 15);
    CHECK(test, findlist_kit_is(findlist_kit_rows.rows[14].name, "n014"));
    CHECK(test, findlist_kit_is(findlist_kit_rows.rows[59].name, "n014"));
}

static void t_room_that_is_not_needed_goes_to_the_first_groups(ctest_t *test) {
    findlist_lists lists = limits_lists(200, 20, 3, 40);
    CHECK(test, findlist_kit_find(&lists, "n"));
    CHECK_EQ_U64(test, limits_in(FINDLIST_DO), 27);
    CHECK_EQ_U64(test, limits_in(FINDLIST_GO_TO), 15);
    CHECK_EQ_U64(test, limits_in(FINDLIST_PANELS), 3);
    CHECK_EQ_U64(test, limits_in(FINDLIST_FOUND), 15);
    CHECK_EQ_U64(test, findlist_kit_rows.left_out, 203);
    lists = limits_lists(20, 20, 3, 40);
    CHECK(test, findlist_kit_find(&lists, "n"));
    CHECK_EQ_U64(test, limits_in(FINDLIST_DO), 20);
    CHECK_EQ_U64(test, limits_in(FINDLIST_GO_TO), 20);
    CHECK_EQ_U64(test, limits_in(FINDLIST_FOUND), 17);
    CHECK_EQ_U64(test, findlist_kit_rows.left_out, 23);
}

static void t_sixty_closed_panels_before_the_first_letter(ctest_t *test) {
    findlist_lists lists = limits_lists(0, 0, 64, 0);
    CHECK(test, findlist_kit_find(&lists, ""));
    CHECK_EQ_U64(test, findlist_kit_rows.count, 60);
    CHECK_EQ_U64(test, findlist_kit_rows.left_out, 4);
}

static void t_the_last_of_two_hundred_actions_is_found(ctest_t *test) {
    findlist_lists lists = limits_lists(200, 0, 0, 0);
    CHECK(test, findlist_kit_find(&lists, "n199"));
    CHECK_EQ_STR(test, findlist_kit_titles(3), "n199");
    CHECK_EQ_U64(test, findlist_kit_rows.rows[0].number, 199);
}

static void t_a_typed_text_over_the_limit_leaves_only_the_finds(ctest_t *test) {
    static char typed[FINDLIST_TYPED_MAX + 2];
    findlist_lists lists = limits_lists(2, 2, 2, 2);
    memset(typed, ' ', FINDLIST_TYPED_MAX);
    typed[0] = 'n';
    CHECK(test, findlist_kit_find(&lists, typed));
    CHECK_EQ_U64(test, findlist_kit_rows.count, 8);
    typed[FINDLIST_TYPED_MAX] = ' ';
    CHECK(test, findlist_kit_find(&lists, typed));
    CHECK_EQ_U64(test, findlist_kit_rows.count, 2);
    CHECK_EQ_U64(test, limits_in(FINDLIST_FOUND), 2);
}

static void t_sixteen_typed_words_are_enough(ctest_t *test) {
    findlist_lists lists = limits_lists(1, 0, 0, 1);
    CHECK(test, findlist_kit_find(&lists, "n n n n n n n n n n n n n n n n"));
    CHECK_EQ_U64(test, findlist_kit_rows.count, 2);
    CHECK(test, findlist_kit_find(&lists, "n n n n n n n n n n n n n n n n n"));
    CHECK_EQ_U64(test, findlist_kit_rows.count, 1);
    CHECK_EQ_U64(test, limits_in(FINDLIST_FOUND), 1);
}

static uint64_t limits_read(const char *typed) {
    static const char title[] = "Send the request back";
    static const char words[] = "return reject refuse decline again repeat review";
    findlist_lists lists = limits_lists(200, 0, 0, 0);
    for (uint32_t index = 0; index < 200; index++) {
        limits_actions[index].title = findlist_kit_text(title);
        limits_actions[index].words = findlist_kit_text(words);
    }
    return findlist_kit_find(&lists, typed) ? findlist_kit_room.asked.read : 0;
}

static void t_more_typed_words_read_no_letter_twice(ctest_t *test) {
    const uint64_t all = 200u * (sizeof "Send the request back" + sizeof "return reject refuse decline again repeat review" - 2);
    CHECK_EQ_U64(test, limits_read("review"), all);
    CHECK_EQ_U64(test, findlist_kit_rows.count, 60);
    CHECK_EQ_U64(test, limits_read("review review review review review review review review review review review review review review review review"), all);
    CHECK_EQ_U64(test, findlist_kit_rows.count, 60);
    CHECK_EQ_U64(test, limits_read("review repeat again decline refuse reject return back request the send"), all);
    CHECK_EQ_U64(test, findlist_kit_rows.count, 60);
    CHECK_EQ_U64(test, limits_read("send"), 200u * 4u);
    CHECK_EQ_U64(test, limits_read("nothing"), all);
    CHECK_EQ_U64(test, findlist_kit_rows.count, 0);
}

static void t_the_longest_word_has_a_hundred_and_twenty_eight_letters(ctest_t *test) {
    static char typed[FINDLIST_TYPED_MAX + 1];
    findlist_lists lists = limits_lists(1, 0, 0, 0);
    for (uint32_t index = 0; index < FINDLIST_TYPED_MAX; index += 2) memcpy(typed + index, "\xC3\x9F", 2);
    limits_actions[0].title = findlist_kit_text(typed);
    CHECK(test, findlist_kit_find(&lists, typed));
    CHECK_EQ_U64(test, findlist_kit_rows.count, 1);
    CHECK_EQ_U64(test, findlist_kit_room.asked.read, 128);
}

CTEST_SUITE("findlist_limits", {"every_list_has_its_limit", t_every_list_has_its_limit},
            {"sixty_rows_and_no_group_is_pushed_out", t_sixty_rows_and_no_group_is_pushed_out},
            {"room_that_is_not_needed_goes_to_the_first_groups", t_room_that_is_not_needed_goes_to_the_first_groups},
            {"sixty_closed_panels_before_the_first_letter", t_sixty_closed_panels_before_the_first_letter},
            {"the_last_of_two_hundred_actions_is_found", t_the_last_of_two_hundred_actions_is_found},
            {"a_typed_text_over_the_limit_leaves_only_the_finds", t_a_typed_text_over_the_limit_leaves_only_the_finds},
            {"sixteen_typed_words_are_enough", t_sixteen_typed_words_are_enough},
            {"more_typed_words_read_no_letter_twice", t_more_typed_words_read_no_letter_twice},
            {"the_longest_word_has_a_hundred_and_twenty_eight_letters", t_the_longest_word_has_a_hundred_and_twenty_eight_letters})
