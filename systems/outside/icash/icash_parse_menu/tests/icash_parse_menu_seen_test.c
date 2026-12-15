#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_menu/tests/icash_parse_menu_bench.h"

enum { LIST_MAX = 24, ID_BYTES = 12, HOUR_S = 3600, SIX_HOURS_S = 21600, MINUTES_TEN_S = 600 };

typedef struct listing {
    uint32_t ids[LIST_MAX];
    uint32_t count;
    uint32_t changed;
    const char *total;
} listing;

static char id_text[LIST_MAX][ID_BYTES];

static listing run_of(uint32_t first, uint32_t last) {
    listing list;
    memset(&list, 0, sizeof list);
    for (uint32_t pos_id = first; pos_id <= last && list.count < LIST_MAX; pos_id++) list.ids[list.count++] = pos_id;
    return list;
}

static listing without(listing list, uint32_t pos_id) {
    listing kept = list;
    kept.count = 0;
    for (uint32_t index = 0; index < list.count; index++) {
        if (list.ids[index] != pos_id) kept.ids[kept.count++] = list.ids[index];
    }
    return kept;
}

static void add_rows(const listing *list) {
    for (uint32_t index = 0; index < list->count; index++) {
        bench_item row;
        (void)snprintf(id_text[index], ID_BYTES, "%u", (unsigned)list->ids[index]);
        row = bench_item_row(id_text[index]);
        if (list->ids[index] == list->changed) row.price = "'7.000000'";
        bench_items_add(&row);
    }
}

static bench_parsed pull(const listing *list) {
    static char total[ID_BYTES];
    icash_arg arg = menu_bench_arg();
    bench_parsed failed;
    outcall_answered answered;
    uint64_t go_seq;
    memset(&failed, 0, sizeof failed);
    (void)snprintf(total, sizeof total, "%u", (unsigned)list->count);
    bench_items_begin(list->total != NULL ? list->total : total);
    add_rows(list);
    menu_bench_doc_put("]}}");
    menu_bench_clear();
    go_seq = menu_bench_go(ICASH_OP_ITEMS, &arg);
    if (go_seq == 0) return failed;
    answered = menu_bench_answered(go_seq);
    if (menu_bench_answer_blob(&answered, menu_bench_doc()) != EVTEST_OK) return failed;
    return menu_bench_walk();
}

static uint32_t emitted(uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < menu_bench_count(); index++) count += menu_bench_command_kind(index) == kind ? 1u : 0u;
    return count;
}

static uint32_t puts_made(void) {
    return emitted(OUTSIDE_FOREIGN_POS_PUT_ITEM);
}

static bool put_is(uint32_t nth, uint32_t pos_id, uint32_t prev) {
    pos_put_item put;
    uint32_t index = bench_find(OUTSIDE_FOREIGN_POS_PUT_ITEM, nth);
    if (!bench_command(index, OUTSIDE_FOREIGN_POS_PUT_ITEM, &put, sizeof put)) return false;
    return put.pos_id == pos_id && put.prev_pos_id == prev;
}

static bool money_fact(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = menu_bench_now() * 1000000LL};
    return evtest_kit_fold(menu_bench_kit(), &event) == EVTEST_OK;
}

static bool money_holds(uint32_t first, uint32_t last) {
    bool held = true;
    for (uint32_t pos_id = first; pos_id <= last; pos_id++) {
        static pos_item_set set;
        memset(&set, 0, sizeof set);
        set.key = pos_id + 1000u;
        set.pos_id = pos_id;
        held = held && money_fact(OUTSIDE_FOREIGN_POS_ITEM_SET, &set, sizeof set);
    }
    return held;
}

static bool money_drops(uint32_t first, uint32_t last) {
    bool dropped = true;
    for (uint32_t pos_id = first; pos_id <= last; pos_id++) {
        pos_key gone = {.key = pos_id + 1000u};
        dropped = dropped && money_fact(OUTSIDE_FOREIGN_POS_ITEM_GONE, &gone, sizeof gone);
    }
    return dropped;
}

static bool money_takes(uint32_t nth) {
    pos_put_item put;
    pos_item_set set;
    if (!bench_command(bench_find(OUTSIDE_FOREIGN_POS_PUT_ITEM, nth), OUTSIDE_FOREIGN_POS_PUT_ITEM, &put, sizeof put)) return false;
    memset(&set, 0, sizeof set);
    set.key = put.pos_id + 1000u;
    set.pos_id = put.pos_id;
    set.price_cents = put.price_cents;
    set.tax_group = put.tax_group;
    set.unit = put.unit;
    memcpy(set.groups, put.groups, sizeof set.groups);
    set.n_groups = put.n_groups;
    set.status = put.status;
    set.forbid = put.forbid;
    set.flags = put.flags;
    memcpy(set.inv, put.inv, sizeof set.inv);
    return money_fact(OUTSIDE_FOREIGN_POS_ITEM_SET, &set, sizeof set);
}

