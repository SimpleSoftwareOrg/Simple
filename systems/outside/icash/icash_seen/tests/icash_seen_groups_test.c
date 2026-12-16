#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_seen/src/icash_seen_glue.h"

enum { START_US = 5000000 };

static icash_seen_rows loose;
static outside_money_money money;
static const int64_t again_us = (int64_t)ICASH_SEEN_AGAIN_S * 1000000;

static icash_seen_view view_at(int64_t now_us) {
    return (icash_seen_view){.rows = &loose, .money = &money, .now_us = now_us};
}

static ev_head head_at(int64_t time_us) {
    return (ev_head){.seq = 9, .time_us = time_us};
}

static icash_seen_category category(uint32_t group, uint32_t prev) {
    icash_seen_category put;
    memset(&put, 0, sizeof put);
    put.name.group = group;
    memcpy(put.name.name, "Бира", sizeof "Бира");
    put.row.group = group;
    put.row.prev_group = prev;
    put.row.order = 4;
    put.row.stand = 2;
    memcpy(put.row.stand_name, "Бар", sizeof "Бар");
    return put;
}

static void listed(uint32_t groups) {
    ev_head head = head_at(START_US);
    for (uint32_t group = 1; group <= groups; group++) {
        icash_seen_category put = category(group, group - 1u);
        icash_seen_rows_on_group_name(&loose, &head, &put.name);
        icash_seen_rows_on_category(&loose, &head, &put.row);
    }
}

static void money_holds(uint32_t groups) {
    memset(&money, 0, sizeof money);
    for (uint32_t group = 1; group <= groups; group++) {
        icash_seen_category put = category(group, group - 1u);
        outside_money_category *entry = &money.pos.categories[group - 1u];
        money.pos.groups[group - 1u] = put.name;
        entry->order = put.row.order;
        entry->stand = put.row.stand;
        entry->flags = POS_CATEGORY_FLAG_LISTED;
        memcpy(entry->stand_name, put.row.stand_name, sizeof entry->stand_name);
    }
}

static void listed_and_held(uint32_t groups) {
    memset(&loose, 0, sizeof loose);
    listed(groups);
    money_holds(groups);
}

static bool same_at(uint32_t group, int64_t now_us) {
    icash_seen_category put = category(group, group - 1u);
    icash_seen_view view = view_at(now_us);
    return icash_seen_category_same(&view, &put);
}

static bool told_at(const pos_group *put, int64_t now_us) {
    icash_seen_view view = view_at(now_us);
    return icash_seen_group_told(&view, put);
}

static void t_a_category_is_the_same_only_as_put_and_as_held(ctest_t *test) {
    int64_t later = START_US + again_us;
    listed_and_held(3);
    CHECK(test, same_at(2, later));
    CHECK(test, !same_at(4, later));
    money.pos.categories[1].order = 5;
    CHECK(test, !same_at(2, later));
    CHECK(test, same_at(2, later - 1));
    money_holds(3);
    money.pos.categories[1].stand_name[0] = 'x';
    CHECK(test, !same_at(2, later));
    money_holds(3);
    money.pos.groups[1].name[0] = 'x';
    CHECK(test, !same_at(2, later));
    money_holds(3);
    loose.groups_full = 1;
    CHECK(test, !same_at(2, START_US));
}

static void t_a_waiting_change_keeps_its_category_put(ctest_t *test) {
    listed_and_held(3);
    money.pos.categories[1].change = 7;
    money.pos.categories[1].state = POS_STATE_WAITING;
    CHECK(test, !same_at(2, START_US));
    CHECK(test, same_at(3, START_US));
    money.pos.categories[1].state = POS_STATE_FAILED;
    CHECK(test, same_at(2, START_US));
}

