#include "ctest/ctest.h"
#include "tools/parity/cases/calendar/calcase_cases.h"
#include "tools/parity/seeds/typical_venue.h"

static void t_the_empty_seed_has_no_raw(ctest_t *test) {
    core_str_t raw;
    CHECK(test, !calcase_seed_raw(CALCASE_SEED_EMPTY, &raw));
}

static void t_every_other_seed_has_a_raw(ctest_t *test) {
    core_str_t raw;
    for (int seed = CALCASE_SEED_TYPICAL; seed <= CALCASE_SEED_CONFORMANCE; seed++) {
        CHECK(test, calcase_seed_raw((calcase_seed)seed, &raw));
        CHECK(test, raw.len > 0);
    }
}

static void t_the_typical_seed_is_the_shared_typical_file(ctest_t *test) {
    core_str_t raw;
    CHECK(test, calcase_seed_raw(CALCASE_SEED_TYPICAL, &raw));
    CHECK(test, raw.ptr == (const char *)parity_seed_typical_venue);
    CHECK_EQ_U64(test, raw.len, parity_seed_typical_venue_len);
}

CTEST_SUITE("calcase_seeds",
            {"the_empty_seed_has_no_raw", t_the_empty_seed_has_no_raw},
            {"every_other_seed_has_a_raw", t_every_other_seed_has_a_raw},
            {"the_typical_seed_is_the_shared_typical_file", t_the_typical_seed_is_the_shared_typical_file})
