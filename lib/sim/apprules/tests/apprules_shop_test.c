#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/apprules/tests/apprules_shop.h"

enum { DAY_STEPS = 7, STORED_BYTES = 128 };

typedef struct shop_step {
    uint64_t seq;
    apprules_shop_kind kind;
    apprules_shop_fact fact;
} shop_step;

static _Alignas(APPRULES_ALIGN) unsigned char shop_memory[APPRULES_SHOP_MEMORY];
static apprules shop_rules;

static bool begin(void) {
    apprules_config config = {.table = apprules_shop_table, .count = APPRULES_SHOP_RULES, .memory = shop_memory,
                              .memory_bytes = sizeof shop_memory};
    return apprules_init(&shop_rules, &config);
}

static bool see(shop_step step) {
    rawfile_record record = apprules_shop_record(step.seq, step.kind, &step.fact);
    return apprules_see(&shop_rules, &record);
}

static const apprules_row *row(apprules_shop_place place) {
    return apprules_row_at(&shop_rules, place);
}

static void t_r1_payments_never_exceed_the_price(ctest_t *test) {
    CHECK(test, begin());
    CHECK(test, see((shop_step){11, APPRULES_SHOP_OPENED, {5, 300}}));
    CHECK(test, see((shop_step){12, APPRULES_SHOP_PAID, {5, 200}}));
    CHECK(test, see((shop_step){13, APPRULES_SHOP_PAID, {5, 100}}));
    CHECK_EQ_I64(test, row(APPRULES_SHOP_PAYMENTS)->state, APPRULES_HOLDS);
    CHECK_EQ_U64(test, row(APPRULES_SHOP_PAYMENTS)->looked, 2);
    CHECK(test, apprules_first(&shop_rules) == NULL);
    CHECK(test, see((shop_step){14, APPRULES_SHOP_PAID, {5, 1}}));
    CHECK_EQ_I64(test, row(APPRULES_SHOP_PAYMENTS)->state, APPRULES_BROKEN);
    CHECK_EQ_U64(test, row(APPRULES_SHOP_PAYMENTS)->first.seq, 14);
}

static void t_r1_every_order_ends(ctest_t *test) {
    CHECK(test, begin());
    CHECK(test, see((shop_step){1, APPRULES_SHOP_OPENED, {5, 300}}));
    CHECK(test, see((shop_step){2, APPRULES_SHOP_CLOSED, {5, 0}}));
    CHECK(test, apprules_end(&shop_rules));
    CHECK_EQ_I64(test, row(APPRULES_SHOP_END)->state, APPRULES_HOLDS);
    CHECK_EQ_U64(test, row(APPRULES_SHOP_END)->looked, 1);
    CHECK_EQ_U64(test, apprules_broken(&shop_rules), 0);
}

static void t_a_rule_at_the_end_sees_an_order_without_an_end(ctest_t *test) {
    CHECK(test, begin());
    CHECK(test, see((shop_step){1, APPRULES_SHOP_OPENED, {5, 300}}));
    CHECK(test, see((shop_step){2, APPRULES_SHOP_OPENED, {6, 300}}));
    CHECK(test, see((shop_step){3, APPRULES_SHOP_CLOSED, {5, 0}}));
    CHECK_EQ_I64(test, row(APPRULES_SHOP_END)->state, APPRULES_NEVER_LOOKED);
    CHECK(test, apprules_end(&shop_rules));
    CHECK_EQ_I64(test, row(APPRULES_SHOP_END)->state, APPRULES_BROKEN);
    CHECK(test, row(APPRULES_SHOP_END)->first.at_end);
    CHECK_EQ_U64(test, row(APPRULES_SHOP_END)->first.seq, 3);
    CHECK(test, apprules_first(&shop_rules) == row(APPRULES_SHOP_END));
}

static void t_an_app_goes_on_after_the_rules_were_asked_at_the_end(ctest_t *test) {
    CHECK(test, begin());
    CHECK(test, apprules_end(&shop_rules));
    CHECK_EQ_I64(test, row(APPRULES_SHOP_END)->state, APPRULES_NEVER_LOOKED);
    CHECK(test, see((shop_step){1, APPRULES_SHOP_OPENED, {5, 300}}));
    CHECK(test, apprules_end(&shop_rules));
    CHECK(test, apprules_end(&shop_rules));
    CHECK_EQ_U64(test, row(APPRULES_SHOP_END)->broken, 2);
    CHECK(test, see((shop_step){2, APPRULES_SHOP_PAID, {5, 301}}));
    CHECK(test, !row(APPRULES_SHOP_PAYMENTS)->first.at_end);
    CHECK_EQ_U64(test, row(APPRULES_SHOP_PAYMENTS)->first.seq, 2);
}

