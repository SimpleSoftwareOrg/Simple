#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_seen/src/icash_seen_glue.h"

static icash_seen_rows loose;
static outside_money_money money;
static const icash_seen_view view = {.rows = &loose, .money = &money};
static const int64_t hour_us = (int64_t)ICASH_SEEN_FULL_EVERY_S * 1000000;

static icash_arg arg_of(uint32_t prev_id) {
    icash_arg arg;
    memset(&arg, 0, sizeof arg);
    arg.prev_id = prev_id;
    return arg;
}

static pos_put_item item(uint32_t pos_id, uint32_t prev) {
    pos_put_item put;
    memset(&put, 0, sizeof put);
    put.pos_id = pos_id;
    put.prev_pos_id = prev;
    put.price_cents = 650;
    put.status = 1;
    memcpy(put.inv, "1041", 4);
    return put;
}

static pos_put_name name_of(uint32_t pos_id, const char *text) {
    pos_put_name put;
    memset(&put, 0, sizeof put);
    put.pos_id = pos_id;
    strncpy(put.name, text, sizeof put.name - 1u);
    return put;
}

static void listed(uint32_t first, uint32_t last) {
    ev_head head = {.time_us = 1};
    for (uint32_t pos_id = first; pos_id <= last; pos_id++) {
        pos_put_item put = item(pos_id, pos_id - 1u);
        pos_put_name name = name_of(pos_id, "x");
        icash_seen_rows_on_put_item(&loose, &head, &put);
        icash_seen_rows_on_put_item_name(&loose, &head, &name);
    }
}

static void money_holds(uint32_t first, uint32_t last) {
    memset(&money, 0, sizeof money);
    for (uint32_t pos_id = first; pos_id <= last && pos_id - first < POS_ITEMS_CAP; pos_id++) {
        money.pos.items[pos_id - first].key = pos_id + 1000u;
        money.pos.items[pos_id - first].pos_id = pos_id;
        money.pos.items[pos_id - first].flags = POS_FLAG_PULLED;
    }
}

static void money_flags(uint32_t pos_id, uint8_t flags) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (money.pos.items[slot].pos_id == pos_id) money.pos.items[slot].flags = flags;
    }
}

static outcall_go items_go(uint32_t prev_id) {
    outcall_go sent;
    icash_arg arg = arg_of(prev_id);
    memset(&sent, 0, sizeof sent);
    sent.operation = ICASH_OP_ITEMS;
    memcpy(sent.arg, &arg, sizeof arg);
    return sent;
}

static void t_a_put_with_a_gap_drops_at_most_six_seen_rows_like_money(ctest_t *test) {
    ev_head head = {.time_us = 1};
    pos_put_item put = item(20, 1);
    memset(&loose, 0, sizeof loose);
    listed(1, 20);
    CHECK_EQ_U64(test, icash_seen_between(&loose, 1, 20), 18);
    icash_seen_rows_on_put_item(&loose, &head, &put);
    CHECK_EQ_U64(test, icash_seen_between(&loose, 1, 20), 12);
    CHECK(test, icash_seen_find(&loose, 7) == NULL);
    CHECK(test, icash_seen_find(&loose, 8) != NULL);
    icash_seen_rows_on_put_item(&loose, &head, &put);
    icash_seen_rows_on_put_item(&loose, &head, &put);
    CHECK_EQ_U64(test, loose.count, 2);
}

static void t_copies_cover_the_live_money_items_in_the_gap_at_most_8(ctest_t *test) {
    pos_put_item put = item(20, 1);
    pos_put_item wide = item(200, 1);
    money_holds(1, 20);
    CHECK_EQ_U64(test, icash_seen_live_between(&money, 1, 20), 18);
    CHECK_EQ_U64(test, icash_seen_copies(&view, &put), 3);
    for (uint32_t pos_id = 2; pos_id <= 13; pos_id++) money_flags(pos_id, POS_FLAG_PULLED | POS_FLAG_GONE);
    money_flags(14, POS_FLAG_PULLED | POS_FLAG_LOCAL);
    money_flags(15, 0);
    CHECK_EQ_U64(test, icash_seen_live_between(&money, 1, 20), 4);
    CHECK_EQ_U64(test, icash_seen_copies(&view, &put), 1);
    money_holds(1, 200);
    CHECK_EQ_U64(test, icash_seen_copies(&view, &wide), ICASH_SEEN_COPIES_MAX);
    put = item(20, 30);
    CHECK_EQ_U64(test, icash_seen_copies(&view, &put), 1);
    CHECK_EQ_U64(test, ICASH_SEEN_COPIES_MAX * POS_GONE_PER_PUT < 64 ? 1 : 0, 1);
}

