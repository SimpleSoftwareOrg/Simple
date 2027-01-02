#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/shared/money_till_days/money_till_days.h"

enum { BENCH_SYSTEM = 2, BENCH_AREA_BYTES = 16384, BENCH_JOURNAL_BYTES = 65536, BENCH_TIME_US = 1000000 };

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static money_till_days_state bench_state;
static money_till_days_table kept_table;
static evtest_kit kit;

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
}

static const ev_handler refuser_handlers[] = {
    {.kind = MONEY_COSTS_DAY_SET, .least = sizeof(money_costs_day_set), .entry = &money_costs_day_set_entry,
     .handle = refuser_on_fact},
};

static const ev_module refuser_module = {.name = "money.refuser", .handlers = refuser_handlers, .handler_count = 1};

static const ev_instance bench_instances[] = {{.module = &refuser_module}};

static const ev_instance bench_shared[] = {
    {.module = &money_till_days_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "money", .catalog = &money_catalog, .instances = bench_instances,
                                             .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {
    {MONEY_COSTS_DAY_SET, &money_costs_day_set_entry},
};

static bool bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &bench_subsystem, .shared = bench_shared,
                            .shared_count = 1, .module = "money.refuser", .area = bench_area,
                            .area_bytes = sizeof bench_area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static const money_till_days_table *bench_table(void) {
    return evtest_state(&kit.bench, "money.till_days", NULL);
}

static money_costs_day_set day_fact(uint32_t fact, int32_t day, uint8_t state) {
    return (money_costs_day_set){.fact = fact, .person = 1, .day = day, .state = state};
}

static evtest_rc fold_day(uint32_t fact, int32_t day, uint8_t state) {
    money_costs_day_set payload = day_fact(fact, day, state);
    evtest_event event = {.kind = MONEY_COSTS_DAY_SET, .len = sizeof payload, .payload = &payload,
                          .time_us = BENCH_TIME_US, .stored = true};
    return evtest_kit_fold(&kit, &event);
}

static bool strictly_sorted(const money_till_days_table *table) {
    for (uint32_t index = 1; index < table->n_days && index < MONEY_TILL_DAYS_CAP; index++) {
        uint32_t before = (uint32_t)table->days[index - 1u] / MONEY_TILL_DAYS_STATES;
        uint32_t after = (uint32_t)table->days[index] / MONEY_TILL_DAYS_STATES;
        if (before >= after) return false;
    }
    return true;
}

static void t_module_descriptor_matches_contract(ctest_t *test) {
    const ev_selector *selector = &money_till_days_module.selectors[0];
    CHECK_EQ_STR(test, money_till_days_module.name, "money.till_days");
    CHECK_EQ_U64(test, money_till_days_module.selector_count, 1);
    CHECK_EQ_STR(test, selector->name, "money.till_days");
    CHECK_EQ_U64(test, selector->offset, 0);
    CHECK_EQ_U64(test, selector->bytes, MONEY_TILL_DAYS_BYTES);
    CHECK_EQ_U64(test, money_till_days_module.state_bytes, MONEY_TILL_DAYS_BYTES);
    CHECK_EQ_U64(test, money_till_days_module.handler_count, 0);
    CHECK_EQ_U64(test, money_till_days_module.read_count, 0);
    CHECK_EQ_U64(test, money_till_days_module.slot_count, 0);
    CHECK_EQ_U64(test, money_till_days_module.scratch_bytes, 0);
    CHECK_EQ_U64(test, selector->fold_count, 1);
    CHECK_EQ_U64(test, selector->folds[0].kind, MONEY_COSTS_DAY_SET);
    CHECK_EQ_U64(test, selector->folds[0].least, sizeof(money_costs_day_set));
}

static void t_a_day_outside_the_bounds_is_no_till_day(ctest_t *test) {
    const money_till_days_table *table;
    CHECK(test, bench_open());
    table = bench_table();
    CHECK(test, !money_till_day_is_till(NULL, MONEY_TILL_DAYS_FIRST));
    CHECK(test, !money_till_day_is_till(table, MONEY_TILL_DAYS_FIRST - 1));
    CHECK(test, !money_till_day_is_till(table, MONEY_TILL_DAYS_FIRST + MONEY_TILL_DAYS_MAX_OFFSET + 1));
}

static void t_new_days_fold_sorted(ctest_t *test) {
    const money_till_days_table *table;
    CHECK(test, bench_open());
    table = bench_table();
    CHECK_EQ_I64(test, fold_day(1, MONEY_TILL_DAYS_FIRST + 20, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    CHECK_EQ_I64(test, fold_day(2, MONEY_TILL_DAYS_FIRST, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    CHECK_EQ_I64(test, fold_day(3, MONEY_NIGHT_MAX, MONEY_COSTS_DAY_IS_NIGHT), EVTEST_OK);
    CHECK_EQ_I64(test, fold_day(4, MONEY_TILL_DAYS_FIRST + 10, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    CHECK_EQ_U64(test, table->n_days, 4);
    CHECK(test, strictly_sorted(table));
    CHECK(test, money_till_day_is_till(table, MONEY_TILL_DAYS_FIRST));
    CHECK(test, money_till_day_is_till(table, MONEY_TILL_DAYS_FIRST + 10));
    CHECK(test, money_till_day_is_till(table, MONEY_TILL_DAYS_FIRST + 20));
    CHECK(test, !money_till_day_is_till(table, MONEY_NIGHT_MAX));
    CHECK(test, !money_till_day_is_till(table, MONEY_TILL_DAYS_FIRST + 15));
}

static void t_turned_round_and_stale_facts_keep_newest(ctest_t *test) {
    const money_till_days_table *table;
    int32_t day = MONEY_TILL_DAYS_FIRST + 5;
    CHECK(test, bench_open());
    table = bench_table();
    CHECK_EQ_I64(test, fold_day(2, day, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    CHECK(test, money_till_day_is_till(table, day));
    CHECK_EQ_I64(test, fold_day(1, day, MONEY_COSTS_DAY_IS_NIGHT), EVTEST_OK);
    CHECK_EQ_I64(test, fold_day(2, day, MONEY_COSTS_DAY_IS_NIGHT), EVTEST_OK);
    CHECK(test, money_till_day_is_till(table, day));
    CHECK_EQ_U64(test, table->n_refused, 2);
    CHECK_EQ_I64(test, fold_day(3, day, MONEY_COSTS_DAY_IS_NIGHT), EVTEST_OK);
    CHECK(test, !money_till_day_is_till(table, day));
    CHECK_EQ_I64(test, fold_day(4, day, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    CHECK(test, money_till_day_is_till(table, day));
    CHECK_EQ_U64(test, table->n_days, 1);
    CHECK_EQ_U64(test, table->last_fact, 4);
}

static void fold_bad_variants(ctest_t *test) {
    money_costs_day_set dirty = day_fact(2, MONEY_TILL_DAYS_FIRST + 1, MONEY_COSTS_DAY_IS_TILL);
    ev_head head = {.len = sizeof dirty, .kind = MONEY_COSTS_DAY_SET, .time_us = BENCH_TIME_US};
    CHECK_EQ_I64(test, fold_day(0, MONEY_TILL_DAYS_FIRST + 1, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    CHECK_EQ_I64(test, fold_day((uint32_t)MONEY_COSTS_FACT_MAX + 1u, MONEY_TILL_DAYS_FIRST + 1, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    CHECK_EQ_I64(test, fold_day(2, MONEY_TILL_DAYS_FIRST - 1, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    CHECK_EQ_I64(test, fold_day(2, MONEY_NIGHT_MAX + 1, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    CHECK_EQ_I64(test, fold_day(2, MONEY_TILL_DAYS_FIRST + 1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, fold_day(2, MONEY_TILL_DAYS_FIRST + 1, 3), EVTEST_OK);
    dirty.reserved[1] = 1;
    money_till_days_module.selectors[0].folds[0].fold(&bench_state.table, &head, (const unsigned char *)&dirty);
}

static void t_invalid_facts_are_refused(ctest_t *test) {
    const money_till_days_table *table;
    CHECK(test, bench_open());
    table = bench_table();
    fold_bad_variants(test);
    CHECK_EQ_U64(test, table->n_days, 0);
    CHECK_EQ_U64(test, table->last_fact, 0);
    CHECK_EQ_U64(test, table->n_refused, 7);
}

static void t_full_table_refuses_new_but_turns_existing(ctest_t *test) {
    const money_till_days_table *table;
    CHECK(test, bench_open());
    table = bench_table();
    for (uint32_t step = 0; step < MONEY_TILL_DAYS_CAP; step++) {
        int32_t day = MONEY_TILL_DAYS_FIRST + (int32_t)(MONEY_TILL_DAYS_CAP - 1u - step);
        CHECK_EQ_I64(test, fold_day(step + 1u, day, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    }
    CHECK_EQ_U64(test, table->n_days, MONEY_TILL_DAYS_CAP);
    CHECK(test, strictly_sorted(table));
    CHECK_EQ_I64(test, fold_day(MONEY_TILL_DAYS_CAP + 1u, MONEY_TILL_DAYS_FIRST + MONEY_TILL_DAYS_CAP, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    CHECK_EQ_U64(test, table->n_days, MONEY_TILL_DAYS_CAP);
    CHECK_EQ_U64(test, table->n_refused, 1);
    CHECK_EQ_U64(test, table->last_fact, MONEY_TILL_DAYS_CAP);
    CHECK_EQ_I64(test, fold_day(MONEY_TILL_DAYS_CAP + 1u, MONEY_TILL_DAYS_FIRST, MONEY_COSTS_DAY_IS_NIGHT), EVTEST_OK);
    CHECK_EQ_U64(test, table->n_days, MONEY_TILL_DAYS_CAP);
    CHECK_EQ_U64(test, table->n_refused, 1);
    CHECK_EQ_U64(test, table->last_fact, MONEY_TILL_DAYS_CAP + 1u);
    CHECK(test, !money_till_day_is_till(table, MONEY_TILL_DAYS_FIRST));
    CHECK(test, money_till_day_is_till(table, MONEY_TILL_DAYS_FIRST + MONEY_TILL_DAYS_CAP - 1));
}

static void t_replay_of_a_start_matches_state(ctest_t *test) {
    const money_till_days_table *table;
    int32_t first = MONEY_TILL_DAYS_FIRST + 30;
    int32_t second = MONEY_TILL_DAYS_FIRST + 10;
    CHECK(test, bench_open());
    table = bench_table();
    CHECK_EQ_I64(test, evtest_kit_start(&kit, 1, BENCH_TIME_US), EVTEST_OK);
    CHECK_EQ_I64(test, fold_day(1, first, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    CHECK_EQ_I64(test, fold_day(2, second, MONEY_COSTS_DAY_IS_TILL), EVTEST_OK);
    CHECK_EQ_I64(test, fold_day(3, first, MONEY_COSTS_DAY_IS_NIGHT), EVTEST_OK);
    memcpy(&kept_table, table, sizeof kept_table);
    CHECK_EQ_I64(test, evtest_kit_refold(&kit), EVTEST_OK);
    CHECK_EQ_MEM(test, &kept_table, sizeof kept_table, table, sizeof *table);
    CHECK(test, !money_till_day_is_till(table, first));
    CHECK(test, money_till_day_is_till(table, second));
}

CTEST_SUITE("money_till_days_fold",
            {"module_descriptor_matches_contract", t_module_descriptor_matches_contract},
            {"a_day_outside_the_bounds_is_no_till_day", t_a_day_outside_the_bounds_is_no_till_day},
            {"new_days_fold_sorted", t_new_days_fold_sorted},
            {"turned_round_and_stale_facts_keep_newest", t_turned_round_and_stale_facts_keep_newest},
            {"invalid_facts_are_refused", t_invalid_facts_are_refused},
            {"full_table_refuses_new_but_turns_existing", t_full_table_refuses_new_but_turns_existing},
            {"replay_of_a_start_matches_state", t_replay_of_a_start_matches_state})
