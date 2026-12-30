#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/freshrule/freshrule.h"
#include "lib/ds/freshrule/tests/freshrule_kit.h"

enum { NIGHTS = 8, SERIES = 5 };

typedef struct evening {
    const char *fresh;
    const char *stored;
    const char *runs[FRESHRULE_RUNS];
    uint32_t not_done;
    bool loud;
} evening;

static freshrule_kit g_kit;
static freshrule_result g_result;

static freshrule_verdict judge(freshrule_past past) {
    freshrule_judge(&past, &g_kit.night, &g_result);
    return g_result.verdict;
}

static void night_with(const char *fresh, const char *stored, const char *const runs[FRESHRULE_RUNS]) {
    freshrule_kit_night(&g_kit, fresh, stored);
    for (uint32_t run = 0; run < FRESHRULE_RUNS && runs[run] != NULL; run++) freshrule_kit_run(&g_kit, runs[run]);
}

static void check_next(ctest_t *test, uint64_t trusted, uint32_t nights) {
    freshrule_past wanted = freshrule_kit_past(trusted, nights);
    CHECK(test, freshrule_kit_same_past(&g_result.next, &wanted));
}

static void t_three_repeats_settle_it(ctest_t *test) {
    static const char *const nothing[FRESHRULE_RUNS] = {"", "", ""};
    freshrule_kit_night(&g_kit, "r", "g");
    for (uint32_t run = 0; run < 3; run++) {
        CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_ASK_AGAIN);
        freshrule_kit_run(&g_kit, "r");
    }
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_DIFFERS);
    g_kit.night.run_count = 5;
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_DIFFERS);
    night_with("r", "g", nothing);
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_DIFFERS);
}

static void check_goes_on(ctest_t *test) {
    const freshrule_proof proofs[] = {freshrule_kit_proof(35, 5, 7), freshrule_kit_proof(40, 5, 7), freshrule_kit_proof(41, 0, 0)};
    freshrule_row row;
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 1)), FRESHRULE_UNSTEADY);
    CHECK_EQ_U64(test, g_result.unsteady, 1);
    CHECK(test, g_result.differences[0].unsteady);
    CHECK(test, freshrule_kit_no_doubt(&g_result));
    check_next(test, 30, 0);
    row = freshrule_concerned(&g_result.doubt, proofs, 3);
    CHECK_EQ_U64(test, row.first, 0);
    CHECK_EQ_U64(test, row.last, 0);
    CHECK_EQ_U64(test, row.count, 0);
}

static void t_an_unsteady_test_does_not_stop_the_line(ctest_t *test) {
    static const char *const series[SERIES][FRESHRULE_RUNS] = {{"g"}, {"r", "g"}, {"r", "r", "g"}, {"g", "r", "r"}, {"g", "g"}};
    static const char *const red[FRESHRULE_RUNS] = {"r"};
    for (uint32_t index = 0; index < SERIES; index++) {
        night_with("r", "g", series[index]);
        check_goes_on(test);
    }
    night_with("g", "r", red);
    check_goes_on(test);
}

static void t_one_unsteady_test_hides_no_difference(ctest_t *test) {
    static const char *const one[FRESHRULE_RUNS] = {"gr"};
    static const char *const all[FRESHRULE_RUNS] = {"gr", "nr", "nr"};
    static const char *const both[FRESHRULE_RUNS] = {"gr", "ng"};
    night_with("rrg", "ggg", one);
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_ASK_AGAIN);
    CHECK_EQ_U64(test, g_result.unsteady, 1);
    CHECK(test, g_result.differences[0].unsteady);
    CHECK(test, !g_result.differences[1].unsteady);
    night_with("rrg", "ggg", all);
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_DIFFERS);
    CHECK_EQ_U64(test, g_result.unsteady, 1);
    CHECK_EQ_U64(test, g_result.doubt.from, 31);
    night_with("rrg", "ggg", both);
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 0)), FRESHRULE_UNSTEADY);
    CHECK_EQ_U64(test, g_result.unsteady, 2);
}

static void t_two_nights_not_done_are_loud(ctest_t *test) {
    static const evening evenings[NIGHTS] = {
        {"", "", {NULL}, 1, false},
        {"", "", {NULL}, 2, true},
        {"", "", {NULL}, 3, true},
        {"g", "g", {NULL}, 0, false},
        {"", "", {NULL}, 1, false},
        {"r", "g", {"r", "g"}, 0, false},
        {"", "", {NULL}, 1, false},
        {"", "", {NULL}, 2, true},
    };
    g_result.next = freshrule_kit_past(30, 0);
    for (uint32_t index = 0; index < NIGHTS; index++) {
        night_with(evenings[index].fresh, evenings[index].stored, evenings[index].runs);
        freshrule_judge(&g_result.next, &g_kit.night, &g_result);
        CHECK_EQ_U64(test, g_result.next.nights_not_done, evenings[index].not_done);
        CHECK(test, g_result.loud == evenings[index].loud);
    }
    check_next(test, 40, 2);
}

static void t_the_count_of_nights_waits_and_stops(ctest_t *test) {
    freshrule_kit_night(&g_kit, "r", "g");
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 1)), FRESHRULE_ASK_AGAIN);
    check_next(test, 30, 1);
    CHECK_EQ_U64(test, judge(freshrule_kit_past(30, 2)), FRESHRULE_ASK_AGAIN);
    CHECK(test, !g_result.loud);
    freshrule_kit_night(&g_kit, "", "");
    judge(freshrule_kit_past(30, UINT32_MAX));
    check_next(test, 30, UINT32_MAX);
    CHECK(test, g_result.loud);
}

static void t_the_last_good_night_never_goes_back(ctest_t *test) {
    freshrule_past other = freshrule_kit_past(60, 0);
    freshrule_kit_night(&g_kit, "g", "g");
    judge(other);
    check_next(test, 60, 0);
    other.engine = freshrule_kit_digest(6);
    judge(other);
    check_next(test, 40, 0);
    other = freshrule_kit_past(60, 0);
    other.image = freshrule_kit_digest(8);
    judge(other);
    check_next(test, 40, 0);
    judge(freshrule_kit_past(30, 0));
    check_next(test, 40, 0);
}

CTEST_SUITE("freshrule_repeat",
            {"three_repeats_settle_it", t_three_repeats_settle_it},
            {"an_unsteady_test_does_not_stop_the_line", t_an_unsteady_test_does_not_stop_the_line},
            {"one_unsteady_test_hides_no_difference", t_one_unsteady_test_hides_no_difference},
            {"two_nights_not_done_are_loud", t_two_nights_not_done_are_loud},
            {"the_count_of_nights_waits_and_stops", t_the_count_of_nights_waits_and_stops},
            {"the_last_good_night_never_goes_back", t_the_last_good_night_never_goes_back})