static void t_a_pull_end_drops_at_most_eight_rows_above_its_last(ctest_t *test) {
    ev_head head = {.time_us = 1};
    pos_pull_complete complete = {.last_pos_id = 2, .count = 2};
    memset(&loose, 0, sizeof loose);
    listed(1, 12);
    icash_seen_rows_on_pull_complete(&loose, &head, &complete);
    CHECK_EQ_U64(test, loose.count, 4);
    CHECK(test, icash_seen_find(&loose, 11) != NULL);
    CHECK(test, icash_seen_find(&loose, 10) == NULL);
    icash_seen_rows_on_pull_complete(&loose, &head, &complete);
    CHECK_EQ_U64(test, loose.count, 2);
}

static void t_an_empty_pull_end_drops_nothing_like_money(ctest_t *test) {
    ev_head head = {.time_us = 1};
    pos_pull_complete empty = {.last_pos_id = 0, .count = 0};
    memset(&loose, 0, sizeof loose);
    listed(1, 12);
    loose.full = 1;
    icash_seen_rows_on_pull_complete(&loose, &head, &empty);
    CHECK_EQ_U64(test, loose.count, 12);
    CHECK_EQ_U64(test, loose.full_at_us, 0);
}

static void t_a_start_keeps_every_row_and_the_last_full_time(ctest_t *test) {
    ev_head head = {.time_us = 1};
    ev_started started = {.starts = 2};
    memset(&loose, 0, sizeof loose);
    listed(1, 4);
    loose.full_at_us = 1;
    icash_seen_rows_on_rt_started(&loose, &head, &started);
    CHECK_EQ_U64(test, loose.count, 4);
    CHECK_EQ_U64(test, loose.full_at_us, 1);
}

static void t_a_pull_again_forgets_every_row(ctest_t *test) {
    ev_head head = {.time_us = 1};
    icash_pull_again again;
    memset(&again, 0, sizeof again);
    memset(&loose, 0, sizeof loose);
    listed(1, 4);
    loose.full_at_us = 1;
    icash_seen_rows_on_pull_again(&loose, &head, &again);
    CHECK_EQ_U64(test, loose.count, 0);
    CHECK_EQ_U64(test, loose.full_at_us, 0);
}

static void t_a_row_is_the_same_only_with_both_digests_and_no_gap(ctest_t *test) {
    pos_put_item put = item(3, 2);
    pos_put_name name = name_of(3, "x");
    pos_put_name other = name_of(3, "y");
    memset(&loose, 0, sizeof loose);
    listed(1, 4);
    money_holds(1, 4);
    CHECK(test, icash_seen_same(&view, &put, &name));
    CHECK(test, icash_seen_same(&view, &put, NULL));
    CHECK(test, !icash_seen_same(&view, &put, &other));
    put.price_cents = 651;
    CHECK(test, !icash_seen_same(&view, &put, &name));
    put = item(5, 4);
    CHECK(test, !icash_seen_same(&view, &put, NULL));
}

static void t_a_row_is_the_same_only_while_money_holds_it_and_no_gap(ctest_t *test) {
    ev_head head = {.time_us = 1};
    pos_put_item wide = item(3, 1);
    memset(&loose, 0, sizeof loose);
    icash_seen_rows_on_put_item(&loose, &head, &wide);
    money_holds(1, 4);
    CHECK(test, !icash_seen_same(&view, &wide, NULL));
    money_flags(2, POS_FLAG_PULLED | POS_FLAG_GONE);
    CHECK(test, icash_seen_same(&view, &wide, NULL));
    money_flags(3, POS_FLAG_PULLED | POS_FLAG_GONE);
    CHECK(test, !icash_seen_same(&view, &wide, NULL));
    money_flags(3, 0);
    CHECK(test, !icash_seen_same(&view, &wide, NULL));
}

