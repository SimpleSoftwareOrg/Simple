#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/sessioncast/tests/sessioncast_kit.h"

enum { FIFTY = 50, REST = 350, PEAK = 5800, MOST = 1000, STEP = 97 };

static demand_session session_with(uint32_t rest_kib, uint32_t peak_kib) {
    sessioncast_answer answer;
    sessioncast_figures first = sessioncast_kit_all(DEMAND_UNKNOWN);
    first.of[SESSIONCAST_REST_KIB] = rest_kib;
    first.of[SESSIONCAST_PEAK_KIB] = peak_kib;
    sessioncast_kit_begin(1);
    answer = sessioncast_kit_ask(sessioncast_kit_who(1), first);
    return sessioncast_session_of(&answer);
}

static uint32_t fit(uint32_t rest_kib, uint32_t peak_kib, uint32_t memory_kib) {
    demand_session session = session_with(rest_kib, peak_kib);
    sessioncast_mix mix = {.sessions = &session, .count = 1, .most = MOST, .memory_kib = memory_kib};
    return sessioncast_fit(&mix);
}

static void t_fifty_sessions_at_rest_need_two_peaks_not_fifty(ctest_t *test) {
    uint32_t needed = FIFTY * REST + 2 * (PEAK - REST);
    CHECK_EQ_U64(test, fit(REST, PEAK, needed), FIFTY);
    CHECK_EQ_U64(test, fit(REST, PEAK, needed - 1), FIFTY - 1);
}

static void t_one_session_needs_its_own_peak(ctest_t *test) {
    CHECK_EQ_U64(test, fit(REST, PEAK, PEAK - 1), 0);
    CHECK_EQ_U64(test, fit(REST, PEAK, PEAK), 1);
    CHECK_EQ_U64(test, fit(REST, PEAK, 2 * PEAK - 1), 1);
    CHECK_EQ_U64(test, fit(REST, PEAK, 2 * PEAK), 2);
}

static void t_the_two_largest_peaks_of_a_mix_count(ctest_t *test) {
    demand_session sessions[] = {session_with(10, 110), session_with(10, 510), session_with(10, 310)};
    sessioncast_mix mix = {.sessions = sessions, .count = 3, .most = 3, .memory_kib = 830};
    CHECK_EQ_U64(test, sessioncast_fit(&mix), 3);
    mix.memory_kib = 829;
    CHECK_EQ_U64(test, sessioncast_fit(&mix), 2);
    mix.memory_kib = 1070;
    mix.most = MOST;
    CHECK_EQ_U64(test, sessioncast_fit(&mix), 7);
}

static void t_the_count_ends_at_the_most_that_was_asked(ctest_t *test) {
    demand_session session = session_with(0, 0);
    sessioncast_mix mix = {.sessions = &session, .count = 1, .most = 12};
    CHECK_EQ_U64(test, sessioncast_fit(&mix), 12);
    mix.count = 0;
    CHECK_EQ_U64(test, sessioncast_fit(&mix), 0);
}

static void t_a_session_with_unknown_memory_ends_the_count(ctest_t *test) {
    demand_session sessions[] = {session_with(1, 1), session_with(1, DEMAND_UNKNOWN)};
    sessioncast_mix mix = {.sessions = sessions, .count = 2, .most = MOST, .memory_kib = MOST};
    CHECK_EQ_U64(test, sessioncast_fit(&mix), 1);
    sessions[1] = session_with(DEMAND_UNKNOWN, 1);
    CHECK_EQ_U64(test, sessioncast_fit(&mix), 1);
}

static void t_the_count_agrees_with_a_plain_sum(ctest_t *test) {
    uint32_t wrong = 0;
    demand_session sessions[] = {session_with(20, 900), session_with(70, 60), session_with(35, 1200)};
    for (uint32_t memory_kib = 0; memory_kib < MOST * STEP; memory_kib += STEP) {
        sessioncast_mix mix = {.sessions = sessions, .count = 3, .most = MOST, .memory_kib = memory_kib};
        if (sessioncast_fit(&mix) != sessioncast_kit_plain_fit(&mix)) wrong++;
    }
    CHECK_EQ_U64(test, wrong, 0);
}

static void t_a_forecast_becomes_a_session(ctest_t *test) {
    sessioncast_answer answer;
    demand_session session;
    demand_claim rest;
    uint32_t burst_kib = 0;
    sessioncast_kit_begin(8);
    for (uint32_t index = 1; index <= 3; index++) {
        sessioncast_figures used = {{index * 1000, index * 300, index * 10, index * 400, index * 7, index * 9}};
        (void)sessioncast_kit_add(sessioncast_kit_who(1), used, false);
    }
    answer = sessioncast_kit_ask(sessioncast_kit_who(1), sessioncast_kit_all(DEMAND_UNKNOWN));
    session = sessioncast_session_of(&answer);
    CHECK(test, demand_session_of(&session, &rest, &burst_kib));
    CHECK_EQ_U64(test, rest.memory_kib, 30);
    CHECK_EQ_U64(test, burst_kib, 1500 - 30);
    CHECK_EQ_U64(test, rest.space_kib, 21);
    CHECK_EQ_U64(test, rest.processor_milli, 200);
    CHECK_EQ_U64(test, rest.unknown, DEMAND_NO_DISK | DEMAND_NO_NETWORK);
    CHECK_EQ_U64(test, session.rest.run_ms, 2000);
    CHECK_EQ_U64(test, session.rest.memory_kib, 20);
    CHECK_EQ_U64(test, session.rest.space_kib, 14);
    CHECK_EQ_U64(test, session.rest.disk_kib, 18);
}

CTEST_SUITE("sessioncast_fit",
            {"fifty_sessions_at_rest_need_two_peaks_not_fifty", t_fifty_sessions_at_rest_need_two_peaks_not_fifty},
            {"one_session_needs_its_own_peak", t_one_session_needs_its_own_peak},
            {"the_two_largest_peaks_of_a_mix_count", t_the_two_largest_peaks_of_a_mix_count},
            {"the_count_ends_at_the_most_that_was_asked", t_the_count_ends_at_the_most_that_was_asked},
            {"a_session_with_unknown_memory_ends_the_count", t_a_session_with_unknown_memory_ends_the_count},
            {"the_count_agrees_with_a_plain_sum", t_the_count_agrees_with_a_plain_sum},
            {"a_forecast_becomes_a_session", t_a_forecast_becomes_a_session})
