#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/demand/demand.h"

static const demand g_plain = {
    .run_ms = 10000,
    .processor_ms = 10000,
    .memory_kib = 900,
    .space_kib = 90,
    .disk_operations = 500,
    .disk_kib = 1280,
    .network_kib = 2000,
    .safe_memory_kib = 1000,
    .safe_space_kib = 100,
};

static demand_claim claim_of(const demand *job) {
    demand_claim claim = {.unknown = UINT32_MAX};
    return demand_claim_of(job, &claim) ? claim : (demand_claim){.unknown = UINT32_MAX};
}

static void t_a_job_with_one_core_claims_two_thirds_of_it(ctest_t *test) {
    demand_claim claim = claim_of(&g_plain);
    CHECK_EQ_U64(test, claim.processor_milli, 666);
    CHECK_EQ_U64(test, claim.memory_kib, 1000);
    CHECK_EQ_U64(test, claim.space_kib, 100);
    CHECK_EQ_U64(test, claim.disk_operations_per_s, 50);
    CHECK_EQ_U64(test, claim.network_kib_per_s, 200);
    CHECK_EQ_U64(test, claim.unknown, 0);
}

static void t_a_job_with_16_cores(ctest_t *test) {
    demand job = g_plain;
    job.processor_ms = 160000;
    CHECK_EQ_U64(test, claim_of(&job).processor_milli, 10666);
}

static void t_few_large_writes_count_by_their_size(ctest_t *test) {
    demand job = g_plain;
    job.disk_operations = 10;
    job.disk_kib = 1280000;
    CHECK_EQ_U64(test, claim_of(&job).disk_operations_per_s, 1000);
}

static void t_many_small_writes_count_by_their_number(ctest_t *test) {
    demand job = g_plain;
    job.disk_operations = 30000;
    job.disk_kib = 120000;
    CHECK_EQ_U64(test, claim_of(&job).disk_operations_per_s, 3000);
}

static void no_claim(ctest_t *test, const demand *job) {
    demand_claim claim = {.memory_kib = 7, .unknown = 8};
    CHECK(test, !demand_claim_of(job, &claim));
    CHECK_EQ_U64(test, claim.memory_kib, 7);
    CHECK_EQ_U64(test, claim.unknown, 8);
}

static void t_an_unknown_memory_gives_no_claim(ctest_t *test) {
    demand job = g_plain;
    job.safe_memory_kib = DEMAND_UNKNOWN;
    no_claim(test, &job);
}

static void t_an_unknown_disk_space_gives_no_claim(ctest_t *test) {
    demand job = g_plain;
    job.safe_space_kib = DEMAND_UNKNOWN;
    no_claim(test, &job);
}

static void t_expected_memory_and_space_are_not_needed(ctest_t *test) {
    demand job = g_plain;
    job.memory_kib = DEMAND_UNKNOWN;
    job.space_kib = DEMAND_UNKNOWN;
    CHECK_EQ_U64(test, claim_of(&job).unknown, 0);
}

static void no_disk(ctest_t *test, const demand *job) {
    demand_claim claim = claim_of(job);
    CHECK_EQ_U64(test, claim.disk_operations_per_s, 0);
    CHECK_EQ_U64(test, claim.unknown, DEMAND_NO_DISK);
    CHECK_EQ_U64(test, claim.network_kib_per_s, 200);
}

static void t_unknown_disk_operations_claim_nothing_and_are_marked(ctest_t *test) {
    demand job = g_plain;
    job.disk_operations = DEMAND_UNKNOWN;
    no_disk(test, &job);
    job.disk_kib = DEMAND_UNKNOWN;
    no_disk(test, &job);
    job.disk_operations = 500;
    no_disk(test, &job);
}

static void t_unknown_network_claims_nothing_and_is_marked(ctest_t *test) {
    demand job = g_plain;
    job.network_kib = DEMAND_UNKNOWN;
    CHECK_EQ_U64(test, claim_of(&job).network_kib_per_s, 0);
    CHECK_EQ_U64(test, claim_of(&job).unknown, DEMAND_NO_NETWORK);
    CHECK_EQ_U64(test, claim_of(&job).disk_operations_per_s, 50);
}

static void t_unknown_processor_time_claims_nothing_and_is_marked(ctest_t *test) {
    demand job = g_plain;
    job.processor_ms = DEMAND_UNKNOWN;
    CHECK_EQ_U64(test, claim_of(&job).processor_milli, 0);
    CHECK_EQ_U64(test, claim_of(&job).unknown, DEMAND_NO_PROCESSOR);
}

static void t_a_known_nothing_is_not_marked(ctest_t *test) {
    demand job = g_plain;
    job.processor_ms = 0;
    job.disk_operations = 0;
    job.disk_kib = 0;
    job.network_kib = 0;
    CHECK_EQ_U64(test, claim_of(&job).unknown, 0);
}