static bool money_takes_all(void) {
    pos_group group;
    bool taken = true;
    for (uint32_t nth = 0; nth < puts_made(); nth++) taken = taken && money_takes(nth);
    if (!menu_bench_output(OUTSIDE_FOREIGN_POS_PUT_GROUP, &group, sizeof group)) return taken;
    return taken && money_fact(OUTSIDE_FOREIGN_POS_GROUP_SET, &group, sizeof group);
}

static bool aborted_pull(void) {
    icash_arg arg = menu_bench_arg();
    outcall_answered answered;
    uint64_t go_seq;
    menu_bench_clear();
    go_seq = menu_bench_go(ICASH_OP_ITEMS, &arg);
    if (go_seq == 0) return false;
    answered = menu_bench_answered(go_seq);
    if (menu_bench_answer_blob(&answered, "{\"data\":") != EVTEST_OK) return false;
    (void)menu_bench_walk();
    return emitted(OUTSIDE_FOREIGN_POS_PULL_COMPLETE) == 0;
}

static bool seen_holds(uint32_t first, uint32_t last) {
    const icash_seen_rows *seen = menu_bench_seen();
    if (seen == NULL) return false;
    for (uint32_t pos_id = first; pos_id <= last; pos_id++) {
        if (icash_seen_find(seen, pos_id) == NULL) return false;
    }
    return true;
}

static bool settled(const listing *list) {
    bench_parsed parsed;
    if (!menu_bench_reset()) return false;
    parsed = pull(list);
    menu_bench_at(BENCH_NOW + MINUTES_TEN_S);
    return parsed.ended && puts_made() == list->count && money_takes_all();
}

static void t_a_second_pull_puts_no_unchanged_row_or_group(ctest_t *test) {
    listing list = run_of(1, 5);
    bench_parsed parsed;
    CHECK(test, settled(&list));
    CHECK(test, seen_holds(1, 5));
    parsed = pull(&list);
    CHECK(test, parsed.ended);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.put, 5);
    CHECK_EQ_U64(test, puts_made(), 0);
    CHECK_EQ_U64(test, emitted(OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME), 0);
    CHECK_EQ_U64(test, emitted(OUTSIDE_FOREIGN_POS_PULL_COMPLETE), 1);
    CHECK_EQ_U64(test, emitted(OUTSIDE_FOREIGN_POS_PUT_GROUP), 0);
}

static void t_a_changed_row_is_put_again_alone(ctest_t *test) {
    listing list = run_of(1, 5);
    CHECK(test, settled(&list));
    list.changed = 3;
    CHECK(test, pull(&list).ended);
    CHECK_EQ_U64(test, puts_made(), 1);
    CHECK(test, put_is(0, 3, 2));
    CHECK_EQ_U64(test, emitted(OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME), 1);
}

static void t_a_row_deleted_mid_list_puts_the_next_row_with_the_gap(ctest_t *test) {
    static listing list;
    static listing shorter;
    list = run_of(1, 5);
    shorter = without(list, 3);
    CHECK(test, settled(&list));
    CHECK(test, pull(&shorter).ended);
    CHECK_EQ_U64(test, puts_made(), 1);
    CHECK(test, put_is(0, 4, 2));
    CHECK(test, icash_seen_find(menu_bench_seen(), 3) == NULL);
    CHECK(test, seen_holds(4, 5));
    CHECK(test, pull(&shorter).ended);
    CHECK_EQ_U64(test, puts_made(), 1);
    CHECK(test, money_drops(3, 3));
    CHECK(test, pull(&shorter).ended);
    CHECK_EQ_U64(test, puts_made(), 0);
}

static void t_a_gap_wider_than_six_is_put_until_money_drops_it_all(ctest_t *test) {
    listing list = run_of(1, 12);
    listing ends = run_of(1, 1);
    CHECK(test, settled(&list));
    ends.ids[ends.count++] = 12;
    CHECK(test, pull(&ends).ended);
    CHECK_EQ_U64(test, puts_made(), 2);
    CHECK(test, put_is(0, 12, 1));
    CHECK(test, put_is(1, 12, 1));
    CHECK_EQ_U64(test, menu_bench_seen()->count, 2);
    CHECK(test, money_drops(2, 11));
    CHECK(test, pull(&ends).ended);
    CHECK_EQ_U64(test, puts_made(), 0);
}

