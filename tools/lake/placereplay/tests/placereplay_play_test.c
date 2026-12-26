#include "ctest/ctest.h"
#include "tools/lake/placereplay/tests/play_kit.h"

enum { MEAN = 0, STOPPED = 6, COPIES_MOST = 4, SEEDS = 8 };

static const char whole_output[] =
    "jobs in the file: 200\n"
    "left out, without run time or processor time: 17\n"
    "copies: 2\n"
    "seeds: 3\n"
    "run time: missing for 17 of 200 jobs\n"
    "processor time: missing for 0 of 200 jobs\n"
    "memory: assumed for 15 of 200 jobs\n"
    "disk space: assumed for 200 of 200 jobs\n"
    "disk operations: unknown for 200 of 200 jobs; an unknown figure claims 0\n"
    "disk KiB: unknown for 200 of 200 jobs; an unknown figure claims 0\n"
    "network KiB: unknown for 200 of 200 jobs; an unknown figure claims 0\n"
    "\n"
    "rule\tprognosis\tmean_ms\tninety_ms\tninety_nine_ms\tshort_ninety_ms\tlongest_wait_ms\tended\tstopped\tnever_fits\t"
    "left_waiting\tprocessor_permille\tbooked_above_size\tidle_while_fitting_ms\tpushed_out\n"
    "arrival, first fit\tfixed\t784030\t1737343\t2386048\t1714258\t1250329\t366\t252\t0\t0\t443\t0\t0\t0\n"
    "placerule\tfixed\t786471\t1896610\t2301910\t1735983\t1267009\t366\t252\t0\t0\t441\t0\t0\t0\n"
    "arrival, first fit\tstatistics\t644680\t1759693\t2139169\t1706589\t1387871\t366\t87\t0\t0\t373\t0\t0\t0\n"
    "placerule\tstatistics\t653618\t1647342\t2541983\t1569688\t1729402\t366\t90\t0\t0\t352\t0\t0\t0\n"
    "arrival, first fit\ttrue memory and disk space\t244716\t637602\t864959\t601003\t846047\t366\t0\t0\t0\t559\t0\t0\t0\n"
    "placerule\ttrue memory and disk space\t235516\t714033\t1085220\t684227\t1205958\t366\t0\t0\t0\t556\t0\t0\t0\n"
    "arrival, first fit\tall true\t237034\t661706\t845600\t635859\t819229\t366\t0\t0\t0\t571\t0\t0\t0\n"
    "placerule\tall true\t221221\t726288\t1215841\t657493\t1233821\t366\t0\t0\t0\t552\t0\t0\t0\n"
    "\n"
    "prognosis\tfaster_percent\tmore_stopped\tslower_seeds\tgoal\n"
    "fixed\t0\t0\t1\tnot reached\n"
    "statistics\t-1\t7\t2\tnot reached\n"
    "true memory and disk space\t3\t0\t0\tnot reached\n"
    "all true\t6\t0\t0\treached\n";

static kit_written g_first;
static kit_written g_second;
static kit_written g_first_decisions;
static kit_written g_second_decisions;

static void t_the_whole_output_for_200_invented_jobs(ctest_t *test) {
    placereplay_out table = kit_out(&g_first);
    CHECK_EQ_U64(test, placereplay_play(kit_work(), kit_invented_day(2, 3), &table, NULL), PLACEREPLAY_OK);
    CHECK_EQ_STR(test, g_first.text, whole_output);
}

static void t_the_same_input_gives_the_same_bytes(ctest_t *test) {
    placereplay_out table = kit_out(&g_first);
    placereplay_out decisions = kit_out(&g_first_decisions);
    CHECK_EQ_U64(test, placereplay_play(kit_work(), kit_invented_day(1, 1), &table, &decisions), PLACEREPLAY_OK);
    table = kit_out(&g_second);
    decisions = kit_out(&g_second_decisions);
    CHECK_EQ_U64(test, placereplay_play(kit_work(), kit_invented_day(1, 1), &table, &decisions), PLACEREPLAY_OK);
    CHECK(test, g_first.length > 0 && g_first_decisions.length > 0);
    CHECK_EQ_MEM(test, g_first.text, g_first.length, g_second.text, g_second.length);
    CHECK_EQ_MEM(test, g_first_decisions.text, g_first_decisions.length, g_second_decisions.text, g_second_decisions.length);
}

static uint64_t mean_of(ctest_t *test, placereplay_rule rule) {
    placereplay_total total;
    CHECK_EQ_U64(test, placereplay_run(kit_work(), PLACEREPLAY_FIXED, rule, &total), PLACEREPLAY_OK);
    return total.figures[MEAN];
}

