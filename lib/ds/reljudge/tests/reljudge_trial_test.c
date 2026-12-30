#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/reljudge/reljudge.h"
#include "lib/ds/reljudge/tests/reljudge_kit.h"

enum { ORDERS = 5000, SEED = 7, CUSTOMERS = 4096, LOYAL_FROM = 5000, OLD_RATE = 200, FRENCH_RATE = 250, GERMANY = 276, BULGARIA = 100 };
enum { TRIAL_CHANGED = 1061, TRIAL_SEEN = 16, TRIAL_FIRST_SEEN = 998 };

typedef struct outcome {
    uint32_t verdicts[RELJUDGE_WRONG + 1];
    uint32_t first_wrong;
} outcome;

static int64_t g_paid[CUSTOMERS];

static uint64_t mixed(uint64_t value) {
    value = (value ^ (value >> 33)) * 0xFF51AFD7ED558CCDu;
    value = (value ^ (value >> 33)) * 0xC4CEB9FE1A85EC53u;
    return value ^ (value >> 33);
}

static reljudge_kit_fee order_of(uint32_t number, uint32_t *customer) {
    static const uint16_t countries[] = {KIT_BRITAIN, KIT_BRITAIN, KIT_FRANCE, KIT_FRANCE, GERMANY,
                                         GERMANY,     GERMANY,     BULGARIA,   BULGARIA,   BULGARIA};
    uint64_t random = mixed((uint64_t)number * 31 + SEED);
    *customer = (uint32_t)((random >> 32) % CUSTOMERS);
    return reljudge_kit_fee_of(countries[*customer % 10], 100 + (int64_t)(random % 49900), 0);
}

static int64_t fee_at(int64_t rate, int64_t price, int64_t paid) {
    int64_t fee = (price * rate + 5000) / 10000;
    return paid >= LOYAL_FROM ? (fee * 9 + 5) / 10 : fee;
}

static outcome run(uint16_t broken_country) {
    reljudge_row row = reljudge_kit_french_fee();
    outcome result = {0};
    for (uint32_t index = 0; index < CUSTOMERS; index++) g_paid[index] = 0;
    for (uint32_t number = 1; number <= ORDERS; number++) {
        uint32_t customer = 0;
        reljudge_kit_fee before = order_of(number, &customer);
        reljudge_kit_fee after = before;
        reljudge_verdict verdict;
        int64_t rate = before.country == KIT_FRANCE ? FRENCH_RATE : OLD_RATE;
        before.fee = fee_at(OLD_RATE, before.price, g_paid[customer]);
        after.fee = fee_at(rate, before.price, g_paid[customer]) + (before.country == broken_country);
        g_paid[customer] += before.fee;
        verdict = reljudge_kit_fees(&row, &before, &after).verdict;
        result.verdicts[verdict]++;
        if (verdict == RELJUDGE_WRONG && result.first_wrong == 0) result.first_wrong = number;
    }
    return result;
}

static void t_one_cent_inside_the_range_is_not_seen(ctest_t *test) {
    outcome result = run(KIT_FRANCE);
    CHECK_EQ_U64(test, result.verdicts[RELJUDGE_WRONG], TRIAL_SEEN);
    CHECK_EQ_U64(test, result.verdicts[RELJUDGE_WANTED], TRIAL_CHANGED - TRIAL_SEEN);
    CHECK_EQ_U64(test, result.first_wrong, TRIAL_FIRST_SEEN);
}

static void t_one_cent_in_another_country_is_seen_every_time(ctest_t *test) {
    outcome result = run(KIT_BRITAIN);
    CHECK_EQ_U64(test, result.verdicts[RELJUDGE_WANTED], TRIAL_CHANGED);
    CHECK_EQ_U64(test, result.verdicts[RELJUDGE_WRONG], 992);
    CHECK_EQ_U64(test, result.first_wrong, 3);
}

static void t_the_right_version_stays_quiet(ctest_t *test) {
    outcome result = run(0);
    CHECK_EQ_U64(test, result.verdicts[RELJUDGE_WRONG], 0);
    CHECK_EQ_U64(test, result.verdicts[RELJUDGE_WANTED], TRIAL_CHANGED);
}

CTEST_SUITE("reljudge_trial",
            {"one_cent_inside_the_range_is_not_seen", t_one_cent_inside_the_range_is_not_seen},
            {"one_cent_in_another_country_is_seen_every_time", t_one_cent_in_another_country_is_seen_every_time},
            {"the_right_version_stays_quiet", t_the_right_version_stays_quiet})
