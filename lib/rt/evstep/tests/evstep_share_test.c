#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/expect.h"
#include "lib/rt/evstep/tests/fill.h"
#include "lib/rt/evstep/tests/share.h"

static lab_kit *shared(ctest_t *test, const share_order *order, evstep_rc expected) {
    lab_kit *kit = evstep_kit_open(&fill_application, EVWIRE_STRICT);
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    share_input(kit, order);
    CHECK_EQ_I64(test, evstep_kit_run(kit), expected);
    return kit;
}

static void refused(ctest_t *test, const share_order *order, ev_refusal reason) {
    lab_kit *kit = shared(test, order, EVSTEP_REFUSED);
    ev_step_refused want = expect_want(reason, PUMP_SHARE, PUMP_OUT);
    expect_refusal(test, kit, &want);
}

static void t_records_up_to_the_bytes_of_their_row_run(ctest_t *test) {
    const share_order order = {.count = 4, .tails = {9, 9, 9, 9}};
    expect_done(test, shared(test, &order, EVSTEP_DONE), 5);
}

static void t_one_byte_past_the_bytes_of_a_row_is_too_many(ctest_t *test) {
    const share_order order = {.count = 4, .tails = {9, 9, 9, 10}};
    refused(test, &order, EV_REFUSED_TOO_MANY_EMITS);
}

static void t_the_number_of_records_still_counts_beside_the_bytes(ctest_t *test) {
    const share_order most = {.count = SHARE_MOST, .tails = {0}};
    const share_order more = {.count = SHARE_MOST + 1, .tails = {0}};
    expect_done(test, shared(test, &most, EVSTEP_DONE), 1u + SHARE_MOST);
    refused(test, &more, EV_REFUSED_TOO_MANY_EMITS);
}

static void t_the_bytes_begin_anew_in_every_step(ctest_t *test) {
    const share_order order = {.count = 4, .tails = {9, 9, 9, 9}};
    lab_kit *kit = shared(test, &order, EVSTEP_DONE);
    kit->input.head.seq = kit->result.next_seq;
    CHECK_EQ_I64(test, evstep_kit_run(kit), EVSTEP_DONE);
}

static void t_a_record_made_longer_after_its_commit_is_refused_at_the_return(ctest_t *test) {
    const share_order order = {.swell = true, .count = 4, .tails = {9, 9, 9, 9}};
    refused(test, &order, EV_REFUSED_INVALID_EMIT);
}

static void t_a_longer_record_within_the_bytes_runs(ctest_t *test) {
    const share_order order = {.swell = true, .count = 4, .tails = {1, 1, 1, 1}};
    expect_done(test, shared(test, &order, EVSTEP_DONE), 5);
}

static void t_the_bound_counts_the_bytes_once(ctest_t *test) {
    const share_order order = {.count = SHARE_MOST, .tails = {1, 1, 1, 1, 16}};
    lab_kit *kit = shared(test, &order, EVSTEP_DONE);
    CHECK_EQ_U64(test, evplan_step_bound(&kit->plan, 0, PUMP_SHARE, false), SHARE_BOUND);
    CHECK(test, kit->area.used <= SHARE_BOUND);
}

CTEST_SUITE("evstep_share",
            {"records_up_to_the_bytes_of_their_row_run", t_records_up_to_the_bytes_of_their_row_run},
            {"one_byte_past_the_bytes_of_a_row_is_too_many", t_one_byte_past_the_bytes_of_a_row_is_too_many},
            {"the_number_of_records_still_counts_beside_the_bytes", t_the_number_of_records_still_counts_beside_the_bytes},
            {"the_bytes_begin_anew_in_every_step", t_the_bytes_begin_anew_in_every_step},
            {"a_record_made_longer_after_its_commit_is_refused_at_the_return",
             t_a_record_made_longer_after_its_commit_is_refused_at_the_return},
            {"a_longer_record_within_the_bytes_runs", t_a_longer_record_within_the_bytes_runs},
            {"the_bound_counts_the_bytes_once", t_the_bound_counts_the_bytes_once})
