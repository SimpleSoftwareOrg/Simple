#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/site_rest/tests/site_rest_bench.h"

static void t_one_item_per_site_and_reason(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    work_person_needed first;
    work_person_needed second;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 10u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(1u, 10u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(1u, WORK_RESULT_STOPPED,
                 WORK_STOP_UNEXPECTED_SCREEN, site_rest_bench_time_us(10)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_PERSON_NEEDED), 1u);
    CHECK(test, site_rest_bench_get_person_needed(0u, &first));
    CHECK_EQ_MEM(test, first.site_key, WORK_HASH_BYTES, site_key, WORK_HASH_BYTES);
    CHECK_EQ_U64(test, first.run_id, 1u);
    CHECK_EQ_U64(test, first.stop_reason, 2u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(2u, 10u, site_rest_bench_time_us(20)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(2u, WORK_RESULT_STOPPED,
                 WORK_STOP_UNEXPECTED_SCREEN, site_rest_bench_time_us(30)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_PERSON_NEEDED), 0u);
    CHECK_EQ_U64(test, site_rest_open_count(site_rest_bench_state()), 1u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(3u, 10u, site_rest_bench_time_us(40)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(3u, WORK_RESULT_STOPPED,
                 WORK_STOP_LANDMARK_FAILED, site_rest_bench_time_us(50)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_PERSON_NEEDED), 1u);
    CHECK_EQ_U64(test, site_rest_open_count(site_rest_bench_state()), 2u);
    CHECK(test, site_rest_bench_get_person_needed(0u, &second));
    CHECK_EQ_U64(test, second.run_id, 3u);
    CHECK_EQ_U64(test, second.stop_reason, 1u);
}

static void t_open_items_listed_oldest_first(ctest_t *test) {
    site_rest_item_info list[4];
    CHECK(test, site_rest_bench_open());
    CHECK_EQ_I64(test, site_rest_bench_run_started(10u, 20u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(10u, WORK_RESULT_STOPPED,
                 WORK_STOP_LANDMARK_FAILED, site_rest_bench_time_us(10)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_started(11u, 21u, site_rest_bench_time_us(20)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(11u, WORK_RESULT_STOPPED,
                 WORK_STOP_PREVIEW_DIFFERS, site_rest_bench_time_us(30)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_started(12u, 20u, site_rest_bench_time_us(40)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(12u, WORK_RESULT_STOPPED,
                 WORK_STOP_CAP_REACHED, site_rest_bench_time_us(50)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_list_open(site_rest_bench_state(), list, 4u), 3u);
    CHECK_EQ_U64(test, list[0].run_id, 10u);
    CHECK_EQ_U64(test, list[1].run_id, 11u);
    CHECK_EQ_U64(test, list[2].run_id, 12u);
    CHECK_EQ_U64(test, list[0].stop_reason, 1u);
    CHECK_EQ_U64(test, list[1].stop_reason, 3u);
    CHECK_EQ_U64(test, list[2].stop_reason, 4u);
}

static void t_clear_specific_or_all_items(ctest_t *test) {
    site_rest_item_info list[4];
    CHECK(test, site_rest_bench_open());
    CHECK_EQ_I64(test, site_rest_bench_run_started(1u, 30u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(1u, WORK_RESULT_STOPPED,
                 WORK_STOP_LANDMARK_FAILED, site_rest_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_started(2u, 30u, site_rest_bench_time_us(2)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(2u, WORK_RESULT_STOPPED,
                 WORK_STOP_CAP_REACHED, site_rest_bench_time_us(3)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_clear(30u, 3u, WORK_STOP_LANDMARK_FAILED,
                 site_rest_bench_time_us(4)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_open_count(site_rest_bench_state()), 1u);
    CHECK_EQ_U64(test, site_rest_list_open(site_rest_bench_state(), list, 4u), 1u);
    CHECK_EQ_U64(test, list[0].stop_reason, 4u);
    CHECK_EQ_I64(test, site_rest_bench_clear(30u, 3u, WORK_STOP_NONE,
                 site_rest_bench_time_us(5)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_open_count(site_rest_bench_state()), 0u);
}

static void t_clear_refused_reasons_pinned(ctest_t *test) {
    work_site_clear_refused refused;
    CHECK(test, site_rest_bench_open());
    CHECK_EQ_I64(test, site_rest_bench_clear(40u, 1u, WORK_STOP_NONE, site_rest_bench_time_us(1)), EVTEST_OK);
    CHECK(test, site_rest_bench_get_clear_refused(0u, &refused));
    CHECK_EQ_U64(test, refused.reason, 1u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(1u, 40u, site_rest_bench_time_us(2)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(1u, WORK_RESULT_DONE,
                 WORK_STOP_NONE, site_rest_bench_time_us(3)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_clear(40u, 1u, WORK_STOP_NONE, site_rest_bench_time_us(4)), EVTEST_OK);
    CHECK(test, site_rest_bench_get_clear_refused(0u, &refused));
    CHECK_EQ_U64(test, refused.reason, 2u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(2u, 40u, site_rest_bench_time_us(5)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(2u, WORK_RESULT_STOPPED,
                 WORK_STOP_LANDMARK_FAILED, site_rest_bench_time_us(6)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_clear(40u, 1u, WORK_STOP_CAP_REACHED,
                 site_rest_bench_time_us(7)), EVTEST_OK);
    CHECK(test, site_rest_bench_get_clear_refused(0u, &refused));
    CHECK_EQ_U64(test, refused.reason, 2u);
    CHECK_EQ_I64(test, site_rest_bench_clear(40u, 0u, WORK_STOP_NONE, site_rest_bench_time_us(8)), EVTEST_OK);
    CHECK(test, site_rest_bench_get_clear_refused(0u, &refused));
    CHECK_EQ_U64(test, refused.reason, 3u);
    CHECK_EQ_I64(test, site_rest_bench_clear(40u, 1u, WORK_STOP_MAX + 1u, site_rest_bench_time_us(9)), EVTEST_OK);
    CHECK(test, site_rest_bench_get_clear_refused(0u, &refused));
    CHECK_EQ_U64(test, refused.reason, 4u);
}

static void t_run_wanted_emits_start_refused(ctest_t *test) {
    work_site_start_refused refused;
    CHECK(test, site_rest_bench_open());
    CHECK_EQ_I64(test, site_rest_bench_run_wanted(50u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_SITE_START_REFUSED), 0u);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_SITE_START_ALLOWED), 1u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(20u, 50u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(20u, WORK_RESULT_STOPPED,
                 WORK_STOP_UNEXPECTED_SCREEN, site_rest_bench_time_us(10)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_wanted(50u, site_rest_bench_time_us(20)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_SITE_START_REFUSED), 1u);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_SITE_START_ALLOWED), 0u);
    CHECK(test, site_rest_bench_get_start_refused(0u, &refused));
    CHECK_EQ_U64(test, refused.reason, 1u);
    CHECK_EQ_U64(test, refused.stop_reason, 2u);
    CHECK_EQ_U64(test, refused.run_id, 20u);
    CHECK_EQ_I64(test, refused.until_us, site_rest_bench_time_us(86410));
}

static void t_two_playbooks_of_one_site_share_rest(ctest_t *test) {
    work_run_started started = {0};
    work_run_wanted wanted_same_site = {0};
    work_run_wanted wanted_other_site = {0};
    work_site_start_refused refused;
    CHECK(test, site_rest_bench_open());
    memset(started.playbook_hash, 11, WORK_HASH_BYTES);
    started.run_id = 31u;
    started.step_count = 1u;
    started.site_id = 7u;
    CHECK_EQ_I64(test, site_rest_bench_step_raw(WORK_RUN_STARTED, &started, sizeof started,
                 site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(31u, WORK_RESULT_STOPPED,
                 WORK_STOP_UNEXPECTED_SCREEN, site_rest_bench_time_us(10)), EVTEST_OK);
    memset(wanted_same_site.playbook_hash, 22, WORK_HASH_BYTES);
    wanted_same_site.site_id = 7u;
    CHECK_EQ_I64(test, site_rest_bench_step_raw(WORK_RUN_WANTED, &wanted_same_site,
                 sizeof wanted_same_site, site_rest_bench_time_us(20)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_SITE_START_ALLOWED), 0u);
    CHECK(test, site_rest_bench_get_start_refused(0u, &refused));
    CHECK_EQ_U64(test, refused.reason, 1u);
    memset(wanted_other_site.playbook_hash, 11, WORK_HASH_BYTES);
    wanted_other_site.site_id = 8u;
    CHECK_EQ_I64(test, site_rest_bench_step_raw(WORK_RUN_WANTED, &wanted_other_site,
                 sizeof wanted_other_site, site_rest_bench_time_us(20)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_SITE_START_ALLOWED), 1u);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_SITE_START_REFUSED), 0u);
}

CTEST_SUITE("site_rest_items",
            {"one_item_per_site_and_reason", t_one_item_per_site_and_reason},
            {"open_items_listed_oldest_first", t_open_items_listed_oldest_first},
            {"clear_specific_or_all_items", t_clear_specific_or_all_items},
            {"clear_refused_reasons_pinned", t_clear_refused_reasons_pinned},
            {"run_wanted_emits_start_refused", t_run_wanted_emits_start_refused},
            {"two_playbooks_of_one_site_share_rest", t_two_playbooks_of_one_site_share_rest})