static void only_the_hard_two(ctest_t *test, uint32_t run_ms) {
    demand job = g_plain;
    demand_claim claim;
    job.run_ms = run_ms;
    claim = claim_of(&job);
    CHECK_EQ_U64(test, claim.unknown, DEMAND_NO_PROCESSOR | DEMAND_NO_DISK | DEMAND_NO_NETWORK);
    CHECK_EQ_U64(test, claim.processor_milli + claim.disk_operations_per_s + claim.network_kib_per_s, 0);
    CHECK_EQ_U64(test, claim.memory_kib, 1000);
}

static void t_no_run_time_gives_no_rate(ctest_t *test) {
    only_the_hard_two(test, 0);
    only_the_hard_two(test, DEMAND_UNKNOWN);
}

static void t_the_largest_values_stop_at_the_largest(ctest_t *test) {
    demand job = {1,
                  DEMAND_LARGEST,
                  DEMAND_LARGEST,
                  DEMAND_LARGEST,
                  DEMAND_LARGEST,
                  DEMAND_LARGEST,
                  DEMAND_LARGEST,
                  DEMAND_LARGEST,
                  DEMAND_LARGEST};
    demand_claim claim = claim_of(&job);
    CHECK_EQ_U64(test, claim.processor_milli, DEMAND_LARGEST);
    CHECK_EQ_U64(test, claim.memory_kib, DEMAND_LARGEST);
    CHECK_EQ_U64(test, claim.space_kib, DEMAND_LARGEST);
    CHECK_EQ_U64(test, claim.disk_operations_per_s, DEMAND_LARGEST);
    CHECK_EQ_U64(test, claim.network_kib_per_s, DEMAND_LARGEST);
    CHECK_EQ_U64(test, claim.unknown, 0);
    job.run_ms = DEMAND_LARGEST;
    claim = claim_of(&job);
    CHECK_EQ_U64(test, claim.processor_milli, 666);
    CHECK_EQ_U64(test, claim.disk_operations_per_s, 1000);
    CHECK_EQ_U64(test, claim.network_kib_per_s, 1000);
}

static void t_a_session_claims_its_rest_and_names_its_burst(ctest_t *test) {
    demand_session session = {.rest = g_plain, .safe_peak_kib = 5000};
    demand_claim rest = {0};
    uint32_t burst_kib = 7;
    CHECK(test, demand_session_of(&session, &rest, &burst_kib));
    CHECK_EQ_U64(test, rest.memory_kib, 1000);
    CHECK_EQ_U64(test, rest.processor_milli, 666);
    CHECK_EQ_U64(test, burst_kib, 4000);
}

static void t_a_peak_below_the_rest_is_no_burst(ctest_t *test) {
    demand_session session = {.rest = g_plain, .safe_peak_kib = 999};
    demand_claim rest = {0};
    uint32_t burst_kib = 7;
    CHECK(test, demand_session_of(&session, &rest, &burst_kib));
    CHECK_EQ_U64(test, burst_kib, 0);
}

static void t_a_session_without_a_hard_figure_gives_no_claim(ctest_t *test) {
    demand_session session = {.rest = g_plain, .safe_peak_kib = DEMAND_UNKNOWN};
    demand_claim rest = {.memory_kib = 6};
    uint32_t burst_kib = 7;
    CHECK(test, !demand_session_of(&session, &rest, &burst_kib));
    session.safe_peak_kib = 5000;
    session.rest.safe_space_kib = DEMAND_UNKNOWN;
    CHECK(test, !demand_session_of(&session, &rest, &burst_kib));
    CHECK_EQ_U64(test, rest.memory_kib, 6);
    CHECK_EQ_U64(test, burst_kib, 7);
}

CTEST_SUITE("demand",
            {"a_job_with_one_core_claims_two_thirds_of_it", t_a_job_with_one_core_claims_two_thirds_of_it},
            {"a_job_with_16_cores", t_a_job_with_16_cores},
            {"few_large_writes_count_by_their_size", t_few_large_writes_count_by_their_size},
            {"many_small_writes_count_by_their_number", t_many_small_writes_count_by_their_number},
            {"an_unknown_memory_gives_no_claim", t_an_unknown_memory_gives_no_claim},
            {"an_unknown_disk_space_gives_no_claim", t_an_unknown_disk_space_gives_no_claim},
            {"expected_memory_and_space_are_not_needed", t_expected_memory_and_space_are_not_needed},
            {"unknown_disk_operations_claim_nothing_and_are_marked", t_unknown_disk_operations_claim_nothing_and_are_marked},
            {"unknown_network_claims_nothing_and_is_marked", t_unknown_network_claims_nothing_and_is_marked},
            {"unknown_processor_time_claims_nothing_and_is_marked", t_unknown_processor_time_claims_nothing_and_is_marked},
            {"a_known_nothing_is_not_marked", t_a_known_nothing_is_not_marked},
            {"no_run_time_gives_no_rate", t_no_run_time_gives_no_rate},
            {"the_largest_values_stop_at_the_largest", t_the_largest_values_stop_at_the_largest},
            {"a_session_claims_its_rest_and_names_its_burst", t_a_session_claims_its_rest_and_names_its_burst},
            {"a_peak_below_the_rest_is_no_burst", t_a_peak_below_the_rest_is_no_burst},
            {"a_session_without_a_hard_figure_gives_no_claim", t_a_session_without_a_hard_figure_gives_no_claim})
