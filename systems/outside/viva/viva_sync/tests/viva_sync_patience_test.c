#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { SHORT_MS = 5000, LONG_MS = 15000 };

static viva_sync_sync image;

static void make_due(uint16_t operation) {
    static const uint16_t count_of[] = {
        [VIVA_OP_WALLETS] = VIVA_SYNC_COUNT_WALLETS,
        [VIVA_OP_BENEFICIARIES] = VIVA_SYNC_COUNT_BENEFICIARIES,
        [VIVA_OP_ACCOUNT_TXNS] = VIVA_SYNC_COUNT_ACCOUNT,
        [VIVA_OP_TOKEN] = VIVA_SYNC_COUNT_ACCOUNT,
    };
    image.left_s[VIVA_SYNC_COUNT_SPACING] = 0;
    image.left_s[VIVA_SYNC_COUNT_RETRY] = 0;
    image.account_active = 0;
    image.pass_active = 0;
    image.pass_wanted = operation == VIVA_OP_SALES;
    if (operation != VIVA_OP_SALES) image.left_s[count_of[operation]] = 0;
    if (operation == VIVA_OP_TOKEN) image.left_s[VIVA_SYNC_COUNT_TOKEN] = 0;
}

static uint32_t limit_of(uint16_t operation) {
    outcall_want want;
    if (!viva_sync_bench_quiet()) return 0;
    image = *viva_sync_bench_sync();
    make_due(operation);
    if (!viva_sync_bench_preset(&image) || viva_sync_bench_tick_deliver(0) != EVTEST_OK) return 0;
    if (!viva_sync_bench_output(VIVA_OUTCALL_WANT, &want, sizeof want) || want.operation != operation) return 0;
    return want.budget_ms;
}

static bool ends(uint16_t operation, uint8_t outcome) {
    viva_done done = viva_sync_bench_done(VIVA_ANSWER_DATA, VIVA_DONE_LIST_COMPLETE, 0);
    return viva_sync_bench_call(operation) && viva_sync_bench_finish(&done, outcome);
}

static bool open_with_keys(void) {
    return viva_sync_bench_reset() && viva_sync_bench_account_keys(1);
}

static bool row_holds(uint16_t operation) {
    static const uint32_t limits[] = {SHORT_MS, SHORT_MS, LONG_MS, SHORT_MS, SHORT_MS, LONG_MS};
    for (uint32_t index = 0; index < sizeof limits / sizeof limits[0]; index++) {
        if (limit_of(operation) != limits[index] || !ends(operation, OUTCALL_OUTCOME_TIMEOUT)) return false;
    }
    return true;
}

static void t_every_read_waits_short_short_long(ctest_t *test) {
    for (uint16_t operation = VIVA_OP_SALES; operation <= VIVA_OP_TOKEN; operation++) {
        CHECK(test, open_with_keys() && row_holds(operation));
    }
}

static void t_a_quick_answer_between_does_not_keep_a_slow_list_short(ctest_t *test) {
    CHECK(test, open_with_keys());
    for (uint32_t round = 0; round < 2; round++) {
        CHECK_EQ_U64(test, limit_of(VIVA_OP_SALES), SHORT_MS);
        CHECK(test, ends(VIVA_OP_SALES, OUTCALL_OUTCOME_TIMEOUT));
        CHECK(test, ends(VIVA_OP_WALLETS, OUTCALL_OUTCOME_OK));
    }
    CHECK_EQ_U64(test, limit_of(VIVA_OP_WALLETS), SHORT_MS);
    CHECK_EQ_U64(test, limit_of(VIVA_OP_SALES), LONG_MS);
}

static void t_an_answer_and_a_new_start_begin_the_count_again(ctest_t *test) {
    CHECK(test, open_with_keys());
    for (uint32_t round = 0; round < 2; round++) CHECK(test, ends(VIVA_OP_WALLETS, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, limit_of(VIVA_OP_WALLETS), LONG_MS);
    CHECK(test, ends(VIVA_OP_WALLETS, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, limit_of(VIVA_OP_WALLETS), SHORT_MS);
    for (uint32_t round = 0; round < 2; round++) CHECK(test, ends(VIVA_OP_WALLETS, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_I64(test, viva_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, limit_of(VIVA_OP_WALLETS), SHORT_MS);
}

CTEST_SUITE("viva_sync_patience",
            {"every_read_waits_short_short_long", t_every_read_waits_short_short_long},
            {"a_quick_answer_between_does_not_keep_a_slow_list_short",
             t_a_quick_answer_between_does_not_keep_a_slow_list_short},
            {"an_answer_and_a_new_start_begin_the_count_again", t_an_answer_and_a_new_start_begin_the_count_again})