static void t_the_tail_leaves_seen_eight_rows_per_pull_end_like_money(ctest_t *test) {
    listing list = run_of(1, 12);
    listing head = run_of(1, 2);
    pos_pull_complete complete;
    CHECK(test, settled(&list));
    CHECK(test, pull(&head).ended);
    CHECK_EQ_U64(test, puts_made(), 0);
    CHECK(test, menu_bench_output(OUTSIDE_FOREIGN_POS_PULL_COMPLETE, &complete, sizeof complete));
    CHECK_EQ_U64(test, complete.last_pos_id, 2);
    CHECK_EQ_U64(test, menu_bench_seen()->count, 4);
    CHECK(test, seen_holds(11, 12));
    CHECK(test, money_drops(3, 10));
    CHECK(test, pull(&head).ended);
    CHECK_EQ_U64(test, puts_made(), 0);
    CHECK_EQ_U64(test, menu_bench_seen()->count, 2);
}

static void t_a_restart_keeps_seen_and_puts_no_unchanged_row(ctest_t *test) {
    listing list = run_of(1, 5);
    CHECK(test, settled(&list));
    CHECK_EQ_U64(test, evtest_kit_start(menu_bench_kit(), 2, (BENCH_NOW + MINUTES_TEN_S) * 1000000LL), EVTEST_OK);
    CHECK_EQ_U64(test, menu_bench_seen()->count, 5);
    CHECK(test, pull(&list).ended);
    CHECK_EQ_U64(test, puts_made(), 0);
}

static void t_a_restart_still_puts_every_row_after_six_hours(ctest_t *test) {
    listing list = run_of(1, 5);
    CHECK(test, settled(&list));
    CHECK_EQ_U64(test, evtest_kit_start(menu_bench_kit(), 2, (BENCH_NOW + MINUTES_TEN_S) * 1000000LL), EVTEST_OK);
    menu_bench_at(BENCH_NOW + SIX_HOURS_S - 1);
    CHECK(test, pull(&list).ended);
    CHECK_EQ_U64(test, puts_made(), 0);
    menu_bench_at(BENCH_NOW + SIX_HOURS_S);
    CHECK(test, pull(&list).ended);
    CHECK_EQ_U64(test, puts_made(), 5);
    CHECK_EQ_U64(test, emitted(OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME), 5);
}

static void t_a_pull_again_forgets_seen_and_puts_every_row(ctest_t *test) {
    listing list = run_of(1, 5);
    icash_pull_again again;
    evtest_event event = {.kind = ICASH_PULL_AGAIN, .len = sizeof again, .payload = &again,
                          .time_us = (BENCH_NOW + MINUTES_TEN_S) * 1000000LL};
    memset(&again, 0, sizeof again);
    again.operation = ICASH_OP_ITEMS;
    CHECK(test, settled(&list));
    CHECK_EQ_U64(test, evtest_kit_fold(menu_bench_kit(), &event), EVTEST_OK);
    CHECK_EQ_U64(test, menu_bench_seen()->count, 0);
    CHECK(test, pull(&list).ended);
    CHECK_EQ_U64(test, puts_made(), 5);
}

static void t_the_first_pull_after_six_hours_puts_every_row(ctest_t *test) {
    listing list = run_of(1, 5);
    CHECK(test, settled(&list));
    menu_bench_at(BENCH_NOW + SIX_HOURS_S - 1);
    CHECK(test, pull(&list).ended);
    CHECK_EQ_U64(test, puts_made(), 0);
    menu_bench_at(BENCH_NOW + SIX_HOURS_S);
    CHECK(test, pull(&list).ended);
    CHECK_EQ_U64(test, puts_made(), 5);
    CHECK_EQ_U64(test, emitted(OUTSIDE_FOREIGN_POS_PUT_ITEM_NAME), 5);
    menu_bench_at(BENCH_NOW + SIX_HOURS_S + MINUTES_TEN_S);
    CHECK(test, pull(&list).ended);
    CHECK_EQ_U64(test, puts_made(), 0);
}

static uint32_t puts_at(const listing *list, int64_t seconds) {
    menu_bench_at(BENCH_NOW + seconds);
    return pull(list).ended ? puts_made() : UINT32_MAX;
}

