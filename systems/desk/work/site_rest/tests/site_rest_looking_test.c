#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/site_rest/tests/site_rest_bench.h"

static work_site_looking_set looking_event(uint8_t site_seed, uint8_t hash_seed) {
    work_site_looking_set event = {.changed_time_us = site_rest_bench_time_us(1), .person_id = 1u, .released = 1u, .sender = WORK_SENT_BY_HOST};
    site_rest_bench_key(event.site_key, site_seed);
    memset(event.site_hash, hash_seed, sizeof event.site_hash);
    return event;
}

static evtest_rc looking_send(const work_site_looking_set *event) {
    return site_rest_bench_step_raw(WORK_SITE_LOOKING_SET, event, sizeof *event, site_rest_bench_time_us(1));
}

static bool looking_released(uint8_t site_seed, uint8_t hash_seed) {
    work_site_looking_set asked = looking_event(site_seed, hash_seed);
    return site_rest_site_looking(site_rest_bench_state(), asked.site_key, asked.site_hash);
}

static bool looking_open_released(void) {
    work_site_looking_set event = looking_event(3u, 40u);
    return site_rest_bench_open() && !looking_released(3u, 40u) && looking_send(&event) == EVTEST_OK && looking_released(3u, 40u);
}

static void t_a_release_is_for_one_site_and_one_description(ctest_t *test) {
    CHECK(test, looking_open_released());
    CHECK(test, !looking_released(4u, 40u));
    CHECK(test, !looking_released(3u, 41u));
    work_site_looking_set next = looking_event(3u, 41u);
    CHECK_EQ_I64(test, looking_send(&next), EVTEST_OK);
    CHECK(test, looking_released(3u, 41u));
    CHECK(test, !looking_released(3u, 40u));
}

static void t_only_the_host_can_release(ctest_t *test) {
    work_site_looking_set event = looking_event(3u, 40u);
    event.sender = WORK_SENT_BY_CLUB;
    CHECK(test, site_rest_bench_open());
    CHECK_EQ_I64(test, looking_send(&event), EVTEST_OK);
    CHECK(test, !looking_released(3u, 40u));
    CHECK_EQ_U64(test, site_rest_site_count(site_rest_bench_state()), 0u);
    event = looking_event(3u, 40u);
    event.changed_time_us = 0;
    CHECK_EQ_I64(test, looking_send(&event), EVTEST_OK);
    CHECK(test, !looking_released(3u, 40u));
}

static void t_anybody_can_take_it_back(ctest_t *test) {
    for (uint8_t sender = WORK_SENT_BY_HOST; sender <= WORK_SENT_BY_MAX; sender++) {
        work_site_looking_set event = looking_event(3u, 0u);
        event.released = 0u;
        event.sender = sender;
        event.changed_time_us = 0;
        CHECK(test, looking_open_released());
        CHECK_EQ_I64(test, looking_send(&event), EVTEST_OK);
        CHECK(test, !looking_released(3u, 40u));
        CHECK(test, !looking_released(3u, 0u));
    }
}

static void t_nothing_taken_back_makes_no_site(ctest_t *test) {
    work_site_looking_set event = looking_event(3u, 0u);
    event.released = 0u;
    CHECK(test, site_rest_bench_open());
    CHECK_EQ_I64(test, looking_send(&event), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_site_count(site_rest_bench_state()), 0u);
}

static void t_a_site_that_falls_out_of_the_table_is_not_released(ctest_t *test) {
    CHECK(test, looking_open_released());
    for (uint8_t seed = 50u; seed < 50u + SITE_REST_MAX_SITES; seed++) {
        work_site_looking_set event = looking_event(seed, seed);
        CHECK_EQ_I64(test, looking_send(&event), EVTEST_OK);
    }
    CHECK(test, !looking_released(3u, 40u));
    CHECK_EQ_I64(test, site_rest_bench_set_enabled(3u, 1u, site_rest_bench_time_us(2)), EVTEST_OK);
    CHECK(test, !looking_released(3u, 40u));
    CHECK(test, !looking_released(3u, 0u));
}

CTEST_SUITE("site_rest_looking",
            {"a_release_is_for_one_site_and_one_description", t_a_release_is_for_one_site_and_one_description},
            {"only_the_host_can_release", t_only_the_host_can_release},
            {"anybody_can_take_it_back", t_anybody_can_take_it_back},
            {"nothing_taken_back_makes_no_site", t_nothing_taken_back_makes_no_site},
            {"a_site_that_falls_out_of_the_table_is_not_released", t_a_site_that_falls_out_of_the_table_is_not_released})
