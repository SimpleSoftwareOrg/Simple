#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { HOUR_S = 3600, SIX_HOURS_S = 21600, TEN_MINUTES_S = 600, LISTED = 3 };

static const char *const group_ids[LISTED] = {"5", "9", "12"};
static const char *const group_names[LISTED] = {"'Бира'", "'Вино'", "'Чай'"};

static uint32_t emitted(uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < menu_bench_count(); index++) count += menu_bench_command_kind(index) == kind ? 1u : 0u;
    return count;
}

static uint32_t categories_put(void) {
    uint32_t count = emitted(OUTSIDE_FOREIGN_POS_PUT_CATEGORY);
    return emitted(OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME) == count ? count : UINT32_MAX;
}

static bool answered(uint16_t operation) {
    icash_arg arg = menu_bench_arg();
    outcall_answered answer;
    uint64_t go_seq;
    menu_bench_doc_put("]}}");
    menu_bench_clear();
    go_seq = menu_bench_go(operation, &arg);
    if (go_seq == 0) return false;
    answer = menu_bench_answered(go_seq);
    return menu_bench_answer_blob(&answer, menu_bench_doc()) == EVTEST_OK && menu_bench_walk().ended;
}

static uint32_t list_without(uint32_t left_out, const char *order) {
    bench_groups_begin(left_out < LISTED ? "2" : "3");
    for (uint32_t index = 0; index < LISTED; index++) {
        bench_group row = bench_group_row(group_ids[index], group_names[index], index == 1 ? order : "1");
        if (index != left_out) bench_groups_add(&row);
    }
    if (!answered(ICASH_OP_GROUPS) || emitted(OUTSIDE_FOREIGN_POS_CATEGORIES_COMPLETE) != 1) return UINT32_MAX;
    return categories_put();
}

static uint32_t list_at(int64_t seconds) {
    menu_bench_at(BENCH_NOW + seconds);
    return list_without(LISTED, "1");
}

static bool fact(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = menu_bench_now() * 1000000LL};
    return evtest_kit_fold(menu_bench_kit(), &event) == EVTEST_OK;
}

static bool money_takes(uint32_t nth) {
    pos_group name;
    pos_put_category put;
    pos_category_set set;
    if (!bench_command(bench_find(OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME, nth), OUTSIDE_FOREIGN_POS_PUT_CATEGORY_NAME, &name, sizeof name)) return false;
    if (!bench_command(bench_find(OUTSIDE_FOREIGN_POS_PUT_CATEGORY, nth), OUTSIDE_FOREIGN_POS_PUT_CATEGORY, &put, sizeof put)) return false;
    memset(&set, 0, sizeof set);
    set.group = put.group;
    set.order = put.order;
    set.stand = put.stand;
    set.flags = put.flags;
    memcpy(set.stand_name, put.stand_name, sizeof set.stand_name);
    return fact(OUTSIDE_FOREIGN_POS_GROUP_SET, &name, sizeof name) && fact(OUTSIDE_FOREIGN_POS_CATEGORY_SET, &set, sizeof set);
}

static bool settled(void) {
    bool taken = menu_bench_reset() && list_at(0) == LISTED;
    for (uint32_t nth = 0; nth < LISTED; nth++) taken = taken && money_takes(nth);
    menu_bench_at(BENCH_NOW + TEN_MINUTES_S);
    return taken;
}

static void t_an_unchanged_category_is_left_out_for_six_hours(ctest_t *test) {
    CHECK(test, settled());
    CHECK_EQ_U64(test, list_at(TEN_MINUTES_S), 0);
    CHECK_EQ_U64(test, list_at(SIX_HOURS_S - 1), 0);
    CHECK_EQ_U64(test, list_at(SIX_HOURS_S), LISTED);
    CHECK_EQ_U64(test, list_at(SIX_HOURS_S + 1), 0);
}

