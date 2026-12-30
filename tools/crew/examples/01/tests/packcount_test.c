#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "tools/crew/examples/01/packcount.h"

typedef struct packcount_row {
    uint64_t things;
    uint64_t each;
    uint64_t packs;
} packcount_row;

static void check_rows(ctest_t *test, const packcount_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        uint64_t packs = 0;
        CHECK(test, packcount(rows[index].things, rows[index].each, &packs));
        CHECK_EQ_U64(test, packs, rows[index].packs);
    }
}

static void t_a_rest_needs_one_more_pack(ctest_t *test) {
    static const packcount_row rows[] = {{0, 1, 0}, {0, 7, 0}, {1, 1, 1}, {9, 3, 3}, {10, 3, 4}, {11, 3, 4}, {12, 3, 4}, {13, 3, 5}, {2, 9, 1}};
    check_rows(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_the_largest_number_does_not_wrap(ctest_t *test) {
    static const packcount_row rows[] = {{UINT64_MAX, 1, UINT64_MAX}, {UINT64_MAX, 2, 9223372036854775808u}, {UINT64_MAX, 10, 1844674407370955162u},
                                         {UINT64_MAX, UINT64_MAX, 1}, {UINT64_MAX - 1, UINT64_MAX, 1}, {1, UINT64_MAX, 1}};
    check_rows(test, rows, sizeof rows / sizeof rows[0]);
}

static void t_a_pack_for_nothing_is_refused(ctest_t *test) {
    uint64_t packs = 7;
    CHECK(test, !packcount(10, 0, &packs));
    CHECK_EQ_U64(test, packs, 7);
}

CTEST_SUITE("packcount",
            {"a_rest_needs_one_more_pack", t_a_rest_needs_one_more_pack},
            {"the_largest_number_does_not_wrap", t_the_largest_number_does_not_wrap},
            {"a_pack_for_nothing_is_refused", t_a_pack_for_nothing_is_refused})
