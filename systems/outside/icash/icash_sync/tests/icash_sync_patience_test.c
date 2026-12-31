#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { SHORT_MS = 5000, DETAIL_MS = 10000, LIST_MS = 15000, RECEIPT = 990, LOCAL_ITEM_KEY = 2, CATEGORY_KEY = 1, DAY_S = 86400 };

typedef struct read_case {
    uint16_t operation;
    uint32_t long_ms;
} read_case;

static const read_case reads[] = {
    {ICASH_OP_GROUPS, LIST_MS}, {ICASH_OP_ITEMS, LIST_MS}, {ICASH_OP_COMPLETED, LIST_MS}, {ICASH_OP_DELETED, LIST_MS},
    {ICASH_OP_OPEN, LIST_MS}, {ICASH_OP_RECEIPT, DETAIL_MS}, {ICASH_OP_BACKFILL, LIST_MS}, {ICASH_OP_LINES, DETAIL_MS},
};

static icash_sync_sync image;

static uint32_t limit_now(uint16_t operation) {
    outcall_want want;
    image.left_s[ICASH_SYNC_COUNT_RETRY] = 0;
    image.left_s[ICASH_SYNC_COUNT_PAUSE] = 0;
    if (!icash_sync_bench_preset(&image) || bench_tick_deliver(0) != EVTEST_OK) return 0;
    if (!icash_sync_bench_output(ICASH_OUTCALL_WANT, &want, sizeof want) || want.operation != operation) return 0;
    return want.budget_ms;
}

static void make_backfill(uint16_t operation) {
    if (operation != ICASH_OP_BACKFILL && operation != ICASH_OP_LINES) return;
    image.backfill.from_utc = BENCH_NOON - 30 * DAY_S;
    image.backfill.until_utc = BENCH_NOON - DAY_S;
    image.backfill.listing = 1;
    if (operation == ICASH_OP_BACKFILL) return;
    image.backfill.queue[0] = RECEIPT;
    image.backfill.queue_len = 1;
}

static void make_due(uint16_t operation) {
    image.pull_active = operation == ICASH_OP_GROUPS || operation == ICASH_OP_ITEMS;
    image.pull_phase = operation == ICASH_OP_ITEMS ? ICASH_SYNC_PHASE_ITEMS : ICASH_SYNC_PHASE_GROUPS;
    image.pass_active = operation == ICASH_OP_COMPLETED;
    image.deleted_active = operation == ICASH_OP_DELETED;
    image.open_active = operation == ICASH_OP_OPEN;
    image.queue_len = operation == ICASH_OP_RECEIPT;
    image.queue[image.queue_head] = RECEIPT;
    memset(&image.backfill, 0, sizeof image.backfill);
    make_backfill(operation);
}

static uint32_t limit_of(uint16_t operation) {
    if (!bench_quiet()) return 0;
    image = *bench_sync();
    make_due(operation);
    return limit_now(operation);
}

static bool ends(uint16_t operation, uint8_t outcome) {
    icash_arg arg = bench_arg(icash_sync_bench_now(), 0);
    icash_done done = bench_done(ICASH_ANSWER_HTTP_ERROR, 0, 0);
    if (outcome == OUTCALL_OUTCOME_OK) done = bench_done(ICASH_ANSWER_DATA, 0, 0);
    return bench_in_flight(operation, &arg) && bench_finish(&done, outcome);
}

static bool row_holds(const read_case *read) {
    const uint32_t limits[] = {SHORT_MS, SHORT_MS, read->long_ms, SHORT_MS, SHORT_MS, read->long_ms};
    for (uint32_t index = 0; index < sizeof limits / sizeof limits[0]; index++) {
        if (limit_of(read->operation) != limits[index] || !ends(read->operation, OUTCALL_OUTCOME_TIMEOUT)) return false;
    }
    return true;
}

static void t_every_read_waits_short_short_long(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof reads / sizeof reads[0]; index++) {
        CHECK(test, icash_sync_bench_reset() && row_holds(&reads[index]));
    }
}