static void t_skipping_is_open_only_without_full_overflow_or_a_large_total(ctest_t *test) {
    icash_seen_view blind = {.rows = &loose, .money = NULL};
    memset(&loose, 0, sizeof loose);
    CHECK(test, icash_seen_open(&view, ICASH_SEEN_CAP));
    CHECK(test, !icash_seen_open(&view, ICASH_SEEN_CAP + 1u));
    CHECK(test, !icash_seen_open(&blind, 1));
    blind.rows = NULL;
    blind.money = &money;
    CHECK(test, !icash_seen_open(&blind, 1));
    loose.full = 1;
    CHECK(test, !icash_seen_open(&view, 1));
    loose.full = 0;
    loose.overflow = 1;
    CHECK(test, !icash_seen_open(&view, 1));
}

static void t_the_first_listing_and_one_an_hour_after_a_full_end_are_full(ctest_t *test) {
    ev_head head = {.time_us = 5000000};
    outcall_go sent = items_go(0);
    pos_pull_complete complete = {.last_pos_id = 4, .count = 4};
    memset(&loose, 0, sizeof loose);
    icash_seen_rows_on_go(&loose, &head, &sent);
    CHECK_EQ_U64(test, loose.full, 1);
    CHECK_EQ_U64(test, loose.full_at_us, 0);
    icash_seen_rows_on_pull_complete(&loose, &head, &complete);
    CHECK_EQ_U64(test, loose.full_at_us, head.time_us);
    head.time_us += hour_us - 1;
    icash_seen_rows_on_go(&loose, &head, &sent);
    CHECK_EQ_U64(test, loose.full, 0);
    icash_seen_rows_on_pull_complete(&loose, &head, &complete);
    CHECK_EQ_U64(test, loose.full_at_us, 5000000);
    head.time_us += 1;
    icash_seen_rows_on_go(&loose, &head, &sent);
    CHECK_EQ_U64(test, loose.full, 1);
}

static void t_a_full_pull_without_its_end_leaves_the_next_one_full(ctest_t *test) {
    ev_head head = {.time_us = 5000000};
    outcall_go sent = items_go(0);
    pos_pull_complete complete = {.last_pos_id = 4, .count = 4};
    memset(&loose, 0, sizeof loose);
    icash_seen_rows_on_go(&loose, &head, &sent);
    icash_seen_rows_on_pull_complete(&loose, &head, &complete);
    head.time_us += hour_us;
    icash_seen_rows_on_go(&loose, &head, &sent);
    CHECK_EQ_U64(test, loose.full, 1);
    head.time_us += 600000000;
    icash_seen_rows_on_go(&loose, &head, &sent);
    CHECK_EQ_U64(test, loose.full, 1);
    CHECK_EQ_U64(test, loose.full_at_us, 5000000);
}

static void t_a_clock_that_went_back_or_is_unknown_makes_the_pull_full(ctest_t *test) {
    ev_head head = {.time_us = 5000000};
    outcall_go sent = items_go(0);
    pos_pull_complete complete = {.last_pos_id = 4, .count = 4};
    memset(&loose, 0, sizeof loose);
    icash_seen_rows_on_go(&loose, &head, &sent);
    icash_seen_rows_on_pull_complete(&loose, &head, &complete);
    head.time_us = 4999999;
    icash_seen_rows_on_go(&loose, &head, &sent);
    CHECK_EQ_U64(test, loose.full, 1);
    head.time_us = INT64_MIN;
    icash_seen_rows_on_go(&loose, &head, &sent);
    CHECK_EQ_U64(test, loose.full, 1);
    icash_seen_rows_on_pull_complete(&loose, &head, &complete);
    head.time_us = INT64_MAX;
    icash_seen_rows_on_go(&loose, &head, &sent);
    CHECK_EQ_U64(test, loose.full, 1);
}

static void t_a_full_seen_marks_overflow_and_the_next_pull_is_full(ctest_t *test) {
    ev_head head = {.time_us = 1};
    outcall_go sent;
    memset(&loose, 0, sizeof loose);
    for (uint32_t pos_id = 1; pos_id <= ICASH_SEEN_CAP + 1u; pos_id++) {
        pos_put_item put = item(pos_id, pos_id - 1u);
        icash_seen_rows_on_put_item(&loose, &head, &put);
    }
    CHECK_EQ_U64(test, loose.count, ICASH_SEEN_CAP);
    CHECK_EQ_U64(test, loose.overflow, 1);
    CHECK(test, icash_seen_find(&loose, ICASH_SEEN_CAP + 1u) == NULL);
    loose.full_at_us = head.time_us;
    sent = items_go(0);
    icash_seen_rows_on_go(&loose, &head, &sent);
    CHECK_EQ_U64(test, loose.full, 1);
    CHECK_EQ_U64(test, loose.overflow, 0);
}

