#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/posix_own/posix_own.h"

enum { PAGE = 4096, PAGES = 64, BYTES = PAGE * PAGES, PLACE = PAGE * 40 + 24, AWAY = 1 << 20, WIDE = 4096 };

static _Alignas(PAGE) unsigned char pages[BYTES];
static uintptr_t started = 1;

static pown_span far_away(void) {
    uintptr_t start = pown_address(&started) / PAGE * PAGE + ((uintptr_t)AWAY << 20);
    return (pown_span){start, start + WIDE};
}

static void t_nothing_is_found_where_nothing_is(ctest_t *test) {
    pown_report report;
    CHECK_EQ_I64(test, pown_search(far_away(), &report), POWN_NOTHING);
    CHECK(test, report.words > 0);
    CHECK_EQ_U64(test, report.where, 0);
}

static void t_an_address_is_found_wherever_it_lies(ctest_t *test) {
    pown_span wanted = far_away();
    uintptr_t inside[] = {wanted.start, wanted.end - 1u, wanted.start + 8u};
    pown_report report;
    for (size_t index = 0; index < sizeof inside / sizeof inside[0]; index++) {
        memcpy(pages + PLACE, &inside[index], sizeof inside[index]);
        CHECK_EQ_I64(test, pown_search(wanted, &report), POWN_FOUND);
        CHECK_EQ_U64(test, report.where, pown_address(pages + PLACE));
    }
    memset(pages + PLACE, 0, sizeof wanted.start);
    started = inside[0];
    CHECK_EQ_I64(test, pown_search(wanted, &report), POWN_FOUND);
    CHECK_EQ_U64(test, report.where, pown_address(&started));
    started = 1;
}

static void t_an_address_beside_the_file_is_not_meant(ctest_t *test) {
    pown_span wanted = far_away();
    uintptr_t outside[] = {wanted.start - 1u, wanted.end};
    pown_report report;
    memcpy(pages + PLACE, outside, sizeof outside);
    CHECK_EQ_I64(test, pown_search(wanted, &report), POWN_NOTHING);
}

static void t_pages_that_nobody_touched_cost_nothing(ctest_t *test) {
    pown_report before;
    pown_report after;
    for (uint32_t round = 0; round < 2; round++) {
        memset(pages, 1, sizeof pages);
        CHECK_EQ_I64(test, pown_search(far_away(), &before), POWN_NOTHING);
        CHECK(test, pown_give_back(pages, sizeof pages));
        CHECK_EQ_I64(test, pown_search(far_away(), &after), POWN_NOTHING);
    }
    CHECK_EQ_U64(test, before.words - after.words, BYTES / sizeof(uintptr_t));
}

static void t_pages_given_back_are_zero(ctest_t *test) {
    memset(pages, 1, sizeof pages);
    CHECK(test, pown_give_back(pages, sizeof pages));
    for (size_t index = 0; index < sizeof pages; index += PAGE / 2u) CHECK_EQ_U64(test, pages[index], 0);
}

static void t_what_is_no_whole_page_is_refused(ctest_t *test) {
    pown_report report;
    CHECK(test, !pown_give_back(pages + 1, PAGE));
    CHECK(test, !pown_give_back(pages, PAGE - 1u));
    CHECK(test, !pown_give_back(NULL, PAGE));
    CHECK_EQ_I64(test, pown_search((pown_span){WIDE, WIDE}, &report), POWN_FAILED);
}

static void t_a_place_lies_in_a_room_or_beside_it(ctest_t *test) {
    CHECK(test, pown_holds(pages, sizeof pages, pown_address(pages)) && pown_holds(pages, sizeof pages, pown_address(pages + BYTES - 1)));
    CHECK(test, !pown_holds(pages, sizeof pages, pown_address(pages) + BYTES) && !pown_holds(pages, sizeof pages, pown_address(pages) - 1u));
    CHECK(test, !pown_holds(NULL, 0, 0) && !pown_holds(pages, 0, pown_address(pages)));
}

CTEST_SUITE("posix_own",
            {"nothing_is_found_where_nothing_is", t_nothing_is_found_where_nothing_is},
            {"an_address_is_found_wherever_it_lies", t_an_address_is_found_wherever_it_lies},
            {"an_address_beside_the_file_is_not_meant", t_an_address_beside_the_file_is_not_meant},
            {"pages_that_nobody_touched_cost_nothing", t_pages_that_nobody_touched_cost_nothing},
            {"pages_given_back_are_zero", t_pages_given_back_are_zero},
            {"a_place_lies_in_a_room_or_beside_it", t_a_place_lies_in_a_room_or_beside_it},
            {"what_is_no_whole_page_is_refused", t_what_is_no_whole_page_is_refused})