static void t_the_first_broken_rule_is_kept_and_later_ones_are_counted(ctest_t *test) {
    CHECK(test, begin());
    CHECK(test, see((shop_step){1, APPRULES_SHOP_OPENED, {5, 10}}));
    CHECK(test, see((shop_step){2, APPRULES_SHOP_PAID, {5, 11}}));
    CHECK(test, see((shop_step){3, APPRULES_SHOP_PAID, {5, 1}}));
    CHECK(test, apprules_end(&shop_rules));
    CHECK(test, apprules_first(&shop_rules) == row(APPRULES_SHOP_PAYMENTS));
    CHECK_EQ_U64(test, apprules_first(&shop_rules)->first.seq, 2);
    CHECK_EQ_U64(test, apprules_first(&shop_rules)->broken, 2);
    CHECK_EQ_U64(test, apprules_first(&shop_rules)->looked, 2);
    CHECK_EQ_U64(test, apprules_broken(&shop_rules), 2);
}

static void t_a_broken_rule_stays_broken(ctest_t *test) {
    CHECK(test, begin());
    CHECK(test, see((shop_step){1, APPRULES_SHOP_OPENED, {5, 10}}));
    CHECK(test, see((shop_step){2, APPRULES_SHOP_PAID, {5, 11}}));
    CHECK(test, see((shop_step){3, APPRULES_SHOP_OPENED, {6, 10}}));
    CHECK(test, see((shop_step){4, APPRULES_SHOP_PAID, {6, 10}}));
    CHECK_EQ_I64(test, row(APPRULES_SHOP_PAYMENTS)->state, APPRULES_BROKEN);
    CHECK_EQ_U64(test, row(APPRULES_SHOP_PAYMENTS)->broken, 1);
    CHECK_EQ_U64(test, row(APPRULES_SHOP_PAYMENTS)->looked, 2);
}

static void t_r9_a_rule_without_a_check_is_not_checked(ctest_t *test) {
    CHECK(test, begin());
    CHECK_EQ_STR(test, apprules_word(row(APPRULES_SHOP_ONCE)->state), "not checked");
    CHECK(test, see((shop_step){1, APPRULES_SHOP_OPENED, {5, 300}}));
    CHECK(test, see((shop_step){2, APPRULES_SHOP_PAID, {5, 300}}));
    CHECK(test, see((shop_step){3, APPRULES_SHOP_CLOSED, {5, 0}}));
    CHECK(test, apprules_end(&shop_rules));
    CHECK_EQ_STR(test, apprules_word(row(APPRULES_SHOP_PAYMENTS)->state), "holds");
    CHECK_EQ_STR(test, apprules_word(row(APPRULES_SHOP_ONCE)->state), "not checked");
    CHECK_EQ_U64(test, row(APPRULES_SHOP_ONCE)->looked, 0);
}

static void t_a_broken_rule_is_told(ctest_t *test) {
    CHECK(test, begin());
    CHECK(test, see((shop_step){1, APPRULES_SHOP_OPENED, {5, 300}}));
    CHECK(test, see((shop_step){2, APPRULES_SHOP_PAID, {5, 301}}));
    CHECK_EQ_STR(test, apprules_word(row(APPRULES_SHOP_PAYMENTS)->state), "broken");
}

static void t_a_rule_that_never_looked_is_told(ctest_t *test) {
    CHECK(test, begin());
    CHECK(test, see((shop_step){1, APPRULES_SHOP_OPENED, {5, 300}}));
    CHECK(test, see((shop_step){2, APPRULES_SHOP_LOOKED, {5, 0}}));
    CHECK(test, see((shop_step){3, APPRULES_SHOP_CLOSED, {5, 0}}));
    CHECK(test, apprules_end(&shop_rules));
    CHECK_EQ_STR(test, apprules_word(row(APPRULES_SHOP_END)->state), "holds");
    CHECK_EQ_STR(test, apprules_word(row(APPRULES_SHOP_PAYMENTS)->state), "never looked");
    CHECK_EQ_U64(test, row(APPRULES_SHOP_PAYMENTS)->looked, 0);
}

static bool see_stored(shop_step step, const rawfile_origin *origin) {
    static _Alignas(APPRULES_ALIGN) unsigned char stored[STORED_BYTES];
    uint32_t at = (origin == NULL ? RAWFILE_EVENT_HEAD_AT : RAWFILE_RECEIVED_HEAD_AT) + EV_HEAD_BYTES;
    rawfile_event event = {.system = 2, .origin = origin, .head = apprules_shop_record(step.seq, step.kind, &step.fact).head};
    rawfile_record record;
    uint32_t size = rawfile_put_event(stored, sizeof stored, &event);
    if (size == 0) return false;
    memcpy(stored + at, &step.fact, sizeof step.fact);
    return rawfile_seal(stored, sizeof stored) && rawfile_parse(stored, size, 64, &record) &&
           apprules_see(&shop_rules, &record);
}

