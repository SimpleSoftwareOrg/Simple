#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evsource.h"

static void t_the_source_number_is_the_cause_of_the_head(ctest_t *test) {
    ev_head head = {.len = 8, .kind = EV_SCOPE_KINDS, .seq = 70, .cause = UINT64_MAX - 1u, .time_us = INT64_MIN};
    CHECK_EQ_U64(test, ev_source_seq(&head), UINT64_MAX - 1u);
    head.cause = 0;
    CHECK_EQ_U64(test, ev_source_seq(&head), 0);
}

CTEST_SUITE("evsource", {"the_source_number_is_the_cause_of_the_head", t_the_source_number_is_the_cause_of_the_head})