static void t_a_changed_category_is_put_alone(ctest_t *test) {
    pos_put_category put;
    CHECK(test, settled());
    CHECK_EQ_U64(test, list_without(LISTED, "4"), 1);
    CHECK(test, menu_bench_output(OUTSIDE_FOREIGN_POS_PUT_CATEGORY, &put, sizeof put));
    CHECK_EQ_U64(test, put.group, 9);
    CHECK_EQ_U64(test, put.order, 4);
}

static void t_a_category_gone_mid_list_puts_the_next_one(ctest_t *test) {
    pos_put_category put;
    pos_group_id gone = {.group = 9};
    CHECK(test, settled());
    CHECK_EQ_U64(test, list_without(1, "1"), 1);
    CHECK(test, menu_bench_output(OUTSIDE_FOREIGN_POS_PUT_CATEGORY, &put, sizeof put));
    CHECK_EQ_U64(test, put.group, 12);
    CHECK_EQ_U64(test, put.prev_group, 5);
    CHECK_EQ_U64(test, list_without(1, "1"), 1);
    CHECK(test, fact(OUTSIDE_FOREIGN_POS_CATEGORY_GONE, &gone, sizeof gone));
    CHECK_EQ_U64(test, list_without(1, "1"), 0);
}

static bool change_waits(uint32_t group) {
    pos_category_change_set change;
    memset(&change, 0, sizeof change);
    change.change = 3;
    change.rev = 1;
    change.group = group;
    change.kind = POS_CHANGE_UPDATE;
    change.mask = POS_CATEGORY_FIELD_ORDER;
    change.order = 8;
    return fact(OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, &change, sizeof change);
}

static void t_a_category_with_a_waiting_change_is_always_put(ctest_t *test) {
    pos_put_category put;
    pos_failure failed = {.change = 3, .rev = 1};
    CHECK(test, settled());
    CHECK(test, change_waits(9));
    for (uint32_t pull = 0; pull < 3; pull++) {
        CHECK_EQ_U64(test, list_at(TEN_MINUTES_S + pull), 1);
        CHECK(test, menu_bench_output(OUTSIDE_FOREIGN_POS_PUT_CATEGORY, &put, sizeof put));
        CHECK_EQ_U64(test, put.group, 9);
    }
    CHECK(test, fact(OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, &failed, sizeof failed));
    CHECK_EQ_U64(test, list_at(TEN_MINUTES_S + 4), 0);
}

static void t_a_category_money_refused_is_put_again_an_hour_later(ctest_t *test) {
    CHECK(test, menu_bench_reset());
    CHECK_EQ_U64(test, list_at(0), LISTED);
    CHECK(test, money_takes(0) && money_takes(2));
    CHECK_EQ_U64(test, list_at(TEN_MINUTES_S), 0);
    CHECK_EQ_U64(test, list_at(HOUR_S), 1);
    CHECK_EQ_U64(test, list_at(HOUR_S + 1), 0);
    CHECK_EQ_U64(test, list_at(2 * HOUR_S), 1);
    CHECK(test, money_takes(0));
    CHECK_EQ_U64(test, list_at(3 * HOUR_S), 0);
}