static void t_a_change_money_refused_is_put_again_an_hour_later(ctest_t *test) {
    static listing list;
    list = run_of(1, 3);
    CHECK(test, settled(&list));
    list.changed = 2;
    CHECK_EQ_U64(test, puts_at(&list, MINUTES_TEN_S), 1);
    CHECK_EQ_U64(test, puts_at(&list, MINUTES_TEN_S + HOUR_S - 1), 0);
    CHECK_EQ_U64(test, puts_at(&list, MINUTES_TEN_S + HOUR_S), 1);
    CHECK(test, put_is(0, 2, 1));
    CHECK_EQ_U64(test, puts_at(&list, MINUTES_TEN_S + HOUR_S + 1), 0);
    CHECK_EQ_U64(test, puts_at(&list, MINUTES_TEN_S + 2 * HOUR_S), 1);
    CHECK(test, money_takes(0));
    CHECK_EQ_U64(test, puts_at(&list, MINUTES_TEN_S + 3 * HOUR_S), 0);
}

static void t_a_new_row_money_refused_is_put_again_an_hour_later(ctest_t *test) {
    static listing list;
    list = run_of(1, 3);
    CHECK(test, menu_bench_reset());
    CHECK_EQ_U64(test, puts_at(&list, 0), 3);
    CHECK(test, money_takes(0) && money_takes(2));
    CHECK_EQ_U64(test, puts_at(&list, MINUTES_TEN_S), 0);
    CHECK_EQ_U64(test, puts_at(&list, HOUR_S), 1);
    CHECK(test, put_is(0, 2, 1));
    CHECK(test, money_takes(0));
    CHECK_EQ_U64(test, puts_at(&list, 2 * HOUR_S), 0);
}

static void t_a_price_the_club_changed_itself_is_not_put_twice(ctest_t *test) {
    listing list = run_of(1, 3);
    pos_change_applied applied = {.change = 5, .rev = 1, .key = 1002, .pos_id = 2, .outcome = POS_APPLIED_DONE};
    CHECK(test, settled(&list));
    CHECK(test, money_fact(OUTSIDE_FOREIGN_POS_CHANGE_APPLIED, &applied, sizeof applied));
    list.changed = 2;
    CHECK(test, pull(&list).ended);
    CHECK_EQ_U64(test, puts_made(), 1);
    menu_bench_at(BENCH_NOW + MINUTES_TEN_S + HOUR_S);
    CHECK(test, pull(&list).ended);
    CHECK_EQ_U64(test, puts_made(), 0);
}

static void t_a_requested_sync_puts_every_row_once(ctest_t *test) {
    static listing list;
    sync_run_wanted wanted = {.adapter = SYNC_ADAPTER_ICASH};
    list = run_of(1, 3);
    CHECK(test, settled(&list));
    CHECK(test, money_fact(BENCH_RUN_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, puts_at(&list, MINUTES_TEN_S), 3);
    CHECK_EQ_U64(test, puts_at(&list, MINUTES_TEN_S + 1), 0);
}

static void t_a_wide_live_gap_after_a_pull_again_clears_once(ctest_t *test) {
    static listing list;
    static listing ends;
    static icash_pull_again again = {.operation = ICASH_OP_ITEMS};
    static evtest_event event = {.kind = ICASH_PULL_AGAIN, .len = sizeof again, .payload = &again};
    event.time_us = (BENCH_NOW + MINUTES_TEN_S) * 1000000LL;
    list = run_of(1, 12);
    ends = run_of(1, 1);
    ends.ids[ends.count++] = 12;
    CHECK(test, settled(&list));
    CHECK_EQ_U64(test, evtest_kit_fold(menu_bench_kit(), &event), EVTEST_OK);
    CHECK(test, pull(&ends).ended);
    CHECK_EQ_U64(test, puts_made(), 3);
    CHECK(test, put_is(2, 12, 1));
    CHECK_EQ_U64(test, evtest_kit_fold(menu_bench_kit(), &event), EVTEST_OK);
    CHECK(test, pull(&ends).ended);
    CHECK_EQ_U64(test, puts_made(), 3);
    CHECK(test, pull(&ends).ended);
    CHECK_EQ_U64(test, puts_made(), 2);
    CHECK(test, money_drops(2, 11));
    CHECK(test, pull(&ends).ended);
    CHECK_EQ_U64(test, puts_made(), 0);
}

static void t_a_gap_needing_over_64_copies_is_put_eight_times(ctest_t *test) {
    listing ends = run_of(1, 1);
    bench_parsed parsed;
    ends.ids[ends.count++] = 500;
    CHECK(test, menu_bench_reset());
    CHECK(test, money_holds(1, 500));
    parsed = pull(&ends);
    CHECK(test, parsed.ended);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, puts_made(), 1 + ICASH_SEEN_COPIES_MAX);
    CHECK(test, put_is(ICASH_SEEN_COPIES_MAX, 500, 1));
}