static void t_a_held_category_in_the_gap_keeps_the_put(ctest_t *test) {
    icash_seen_category wide = category(3, 1);
    icash_seen_view view = view_at(START_US);
    ev_head head = head_at(START_US);
    listed_and_held(3);
    icash_seen_rows_on_category(&loose, &head, &wide.row);
    CHECK_EQ_U64(test, loose.group_count, 2);
    CHECK(test, icash_seen_group_find(&loose, 2) == NULL);
    CHECK(test, !icash_seen_category_same(&view, &wide));
    money.pos.categories[1].flags |= POS_CATEGORY_FLAG_GONE;
    CHECK(test, icash_seen_category_same(&view, &wide));
}

static void t_the_end_of_the_list_drops_the_rows_above_it(ctest_t *test) {
    ev_head head = head_at(START_US);
    pos_categories_complete end;
    memset(&end, 0, sizeof end);
    listed_and_held(5);
    loose.groups_full = 1;
    end.last_group = 3;
    icash_seen_rows_on_groups_end(&loose, &head, &end);
    CHECK_EQ_U64(test, loose.group_count, 5);
    CHECK_EQ_I64(test, loose.groups_full_at_us, 0);
    end.count = 3;
    icash_seen_rows_on_groups_end(&loose, &head, &end);
    CHECK_EQ_U64(test, loose.group_count, 3);
    CHECK_EQ_I64(test, loose.groups_full_at_us, START_US);
}

static void t_a_group_is_told_while_money_has_it_or_for_an_hour(ctest_t *test) {
    ev_head head = head_at(START_US);
    pos_group put = category(2, 1).name;
    memset(&loose, 0, sizeof loose);
    memset(&money, 0, sizeof money);
    CHECK(test, !told_at(&put, START_US));
    icash_seen_rows_on_put_group(&loose, &head, &put);
    CHECK(test, told_at(&put, START_US + again_us - 1));
    CHECK(test, !told_at(&put, START_US + again_us));
    CHECK(test, !told_at(&put, START_US - 1));
    money.pos.groups[0] = put;
    CHECK(test, told_at(&put, START_US + again_us));
    put.name[0] = 'x';
    CHECK(test, !told_at(&put, START_US));
    money.pos.categories[0].flags = POS_CATEGORY_FLAG_LISTED;
    CHECK(test, told_at(&put, START_US));
    loose.full = 1;
    CHECK(test, !told_at(&put, START_US));
}

static void t_a_full_table_of_groups_never_hides_one(ctest_t *test) {
    memset(&loose, 0, sizeof loose);
    memset(&money, 0, sizeof money);
    listed(ICASH_SEEN_GROUPS + 1u);
    CHECK_EQ_U64(test, loose.group_count, ICASH_SEEN_GROUPS);
    CHECK(test, same_at(ICASH_SEEN_GROUPS, START_US));
    CHECK(test, !same_at(ICASH_SEEN_GROUPS + 1u, START_US));
}

static pos_item_set item_held(uint32_t price) {
    pos_item_set set;
    memset(&set, 0, sizeof set);
    set.key = 1003;
    set.pos_id = 3;
    set.price_cents = (int32_t)price;
    return set;
}

static bool item_taken(uint32_t price) {
    const icash_seen_row *row = icash_seen_find(&loose, 3);
    pos_put_item put;
    memset(&put, 0, sizeof put);
    put.pos_id = 3;
    put.price_cents = (int32_t)price;
    return row != NULL && icash_seen_taken(row, &put);
}

static bool only_taken_at_100(void) {
    return item_taken(100) && !item_taken(200);
}

static void t_an_item_is_taken_as_money_last_said(ctest_t *test) {
    ev_head head = head_at(START_US);
    pos_put_item put = {.pos_id = 3, .price_cents = 100};
    pos_item_set set = item_held(100);
    pos_change_applied applied = {.key = 1003, .outcome = POS_APPLIED_DONE};
    memset(&loose, 0, sizeof loose);
    icash_seen_rows_on_put_item(&loose, &head, &put);
    CHECK(test, item_taken(100) && item_taken(200));
    icash_seen_rows_on_item_set(&loose, &head, &set);
    CHECK(test, only_taken_at_100());
    set.flags = POS_FLAG_PULLED;
    icash_seen_rows_on_item_set(&loose, &head, &set);
    CHECK(test, only_taken_at_100());
    applied.key = 1004;
    icash_seen_rows_on_applied(&loose, &head, &applied);
    CHECK(test, only_taken_at_100());
    applied.key = 1003;
    icash_seen_rows_on_applied(&loose, &head, &applied);
    CHECK(test, item_taken(100) && item_taken(200));
}