static void t_a_requested_sync_puts_every_category_once(ctest_t *test) {
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_D1};
    CHECK(test, settled());
    CHECK(test, fact(BENCH_RUN_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, list_at(TEN_MINUTES_S), 0);
    wanted.adapter = SYNC_ADAPTER_ICASH;
    CHECK(test, fact(BENCH_RUN_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, list_at(TEN_MINUTES_S + 1), LISTED);
    CHECK_EQ_U64(test, list_at(TEN_MINUTES_S + 2), 0);
}

static bool answered_by_a_build_with_other_readers(void) {
    icash_arg arg = menu_bench_arg();
    outcall_result result;
    memset(&result, 0, sizeof result);
    result.go_seq = menu_bench_go(ICASH_OP_GROUPS, &arg);
    result.outcome = OUTCALL_OUTCOME_OK;
    return result.go_seq != 0 && fact(ICASH_OUTCALL_RESULT, &result, sizeof result);
}

static void t_a_build_with_other_readers_puts_every_category_once(ctest_t *test) {
    CHECK(test, settled());
    CHECK_EQ_U64(test, menu_bench_seen()->readers, ICASH_SEEN_READERS);
    CHECK(test, answered_by_a_build_with_other_readers());
    CHECK_EQ_U64(test, menu_bench_seen()->readers, 0);
    CHECK_EQ_U64(test, list_at(TEN_MINUTES_S), LISTED);
    CHECK_EQ_U64(test, menu_bench_seen()->readers, ICASH_SEEN_READERS);
    CHECK_EQ_U64(test, list_at(TEN_MINUTES_S + 1), 0);
}

static uint32_t groups_of_items_at(int64_t seconds) {
    bench_item row = bench_item_row("40");
    row.groups = "'5,9'";
    row.names = "'Бира,Вино'";
    menu_bench_at(BENCH_NOW + seconds);
    bench_items_begin("1");
    bench_items_add(&row);
    return answered(ICASH_OP_ITEMS) ? emitted(OUTSIDE_FOREIGN_POS_PUT_GROUP) : UINT32_MAX;
}

static void t_a_group_of_an_item_is_put_only_while_money_lacks_it(ctest_t *test) {
    pos_group group;
    CHECK(test, menu_bench_reset());
    CHECK_EQ_U64(test, groups_of_items_at(0), 2);
    CHECK(test, bench_command(bench_find(OUTSIDE_FOREIGN_POS_PUT_GROUP, 0), OUTSIDE_FOREIGN_POS_PUT_GROUP, &group, sizeof group));
    CHECK(test, fact(OUTSIDE_FOREIGN_POS_GROUP_SET, &group, sizeof group));
    CHECK_EQ_U64(test, groups_of_items_at(TEN_MINUTES_S), 0);
    CHECK_EQ_U64(test, groups_of_items_at(HOUR_S), 1);
    CHECK(test, menu_bench_output(OUTSIDE_FOREIGN_POS_PUT_GROUP, &group, sizeof group));
    CHECK_EQ_U64(test, group.group, 9);
    CHECK(test, fact(OUTSIDE_FOREIGN_POS_GROUP_SET, &group, sizeof group));
    CHECK_EQ_U64(test, groups_of_items_at(3 * HOUR_S), 0);
    CHECK_EQ_U64(test, groups_of_items_at(SIX_HOURS_S), 2);
}

static void t_a_listed_category_names_the_group_so_items_do_not(ctest_t *test) {
    CHECK(test, settled());
    CHECK_EQ_U64(test, groups_of_items_at(TEN_MINUTES_S), 2);
    CHECK_EQ_U64(test, groups_of_items_at(TEN_MINUTES_S + 1), 0);
}

CTEST_SUITE("icash_parse_menu_quiet",
            {"an_unchanged_category_is_left_out_for_six_hours", t_an_unchanged_category_is_left_out_for_six_hours},
            {"a_changed_category_is_put_alone", t_a_changed_category_is_put_alone},
            {"a_category_gone_mid_list_puts_the_next_one", t_a_category_gone_mid_list_puts_the_next_one},
            {"a_category_with_a_waiting_change_is_always_put", t_a_category_with_a_waiting_change_is_always_put},
            {"a_category_money_refused_is_put_again_an_hour_later", t_a_category_money_refused_is_put_again_an_hour_later},
            {"a_requested_sync_puts_every_category_once", t_a_requested_sync_puts_every_category_once},
            {"a_build_with_other_readers_puts_every_category_once", t_a_build_with_other_readers_puts_every_category_once},
            {"a_group_of_an_item_is_put_only_while_money_lacks_it", t_a_group_of_an_item_is_put_only_while_money_lacks_it},
            {"a_listed_category_names_the_group_so_items_do_not", t_a_listed_category_names_the_group_so_items_do_not})
