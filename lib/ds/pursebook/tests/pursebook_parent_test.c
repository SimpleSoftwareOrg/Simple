#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/pursebook/pursebook.h"
#include "lib/ds/pursebook/tests/pursebook_kit.h"

enum { UNKNOWN = 99 };

static void t_the_parent_stops_the_child(ctest_t *test) {
    pursebook_kit_family(1000, 800);
    CHECK_EQ_U64(test, pursebook_kit_reserve(KIT_RUN, KIT_KEY, 700), PURSEBOOK_APPLIED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).reserved, 700);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_OTHER).own_room, 800);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_OTHER).room, 300);
    pursebook_kit_remember();
    CHECK_EQ_U64(test, pursebook_kit_reserve(KIT_RUN + 1, KIT_OTHER, 301), PURSEBOOK_PARENT_STOPS);
    CHECK_EQ_U64(test, pursebook_kit_reserve(KIT_RUN + 1, KIT_KEY, 101), PURSEBOOK_NO_ROOM);
    CHECK(test, pursebook_kit_unchanged());
    CHECK_EQ_U64(test, pursebook_kit_reserve(KIT_RUN + 1, KIT_OTHER, 300), PURSEBOOK_APPLIED);
}

static void t_a_parent_without_a_limit_stops_the_child(ctest_t *test) {
    pursebook *book = pursebook_kit_begin();
    pursebook_name(book, KIT_ABOVE, 0);
    pursebook_name(book, KIT_KEY, KIT_ABOVE);
    pursebook_kit_say(KIT_KEY, KIT_LIMIT, PURSEBOOK_MONTH, KIT_NOW);
    CHECK_EQ_U64(test, pursebook_kit_reserve(KIT_RUN, KIT_KEY, 1), PURSEBOOK_PARENT_STOPS);
}

static void t_uses_and_ends_reach_the_parent(ctest_t *test) {
    pursebook *book = pursebook_kit_family(1000, 800);
    pursebook_kit_reserve(KIT_RUN, KIT_KEY, 700);
    pursebook_kit_reserve(KIT_RUN + 1, KIT_OTHER, 200);
    pursebook_kit_use(KIT_RUN, 1, 50);
    pursebook_kit_use(KIT_RUN + 1, 1, 20);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).used, 70);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).reserved, 830);
    pursebook_release(book, KIT_RUN);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).reserved, 180);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).used, 70);
}

static void t_a_use_above_the_reservation_leaves_the_parent_open_while_it_fits(ctest_t *test) {
    pursebook_kit_family(1000, 800);
    pursebook_kit_reserve(KIT_RUN, KIT_KEY, 100);
    pursebook_kit_reserve(KIT_RUN + 1, KIT_OTHER, 200);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 1, 800), PURSEBOOK_APPLIED_AND_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_KEY).state, PURSEBOOK_ABOVE_RESERVATION);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).state, PURSEBOOK_OPEN);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).used, 800);
    CHECK_EQ_U64(test, pursebook_kit_use(KIT_RUN, 2, 1), PURSEBOOK_APPLIED_AND_CLOSED);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_ABOVE).state, PURSEBOOK_ABOVE_LIMIT);
    CHECK_EQ_U64(test, pursebook_kit_look(KIT_OTHER).state, PURSEBOOK_OPEN);
    CHECK_EQ_U64(test, pursebook_kit_reserve(KIT_RUN + 2, KIT_OTHER, 1), PURSEBOOK_PARENT_STOPS);
}

static void t_there_is_one_level(ctest_t *test) {
    pursebook *book = pursebook_kit_family(1000, 800);
    pursebook_kit_remember();
    CHECK_EQ_U64(test, pursebook_name(book, UNKNOWN, KIT_KEY), PURSEBOOK_PARENT_HAS_PARENT);
    CHECK_EQ_U64(test, pursebook_name(book, UNKNOWN, UNKNOWN), PURSEBOOK_NO_SUCH_PARENT);
    CHECK_EQ_U64(test, pursebook_name(book, KIT_ABOVE, KIT_KEY), PURSEBOOK_PURSE_KNOWN);
    CHECK(test, pursebook_kit_unchanged());
}

CTEST_SUITE("pursebook_parent",
            {"the_parent_stops_the_child", t_the_parent_stops_the_child},
            {"a_parent_without_a_limit_stops_the_child", t_a_parent_without_a_limit_stops_the_child},
            {"uses_and_ends_reach_the_parent", t_uses_and_ends_reach_the_parent},
            {"a_use_above_the_reservation_leaves_the_parent_open_while_it_fits",
             t_a_use_above_the_reservation_leaves_the_parent_open_while_it_fits},
            {"there_is_one_level", t_there_is_one_level})
