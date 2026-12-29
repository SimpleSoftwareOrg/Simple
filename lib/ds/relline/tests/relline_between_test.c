#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/relline/relline.h"
#include "lib/ds/relline/tests/relline_kit.h"

enum { ROOM = 64 };

static relline g_line;
static relline_landed g_rows[RELLINE_KIT_ROWS];
static relline_change g_gained[ROOM];
static relline_change g_lost[ROOM];
static relline_difference g_difference;

static const uint32_t g_nothing[] = {0};
static const uint32_t g_five_to_eight[] = {105, 106, 107, 108, 0};

static void set_room(uint32_t gained, uint32_t lost) {
    g_difference.gained = (relline_list){.rows = gained != 0 ? g_gained : NULL, .room = gained, .count = 1};
    g_difference.lost = (relline_list){.rows = lost != 0 ? g_lost : NULL, .room = lost, .count = 1};
}

static void begin(ctest_t *test) {
    relline_kit_rows(g_rows);
    set_room(ROOM, ROOM);
    CHECK(test, relline_kit_story(&g_line, g_rows));
}

static relline_rc between(uint32_t before, uint32_t after) {
    return relline_between(&g_line, before, after, &g_difference);
}

static bool differs(uint32_t before, uint32_t after, const uint32_t *gained, const uint32_t *lost) {
    if (between(before, after) != RELLINE_DONE) return false;
    return relline_kit_same(g_gained, g_difference.gained.count, gained) && relline_kit_same(g_lost, g_difference.lost.count, lost);
}

static bool is_refused(uint32_t before, uint32_t after, relline_rc wanted) {
    return between(before, after) == wanted && g_difference.gained.count == 0 && g_difference.lost.count == 0;
}

static void t_going_back_names_what_is_lost(ctest_t *test) {
    begin(test);
    CHECK(test, differs(2, 1, g_nothing, g_five_to_eight));
    CHECK(test, differs(5, 3, g_nothing, (const uint32_t[]){107, 108, 109, 111, 112, 105, 106, 0}));
}

static void t_going_forward_names_what_is_new(ctest_t *test) {
    begin(test);
    CHECK(test, differs(1, 2, g_five_to_eight, g_nothing));
    CHECK(test, differs(3, 5, (const uint32_t[]){107, 108, 109, 111, 112, 105, 106, 0}, g_nothing));
    CHECK(test, differs(1, 6, (const uint32_t[]){112, 110, 0}, g_nothing));
    CHECK(test, differs(5, 5, g_nothing, g_nothing));
}

static void t_two_branches_meet(ctest_t *test) {
    static const uint32_t repair[] = {110, 0};
    begin(test);
    CHECK(test, differs(2, 3, repair, g_five_to_eight));
    CHECK(test, differs(3, 2, g_five_to_eight, repair));
    CHECK(test, differs(4, 6, (const uint32_t[]){112, 0}, (const uint32_t[]){105, 106, 0}));
}

static void t_what_both_have_is_in_no_list(ctest_t *test) {
    static const uint32_t others[] = {109, 111, 112, 110, 0};
    begin(test);
    CHECK(test, differs(2, 5, others, g_nothing));
    CHECK(test, differs(5, 2, g_nothing, others));
}

static void t_the_meeting_place_may_be_forgotten(ctest_t *test) {
    begin(test);
    CHECK_EQ_U64(test, relline_forget(&g_line), RELLINE_DONE);
    CHECK(test, differs(2, 3, (const uint32_t[]){110, 0}, g_five_to_eight));
    CHECK(test, is_refused(1, 2, RELLINE_NO_SUCH_RELEASE));
}

static void t_a_release_on_the_way_must_be_kept(ctest_t *test) {
    static const uint32_t cuts[4][2] = {{0, 4}, {1, 6}, {2, 8}, {1, 10}};
    static const uint32_t later[] = {109, 110, 0};
    begin(test);
    (void)relline_begin(&g_line, 0);
    for (uint32_t index = 0; index < 4; index++) {
        relline_order order = relline_kit_order(g_rows, cuts[index][0], cuts[index][1], 0);
        CHECK_EQ_U64(test, relline_cut(&g_line, &order).rc, RELLINE_DONE);
    }
    (void)relline_forget(&g_line);
    CHECK(test, differs(3, 4, later, g_nothing));
    (void)relline_forget(&g_line);
    CHECK(test, is_refused(3, 4, RELLINE_NOT_KEPT));
    CHECK(test, is_refused(4, 3, RELLINE_NOT_KEPT));
    CHECK(test, differs(3, 3, g_nothing, g_nothing));
}

static void t_too_little_room_is_refused(ctest_t *test) {
    begin(test);
    set_room(3, 0);
    CHECK(test, is_refused(1, 2, RELLINE_NO_ROOM));
    set_room(4, 0);
    CHECK(test, differs(1, 2, g_five_to_eight, g_nothing));
    set_room(0, 3);
    CHECK(test, is_refused(2, 1, RELLINE_NO_ROOM));
    set_room(0, 4);
    CHECK(test, differs(2, 1, g_nothing, g_five_to_eight));
}

static void t_an_unknown_release_has_no_difference(ctest_t *test) {
    begin(test);
    CHECK(test, is_refused(0, 1, RELLINE_NO_SUCH_RELEASE));
    set_room(ROOM, ROOM);
    CHECK(test, is_refused(1, 7, RELLINE_NO_SUCH_RELEASE));
}

CTEST_SUITE("relline_between",
            {"going_back_names_what_is_lost", t_going_back_names_what_is_lost},
            {"going_forward_names_what_is_new", t_going_forward_names_what_is_new},
            {"two_branches_meet", t_two_branches_meet},
            {"what_both_have_is_in_no_list", t_what_both_have_is_in_no_list},
            {"the_meeting_place_may_be_forgotten", t_the_meeting_place_may_be_forgotten},
            {"a_release_on_the_way_must_be_kept", t_a_release_on_the_way_must_be_kept},
            {"too_little_room_is_refused", t_too_little_room_is_refused},
            {"an_unknown_release_has_no_difference", t_an_unknown_release_has_no_difference})