static void t_with_first_values_alone_the_rule_is_at_most_2_percent_slower(ctest_t *test) {
    uint64_t first_fit_ms = 0;
    uint64_t rule_ms = 0;
    kit_work()->decisions = NULL;
    for (uint32_t copies = 1; copies <= COPIES_MOST; copies++) {
        const placereplay_input *day = kit_invented_day(copies, SEEDS);
        for (uint32_t seed = 1; seed <= SEEDS; seed++) {
            CHECK(test, placereplay_lay(kit_work(), day, seed));
            first_fit_ms += mean_of(test, PLACEREPLAY_FIRST_FIT);
            rule_ms += mean_of(test, PLACEREPLAY_LEAST_LOADED);
        }
    }
    CHECK(test, first_fit_ms > 0);
    CHECK(test, rule_ms * 100u <= first_fit_ms * 102u);
}

static placereplay_goal goal_of(uint64_t old_ms, uint64_t new_ms, uint64_t old_stopped, uint64_t new_stopped) {
    placereplay_total old = {{[MEAN] = old_ms, [STOPPED] = old_stopped}};
    placereplay_total new_rule = {{[MEAN] = new_ms, [STOPPED] = new_stopped}};
    return placereplay_goal_of(&old, &new_rule);
}

static void t_the_goal_on_each_side_of_both_limits(ctest_t *test) {
    CHECK(test, goal_of(2000, 1900, 7, 7).reached);
    CHECK(test, !goal_of(2000, 1901, 7, 7).reached);
    CHECK(test, !goal_of(2000, 1900, 7, 8).reached);
    CHECK(test, goal_of(2000, 1900, 7, 6).reached);
    CHECK(test, !goal_of(0, 0, 0, 0).reached);
    CHECK_EQ_I64(test, goal_of(2000, 1900, 7, 8).faster_percent, 5);
    CHECK_EQ_I64(test, goal_of(2000, 1901, 7, 8).faster_percent, 4);
    CHECK_EQ_I64(test, goal_of(2000, 2200, 7, 8).faster_percent, -10);
    CHECK_EQ_I64(test, goal_of(2000, 1900, 7, 8).more_stopped, 1);
    CHECK_EQ_I64(test, goal_of(2000, 1900, 7, 5).more_stopped, -2);
}

static bool asks(char *copies, char *seeds, char *decisions) {
    char *arguments[] = {"placereplay", "m", "c", "j", copies, seeds, decisions};
    placereplay_request request;
    return placereplay_request_of(decisions == NULL ? 6 : 7, arguments, &request);
}

static void t_decisions_need_one_copy_and_one_seed(ctest_t *test) {
    CHECK(test, asks("1", "1", "d"));
    CHECK(test, !asks("2", "1", "d"));
    CHECK(test, !asks("1", "2", "d"));
    CHECK(test, asks("2", "2", NULL));
}

static void t_a_request_names_all_its_parts(ctest_t *test) {
    char *arguments[] = {"placereplay", "m", "c", "j", "3", "4", "d", "x"};
    placereplay_request request;
    CHECK(test, placereplay_request_of(6, arguments, &request));
    CHECK_EQ_STR(test, request.machines, "m");
    CHECK_EQ_STR(test, request.classes, "c");
    CHECK_EQ_STR(test, request.jobs, "j");
    CHECK_EQ_U64(test, request.copies, 3);
    CHECK_EQ_U64(test, request.seeds, 4);
    CHECK(test, request.decisions == NULL);
    CHECK(test, !placereplay_request_of(5, arguments, &request));
    CHECK(test, !placereplay_request_of(8, arguments, &request));
    CHECK(test, !asks("0", "1", NULL) && !asks("1", "0", NULL) && !asks("1001", "1", NULL) && !asks("1", "x", NULL));
}

static void t_too_many_copies_and_a_full_disk_are_told(ctest_t *test) {
    placereplay_out table = kit_out(&g_first);
    placereplay_out decisions = kit_out(&g_first_decisions);
    CHECK_EQ_U64(test, placereplay_play(kit_work(), kit_invented_day(1000, 1), &table, NULL), PLACEREPLAY_E_LIMIT);
    g_first.limit = 100;
    CHECK_EQ_U64(test, placereplay_play(kit_work(), kit_invented_day(1, 1), &table, NULL), PLACEREPLAY_E_WRITE);
    table = kit_out(&g_first);
    g_first_decisions.limit = 5000;
    CHECK_EQ_U64(test, placereplay_play(kit_work(), kit_invented_day(1, 1), &table, &decisions), PLACEREPLAY_E_WRITE);
}

CTEST_SUITE("placereplay_play",
            {"the_whole_output_for_200_invented_jobs", t_the_whole_output_for_200_invented_jobs},
            {"the_same_input_gives_the_same_bytes", t_the_same_input_gives_the_same_bytes},
            {"with_first_values_alone_the_rule_is_at_most_2_percent_slower", t_with_first_values_alone_the_rule_is_at_most_2_percent_slower},
            {"the_goal_on_each_side_of_both_limits", t_the_goal_on_each_side_of_both_limits},
            {"decisions_need_one_copy_and_one_seed", t_decisions_need_one_copy_and_one_seed},
            {"a_request_names_all_its_parts", t_a_request_names_all_its_parts},
            {"too_many_copies_and_a_full_disk_are_told", t_too_many_copies_and_a_full_disk_are_told})