static void pages_listed_at(int64_t time_us) {
    loose.full = 0;
    loose.groups_full = 0;
    loose.full_at_us = time_us;
    loose.groups_full_at_us = time_us;
}

static void answered(uint16_t operation, uint32_t prev_id, uint8_t readers) {
    ev_head head = head_at(START_US);
    icash_arg arg = {.prev_id = prev_id};
    icash_done done = {.readers = readers};
    outcall_go sent = {.operation = operation};
    outcall_result result = {.go_seq = 9, .outcome = OUTCALL_OUTCOME_OK};
    memcpy(sent.arg, &arg, sizeof arg);
    memcpy(result.done_arg, &done, sizeof done);
    icash_seen_rows_on_go(&loose, &head, &sent);
    icash_seen_rows_on_result(&loose, &head, &result);
}

static void t_another_number_of_readers_lists_everything_once(ctest_t *test) {
    memset(&loose, 0, sizeof loose);
    pages_listed_at(START_US);
    answered(ICASH_OP_ITEMS, 40, 1);
    CHECK_EQ_U64(test, loose.readers, 1);
    CHECK_EQ_I64(test, loose.full_at_us, 0);
    CHECK_EQ_I64(test, loose.groups_full_at_us, 0);
    pages_listed_at(START_US);
    answered(ICASH_OP_GROUPS, 0, 1);
    CHECK_EQ_I64(test, loose.full_at_us, START_US);
    CHECK_EQ_I64(test, loose.groups_full_at_us, START_US);
    loose.groups_full_at_us = START_US + 1;
    answered(ICASH_OP_GROUPS, 0, 2);
    CHECK_EQ_U64(test, loose.groups_full, 1);
    CHECK_EQ_I64(test, loose.groups_full_at_us, START_US + 1);
    CHECK_EQ_I64(test, loose.full_at_us, 0);
}

static void t_a_requested_sync_of_icash_lists_everything_once(ctest_t *test) {
    ev_head head = head_at(START_US);
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_VIVA};
    memset(&loose, 0, sizeof loose);
    pages_listed_at(START_US);
    icash_seen_rows_on_run_wanted(&loose, &head, &wanted);
    CHECK_EQ_I64(test, loose.full_at_us, START_US);
    wanted.adapter = SYNC_ADAPTER_ICASH;
    icash_seen_rows_on_run_wanted(&loose, &head, &wanted);
    CHECK_EQ_I64(test, loose.full_at_us, 0);
    CHECK_EQ_I64(test, loose.groups_full_at_us, 0);
}

CTEST_SUITE("icash_seen_groups",
            {"a_category_is_the_same_only_as_put_and_as_held", t_a_category_is_the_same_only_as_put_and_as_held},
            {"a_waiting_change_keeps_its_category_put", t_a_waiting_change_keeps_its_category_put},
            {"a_held_category_in_the_gap_keeps_the_put", t_a_held_category_in_the_gap_keeps_the_put},
            {"the_end_of_the_list_drops_the_rows_above_it", t_the_end_of_the_list_drops_the_rows_above_it},
            {"a_group_is_told_while_money_has_it_or_for_an_hour", t_a_group_is_told_while_money_has_it_or_for_an_hour},
            {"a_full_table_of_groups_never_hides_one", t_a_full_table_of_groups_never_hides_one},
            {"an_item_is_taken_as_money_last_said", t_an_item_is_taken_as_money_last_said},
            {"another_number_of_readers_lists_everything_once", t_another_number_of_readers_lists_everything_once},
            {"a_requested_sync_of_icash_lists_everything_once", t_a_requested_sync_of_icash_lists_everything_once})