static void t_a_later_page_keeps_the_mode_of_its_pull(ctest_t *test) {
    ev_head head = {.time_us = 1};
    outcall_go sent = items_go(0);
    outcall_go later = items_go(40);
    outcall_go groups = items_go(0);
    memset(&loose, 0, sizeof loose);
    groups.operation = ICASH_OP_GROUPS;
    icash_seen_rows_on_go(&loose, &head, &sent);
    CHECK_EQ_U64(test, loose.full, 1);
    loose.full_at_us = 1;
    head.time_us = 2;
    icash_seen_rows_on_go(&loose, &head, &later);
    CHECK_EQ_U64(test, loose.full, 1);
    loose.full = 0;
    icash_seen_rows_on_go(&loose, &head, &later);
    CHECK_EQ_U64(test, loose.full, 0);
    icash_seen_rows_on_go(&loose, &head, &groups);
    CHECK_EQ_U64(test, loose.full, 0);
    CHECK_EQ_U64(test, loose.full_at_us, 1);
}

static bool every_byte_counts(const void *record, size_t bytes) {
    unsigned char copy[sizeof(pos_put_name) > sizeof(pos_put_item) ? sizeof(pos_put_name) : sizeof(pos_put_item)];
    uint64_t digest = icash_seen_digest(record, bytes);
    if (bytes > sizeof copy) return false;
    for (size_t index = 0; index < bytes; index++) {
        for (unsigned flip = 1; flip <= UINT8_MAX; flip++) {
            memcpy(copy, record, bytes);
            copy[index] = (unsigned char)(copy[index] ^ flip);
            if (icash_seen_digest(copy, bytes) == digest) return false;
        }
    }
    return true;
}

static void t_any_change_to_one_field_of_a_put_changes_its_digest(ctest_t *test) {
    pos_put_item put = item(41, 40);
    pos_put_name name = name_of(41, "Лимонада");
    CHECK(test, every_byte_counts(&put, sizeof put));
    CHECK(test, every_byte_counts(&name, sizeof name));
    CHECK(test, icash_seen_digest(&put, sizeof put) != icash_seen_digest(&name, sizeof name));
}


CTEST_SUITE("icash_seen",
            {"a_put_with_a_gap_drops_at_most_six_seen_rows_like_money", t_a_put_with_a_gap_drops_at_most_six_seen_rows_like_money},
            {"copies_cover_the_live_money_items_in_the_gap_at_most_8", t_copies_cover_the_live_money_items_in_the_gap_at_most_8},
            {"a_pull_end_drops_at_most_eight_rows_above_its_last", t_a_pull_end_drops_at_most_eight_rows_above_its_last},
            {"an_empty_pull_end_drops_nothing_like_money", t_an_empty_pull_end_drops_nothing_like_money},
            {"a_start_keeps_every_row_and_the_last_full_time", t_a_start_keeps_every_row_and_the_last_full_time},
            {"a_pull_again_forgets_every_row", t_a_pull_again_forgets_every_row},
            {"a_row_is_the_same_only_with_both_digests_and_no_gap", t_a_row_is_the_same_only_with_both_digests_and_no_gap},
            {"a_row_is_the_same_only_while_money_holds_it_and_no_gap",
             t_a_row_is_the_same_only_while_money_holds_it_and_no_gap},
            {"skipping_is_open_only_without_full_overflow_or_a_large_total",
             t_skipping_is_open_only_without_full_overflow_or_a_large_total},
            {"the_first_listing_and_one_an_hour_after_a_full_end_are_full",
             t_the_first_listing_and_one_an_hour_after_a_full_end_are_full},
            {"a_full_pull_without_its_end_leaves_the_next_one_full", t_a_full_pull_without_its_end_leaves_the_next_one_full},
            {"a_clock_that_went_back_or_is_unknown_makes_the_pull_full",
             t_a_clock_that_went_back_or_is_unknown_makes_the_pull_full},
            {"a_full_seen_marks_overflow_and_the_next_pull_is_full", t_a_full_seen_marks_overflow_and_the_next_pull_is_full},
            {"a_later_page_keeps_the_mode_of_its_pull", t_a_later_page_keeps_the_mode_of_its_pull},
            {"any_change_to_one_field_of_a_put_changes_its_digest", t_any_change_to_one_field_of_a_put_changes_its_digest})
