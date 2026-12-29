#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/sharesplit/sharesplit.h"
#include "lib/ds/sharesplit/tests/sharesplit_kit.h"

enum { POINT = SHARESPLIT_KIT_POINT };

static void check_part(ctest_t *test, sharesplit_part part, uint64_t run, uint64_t share_ppm) {
    CHECK_EQ_U64(test, part.run, run);
    CHECK_EQ_U64(test, part.share_ppm, share_ppm);
    CHECK(test, part.known);
}

static void check_sums(ctest_t *test, sharesplit_answer answer, uint64_t explained_ppm, uint64_t not_explained_ppm) {
    CHECK_EQ_U64(test, answer.explained_ppm, explained_ppm);
    CHECK_EQ_U64(test, answer.not_explained_ppm, not_explained_ppm);
    CHECK_EQ_U64(test, answer.rise_ppm, explained_ppm + not_explained_ppm);
}

static void t_two_runs_share_by_list_price(ctest_t *test) {
    sharesplit_kit_case given = {3 * POINT, 7 * POINT, 2, {sharesplit_kit_run(41, 300), sharesplit_kit_run(42, 100)}};
    const sharesplit_kit_result *result = sharesplit_kit_first(&given);
    CHECK(test, result->taken);
    check_sums(test, result->answer, 4 * POINT, 0);
    check_part(test, result->parts[0], 41, 3 * POINT);
    check_part(test, result->parts[1], 42, POINT);
    CHECK_EQ_U64(test, result->answer.runs_without_price, 0);
}

static void t_a_run_with_unknown_price_is_named_and_gets_nothing(ctest_t *test) {
    sharesplit_kit_case given = {0, POINT, 3, {sharesplit_kit_unpriced(7), sharesplit_kit_run(8, 5), sharesplit_kit_unpriced(9)}};
    const sharesplit_kit_result *result = sharesplit_kit_first(&given);
    check_sums(test, result->answer, POINT, 0);
    check_part(test, result->parts[1], 8, POINT);
    CHECK_EQ_U64(test, result->answer.runs_without_price, 2);
    CHECK(test, !result->parts[0].known);
    CHECK(test, !result->parts[2].known);
    CHECK_EQ_U64(test, result->parts[0].run, 7);
    CHECK_EQ_U64(test, result->parts[2].run, 9);
    CHECK_EQ_U64(test, result->parts[0].share_ppm, 0);
    CHECK_EQ_U64(test, result->parts[2].share_ppm, 0);
}

static void t_the_remainder_goes_to_the_largest_run(ctest_t *test) {
    sharesplit_kit_case given = {0, 11, 3, {sharesplit_kit_run(1, 2), sharesplit_kit_run(2, 3), sharesplit_kit_run(3, 2)}};
    const sharesplit_kit_result *result = sharesplit_kit_first(&given);
    check_part(test, result->parts[0], 1, 3);
    check_part(test, result->parts[1], 2, 5);
    check_part(test, result->parts[2], 3, 3);
}

static void t_of_equal_runs_the_first_gets_the_remainder(ctest_t *test) {
    sharesplit_kit_case given = {
        0, 11, 4, {sharesplit_kit_unpriced(1), sharesplit_kit_run(2, 9), sharesplit_kit_run(3, 9), sharesplit_kit_run(4, 9)}};
    const sharesplit_kit_result *result = sharesplit_kit_first(&given);
    check_part(test, result->parts[1], 2, 5);
    check_part(test, result->parts[2], 3, 3);
    check_part(test, result->parts[3], 4, 3);
}

static void check_nobody(ctest_t *test, sharesplit_kit_case given) {
    const sharesplit_book *book = sharesplit_kit_book(0, 0, 0);
    const sharesplit_kit_result *result = sharesplit_kit_first(&given);
    check_sums(test, result->answer, 0, 2 * POINT);
    CHECK_EQ_U64(test, book->entered, 0);
    for (uint32_t index = 0; index < given.count; index++) CHECK_EQ_U64(test, result->parts[index].share_ppm, 0);
}

static void t_a_rise_without_a_run_is_not_explained(ctest_t *test) {
    check_nobody(test, (sharesplit_kit_case){POINT, 3 * POINT, 0, {{0}}});
}

static void t_a_rise_beside_idle_runs_is_not_explained(ctest_t *test) {
    check_nobody(test, (sharesplit_kit_case){POINT, 3 * POINT, 2, {sharesplit_kit_run(1, 0), sharesplit_kit_run(2, 0)}});
}

static void t_a_rise_beside_unknown_prices_only_is_not_explained(ctest_t *test) {
    check_nobody(test, (sharesplit_kit_case){POINT, 3 * POINT, 1, {sharesplit_kit_unpriced(1)}});
}

static void t_parts_and_rest_are_the_rise(ctest_t *test) {
    sharesplit_kit_case given = {0, 0, 3, {sharesplit_kit_run(1, 7), sharesplit_kit_run(2, 31), sharesplit_kit_run(3, 5)}};
    for (uint32_t rise_ppm = 1; rise_ppm < 200; rise_ppm++) {
        const sharesplit_kit_result *result = NULL;
        uint64_t parts_ppm = 0;
        CHECK(test, sharesplit_kit_book(5, 100, 100) != NULL);
        given.after_ppm = rise_ppm;
        result = sharesplit_kit_add(&given);
        parts_ppm = result->parts[0].share_ppm + result->parts[1].share_ppm + result->parts[2].share_ppm;
        CHECK_EQ_U64(test, result->answer.rise_ppm, rise_ppm);
        CHECK_EQ_U64(test, parts_ppm + result->answer.not_explained_ppm, rise_ppm);
        CHECK_EQ_U64(test, parts_ppm, rise_ppm < 86 ? rise_ppm : 86);
    }
}

static void t_nothing_is_written_behind_the_last_run(ctest_t *test) {
    const sharesplit_kit_result *result = sharesplit_kit_one(5, POINT);
    CHECK_EQ_U64(test, result->parts[1].run, UINT64_MAX);
    CHECK_EQ_U64(test, result->parts[1].share_ppm, UINT64_MAX);
}

CTEST_SUITE("sharesplit_parts", {"two_runs_share_by_list_price", t_two_runs_share_by_list_price},
            {"a_run_with_unknown_price_is_named_and_gets_nothing", t_a_run_with_unknown_price_is_named_and_gets_nothing},
            {"the_remainder_goes_to_the_largest_run", t_the_remainder_goes_to_the_largest_run},
            {"of_equal_runs_the_first_gets_the_remainder", t_of_equal_runs_the_first_gets_the_remainder},
            {"a_rise_without_a_run_is_not_explained", t_a_rise_without_a_run_is_not_explained},
            {"a_rise_beside_idle_runs_is_not_explained", t_a_rise_beside_idle_runs_is_not_explained},
            {"a_rise_beside_unknown_prices_only_is_not_explained", t_a_rise_beside_unknown_prices_only_is_not_explained},
            {"parts_and_rest_are_the_rise", t_parts_and_rest_are_the_rise},
            {"nothing_is_written_behind_the_last_run", t_nothing_is_written_behind_the_last_run})