static void t_a_full_pull_that_ended_early_leaves_the_next_one_full(ctest_t *test) {
    listing list = run_of(1, 5);
    CHECK(test, settled(&list));
    menu_bench_at(BENCH_NOW + SIX_HOURS_S);
    CHECK(test, aborted_pull());
    menu_bench_at(BENCH_NOW + SIX_HOURS_S + MINUTES_TEN_S);
    CHECK(test, pull(&list).ended);
    CHECK_EQ_U64(test, puts_made(), 5);
}

static void t_a_clock_that_went_back_puts_every_row(ctest_t *test) {
    listing list = run_of(1, 5);
    CHECK(test, settled(&list));
    menu_bench_at(BENCH_NOW - MINUTES_TEN_S);
    CHECK(test, pull(&list).ended);
    CHECK_EQ_U64(test, puts_made(), 5);
}

static void t_a_total_above_the_seen_capacity_puts_every_row(ctest_t *test) {
    listing list = run_of(1, 5);
    CHECK(test, settled(&list));
    list.total = "513";
    (void)pull(&list);
    CHECK_EQ_U64(test, puts_made(), 5);
}

static void t_an_unsorted_listing_puts_every_row_after_the_break(ctest_t *test) {
    listing list = run_of(1, 5);
    listing swapped = list;
    CHECK(test, settled(&list));
    swapped.ids[1] = 3;
    swapped.ids[2] = 2;
    CHECK(test, pull(&swapped).ended);
    CHECK_EQ_U64(test, puts_made(), 4);
    CHECK(test, put_is(0, 3, 1));
    CHECK(test, put_is(1, 2, 2));
}

CTEST_SUITE("icash_parse_menu_seen",
            {"a_second_pull_puts_no_unchanged_row_or_group", t_a_second_pull_puts_no_unchanged_row_or_group},
            {"a_changed_row_is_put_again_alone", t_a_changed_row_is_put_again_alone},
            {"a_row_deleted_mid_list_puts_the_next_row_with_the_gap", t_a_row_deleted_mid_list_puts_the_next_row_with_the_gap},
            {"a_gap_wider_than_six_is_put_until_money_drops_it_all", t_a_gap_wider_than_six_is_put_until_money_drops_it_all},
            {"the_tail_leaves_seen_eight_rows_per_pull_end_like_money",
             t_the_tail_leaves_seen_eight_rows_per_pull_end_like_money},
            {"a_restart_keeps_seen_and_puts_no_unchanged_row", t_a_restart_keeps_seen_and_puts_no_unchanged_row},
            {"a_restart_still_puts_every_row_after_six_hours", t_a_restart_still_puts_every_row_after_six_hours},
            {"a_new_row_money_refused_is_put_again_an_hour_later", t_a_new_row_money_refused_is_put_again_an_hour_later},
            {"a_price_the_club_changed_itself_is_not_put_twice", t_a_price_the_club_changed_itself_is_not_put_twice},
            {"a_requested_sync_puts_every_row_once", t_a_requested_sync_puts_every_row_once},
            {"a_wide_live_gap_after_a_pull_again_clears_once", t_a_wide_live_gap_after_a_pull_again_clears_once},
            {"a_gap_needing_over_64_copies_is_put_eight_times", t_a_gap_needing_over_64_copies_is_put_eight_times},
            {"a_full_pull_that_ended_early_leaves_the_next_one_full", t_a_full_pull_that_ended_early_leaves_the_next_one_full},
            {"a_clock_that_went_back_puts_every_row", t_a_clock_that_went_back_puts_every_row},
            {"a_pull_again_forgets_seen_and_puts_every_row", t_a_pull_again_forgets_seen_and_puts_every_row},
            {"the_first_pull_after_six_hours_puts_every_row", t_the_first_pull_after_six_hours_puts_every_row},
            {"a_change_money_refused_is_put_again_an_hour_later", t_a_change_money_refused_is_put_again_an_hour_later},
            {"a_total_above_the_seen_capacity_puts_every_row", t_a_total_above_the_seen_capacity_puts_every_row},
            {"an_unsorted_listing_puts_every_row_after_the_break", t_an_unsorted_listing_puts_every_row_after_the_break})