static void t_a_quick_answer_between_does_not_keep_a_slow_list_short(ctest_t *test) {
    CHECK(test, icash_sync_bench_reset());
    for (uint32_t round = 0; round < 2; round++) {
        CHECK_EQ_U64(test, limit_of(ICASH_OP_COMPLETED), SHORT_MS);
        CHECK(test, ends(ICASH_OP_COMPLETED, OUTCALL_OUTCOME_TIMEOUT));
        CHECK(test, ends(ICASH_OP_RECEIPT, OUTCALL_OUTCOME_OK));
    }
    CHECK_EQ_U64(test, limit_of(ICASH_OP_RECEIPT), SHORT_MS);
    CHECK_EQ_U64(test, limit_of(ICASH_OP_COMPLETED), LIST_MS);
}

static void t_an_answer_and_a_new_start_begin_the_count_again(ctest_t *test) {
    CHECK(test, icash_sync_bench_reset());
    for (uint32_t round = 0; round < 2; round++) CHECK(test, ends(ICASH_OP_OPEN, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_U64(test, limit_of(ICASH_OP_OPEN), LIST_MS);
    CHECK(test, ends(ICASH_OP_OPEN, OUTCALL_OUTCOME_OK));
    CHECK_EQ_U64(test, limit_of(ICASH_OP_OPEN), SHORT_MS);
    for (uint32_t round = 0; round < 2; round++) CHECK(test, ends(ICASH_OP_OPEN, OUTCALL_OUTCOME_TIMEOUT));
    CHECK_EQ_I64(test, icash_sync_bench_start(), EVTEST_OK);
    CHECK_EQ_U64(test, limit_of(ICASH_OP_OPEN), SHORT_MS);
}

static bool write_waits(uint16_t operation) {
    if (operation == ICASH_OP_ADD) return bench_pos_change(BENCH_CHANGE, BENCH_REV, BENCH_KEY, POS_CHANGE_ADD);
    if (operation == ICASH_OP_GROUP_ADD) return bench_pos_category_add(BENCH_CATEGORY_CHANGE, 1, CATEGORY_KEY, "Invented Specials");
    if (operation == ICASH_OP_GROUP_UPDATE) {
        return bench_pos_group(BENCH_GROUP, "Invented Beers", POS_CATEGORY_FLAG_LISTED) &&
               bench_pos_category_update(BENCH_CATEGORY_CHANGE, 3, BENCH_GROUP, "Invented Ales");
    }
    return bench_pos_item(LOCAL_ITEM_KEY, BENCH_POS_ID) &&
           bench_pos_change(BENCH_CHANGE, BENCH_REV, LOCAL_ITEM_KEY, POS_CHANGE_UPDATE);
}

static uint32_t write_limit(uint16_t operation, uint32_t late) {
    if (!icash_sync_bench_reset() || !bench_quiet() || !write_waits(operation)) return 0;
    image = *bench_sync();
    image.groups_listed = 1;
    image.late = late;
    return limit_now(operation);
}

static void t_a_write_keeps_its_own_limit(ctest_t *test) {
    static const uint16_t writes[] = {ICASH_OP_ADD, ICASH_OP_UPDATE, ICASH_OP_GROUP_ADD, ICASH_OP_GROUP_UPDATE};
    for (uint32_t index = 0; index < sizeof writes / sizeof writes[0]; index++) {
        CHECK_EQ_U64(test, write_limit(writes[index], 0), DETAIL_MS);
        CHECK_EQ_U64(test, write_limit(writes[index], UINT32_MAX), DETAIL_MS);
    }
}

CTEST_SUITE("icash_sync_patience",
            {"every_read_waits_short_short_long", t_every_read_waits_short_short_long},
            {"a_quick_answer_between_does_not_keep_a_slow_list_short",
             t_a_quick_answer_between_does_not_keep_a_slow_list_short},
            {"an_answer_and_a_new_start_begin_the_count_again", t_an_answer_and_a_new_start_begin_the_count_again},
            {"a_write_keeps_its_own_limit", t_a_write_keeps_its_own_limit})