static void t_records_are_read_as_they_are_stored(ctest_t *test) {
    static const rawfile_origin origin = {.system = 9, .seq = 70, .offset = 64};
    CHECK(test, begin());
    CHECK(test, see_stored((shop_step){21, APPRULES_SHOP_OPENED, {5, 300}}, NULL));
    CHECK(test, see_stored((shop_step){22, APPRULES_SHOP_PAID, {5, 300}}, NULL));
    CHECK_EQ_I64(test, row(APPRULES_SHOP_PAYMENTS)->state, APPRULES_HOLDS);
    CHECK(test, see_stored((shop_step){23, APPRULES_SHOP_PAID, {5, 1}}, &origin));
    CHECK_EQ_I64(test, row(APPRULES_SHOP_PAYMENTS)->state, APPRULES_BROKEN);
    CHECK_EQ_U64(test, row(APPRULES_SHOP_PAYMENTS)->first.seq, 23);
    CHECK_EQ_U64(test, row(APPRULES_SHOP_PAYMENTS)->first.system, 2);
}

static bool play_a_day(void) {
    static const shop_step day[DAY_STEPS] = {
        {1, APPRULES_SHOP_OPENED, {5, 300}}, {2, APPRULES_SHOP_OPENED, {6, 50}},  {3, APPRULES_SHOP_PAID, {5, 300}},
        {4, APPRULES_SHOP_PAID, {6, 60}},    {5, APPRULES_SHOP_CLOSED, {5, 0}},   {6, APPRULES_SHOP_LOOKED, {6, 0}},
        {7, APPRULES_SHOP_PAID, {6, 1}},
    };
    if (!begin()) return false;
    for (uint32_t step = 0; step < DAY_STEPS; step++) {
        if (!see(day[step])) return false;
    }
    return apprules_end(&shop_rules);
}

static void t_two_runs_over_the_same_records_give_the_same_answer(ctest_t *test) {
    static apprules earlier;
    static unsigned char left[APPRULES_SHOP_MEMORY];
    memset(shop_memory, 0, sizeof shop_memory);
    CHECK(test, play_a_day());
    earlier = shop_rules;
    memcpy(left, shop_memory, sizeof left);
    CHECK(test, play_a_day());
    CHECK_EQ_MEM(test, shop_memory, sizeof shop_memory, left, sizeof left);
    CHECK_EQ_U64(test, apprules_first(&shop_rules)->first.seq, 4);
    CHECK(test, apprules_first(&shop_rules)->rule == apprules_first(&earlier)->rule);
    for (uint32_t index = 0; index < APPRULES_SHOP_RULES; index++) {
        const apprules_row *now = apprules_row_at(&shop_rules, index);
        const apprules_row *then = apprules_row_at(&earlier, index);
        CHECK_EQ_I64(test, now->state, then->state);
        CHECK_EQ_U64(test, now->looked, then->looked);
        CHECK_EQ_U64(test, now->broken, then->broken);
        CHECK_EQ_U64(test, now->first.seq, then->first.seq);
        CHECK_EQ_U64(test, now->first.at_end, then->first.at_end);
    }
}

CTEST_SUITE("apprules_shop",
            {"r1_payments_never_exceed_the_price", t_r1_payments_never_exceed_the_price},
            {"r1_every_order_ends", t_r1_every_order_ends},
            {"a_rule_at_the_end_sees_an_order_without_an_end", t_a_rule_at_the_end_sees_an_order_without_an_end},
            {"an_app_goes_on_after_the_rules_were_asked_at_the_end", t_an_app_goes_on_after_the_rules_were_asked_at_the_end},
            {"the_first_broken_rule_is_kept_and_later_ones_are_counted", t_the_first_broken_rule_is_kept_and_later_ones_are_counted},
            {"a_broken_rule_stays_broken", t_a_broken_rule_stays_broken},
            {"r9_a_rule_without_a_check_is_not_checked", t_r9_a_rule_without_a_check_is_not_checked},
            {"a_broken_rule_is_told", t_a_broken_rule_is_told},
            {"a_rule_that_never_looked_is_told", t_a_rule_that_never_looked_is_told},
            {"records_are_read_as_they_are_stored", t_records_are_read_as_they_are_stored},
            {"two_runs_over_the_same_records_give_the_same_answer", t_two_runs_over_the_same_records_give_the_same_answer})
