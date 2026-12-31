#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum {
    ASKED = BENCH_NOON + 100,
    HOUR = 3600,
    OTHER_CHANGE = 7,
    OTHER_KEY = 2,
    CATEGORY_KEY = 1,
    NEW_GROUP = 40,
    PRESS_EVERY_S = 10
};

static uint32_t lost_adds;
static bool cut_items;
static bool unread_row;
static bool cut_groups;

static void put_done(icash_ended *ended, const icash_done *done) {
    memcpy(ended->done, done, sizeof ended->done);
}

static void answer_items(icash_ended *ended) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, cut_items ? 0 : ICASH_DONE_END, cut_items ? ICASH_SYNC_PAGE_ROWS : 1);
    done.total = 1;
    done.put = unread_row ? 0 : 1;
    put_done(ended, &done);
}

static void answer_groups(icash_ended *ended) {
    icash_done done = bench_done(ICASH_ANSWER_DATA, ICASH_DONE_END, 1);
    done.total = cut_groups ? 2 : 1;
    done.put = 1;
    done.last_id = BENCH_GROUP;
    put_done(ended, &done);
}

static void landed(const scene_call *call) {
    bool item = call->operation == ICASH_OP_ADD;
    if (item) (void)bench_pos_change_done(call->arg.item_id, BENCH_KEY, BENCH_POS_ID);
    if (!item) (void)bench_pos_category_done(call->arg.item_id, POS_GROUP_LOCAL + CATEGORY_KEY, NEW_GROUP);
}

static void answer(const scene_call *call, icash_ended *ended) {
    bool add = call->operation == ICASH_OP_ADD || call->operation == ICASH_OP_GROUP_ADD;
    if (call->operation == ICASH_OP_ITEMS) answer_items(ended);
    if (call->operation == ICASH_OP_GROUPS) answer_groups(ended);
    if (!add) return;
    if (lost_adds == 0) {
        landed(call);
        return;
    }
    lost_adds--;
    ended->outcome = OUTCALL_OUTCOME_TIMEOUT;
}

static bool warm(uint32_t lost) {
    lost_adds = lost;
    cut_items = false;
    unread_row = false;
    cut_groups = false;
    if (!icash_sync_scene_open()) return false;
    icash_sync_scene_run(BENCH_NOON, ASKED, answer);
    return true;
}

static bool add_waits(uint32_t lost) {
    return warm(lost) && bench_pos_change(BENCH_CHANGE, 1, BENCH_KEY, POS_CHANGE_ADD);
}

static uint32_t sent(uint16_t operation, int64_t until) {
    return icash_sync_scene_between(operation, ASKED, until);
}

static const icash_sync_doubt *item_doubt(void) {
    return &icash_sync_scene_state()->doubts.adds[ICASH_SYNC_ADD_ITEM];
}

static icash_sync_tell item_tell(void) {
    icash_sync_doubtful found;
    return icash_sync_add_tell(icash_sync_scene_state(), bench_money(), ICASH_SYNC_ADD_ITEM, &found);
}

static int64_t second_send(uint16_t operation) {
    for (int64_t moment = ASKED; moment < ASKED + HOUR; moment++) {
        if (sent(operation, moment + 1) == 2) return moment;
    }
    return 0;
}

static void t_an_unanswered_add_waits_for_two_listings_five_minutes_apart(ctest_t *test) {
    int64_t again;
    CHECK(test, add_waits(1));
    icash_sync_scene_run(ASKED, ASKED + 400, answer);
    CHECK_EQ_U64(test, item_doubt()->listings, 1);
    CHECK_EQ_U64(test, sent(ICASH_OP_ADD, ASKED + 400), 1);
    icash_sync_scene_run(ASKED + 400, ASKED + HOUR, answer);
    again = second_send(ICASH_OP_ADD);
    CHECK(test, again > 0);
    CHECK(test, again - ASKED >= ICASH_SYNC_ADD_APART_S);
    CHECK(test, icash_sync_scene_between(ICASH_OP_ITEMS, ASKED, again) >= 2);
}

static void t_sync_now_does_not_shorten_the_wait(ctest_t *test) {
    sync_run_wanted pressed;
    int64_t again;
    memset(&pressed, 0, sizeof pressed);
    pressed.adapter = SYNC_ADAPTER_ICASH;
    CHECK(test, add_waits(1));
    for (int64_t now = ASKED; now < ASKED + HOUR; now++) {
        if (now % PRESS_EVERY_S == 0) icash_sync_scene_fold(&sync_run_wanted_entry, &pressed, now);
        icash_sync_scene_tick(now, 0, answer);
    }
    again = second_send(ICASH_OP_ADD);
    CHECK(test, icash_sync_scene_between(ICASH_OP_ITEMS, ASKED, ASKED + ICASH_SYNC_ADD_APART_S) > 2);
    CHECK(test, again - ASKED >= ICASH_SYNC_ADD_APART_S);
}

static void t_a_restart_keeps_the_wait(ctest_t *test) {
    ev_started started;
    icash_sync_doubt before;
    memset(&started, 0, sizeof started);
    CHECK(test, add_waits(1));
    icash_sync_scene_run(ASKED, ASKED + 200, answer);
    before = *item_doubt();
    CHECK_EQ_U64(test, before.listings, 1);
    icash_sync_scene_fold(&ev_rt_started_entry, &started, ASKED + 200);
    CHECK(test, memcmp(&before, item_doubt(), sizeof before) == 0);
    icash_sync_scene_run(ASKED + 200, ASKED + 300, answer);
    CHECK_EQ_U64(test, sent(ICASH_OP_ADD, ASKED + 300), 1);
}

static void t_a_cut_listing_never_counts_and_three_of_them_stop(ctest_t *test) {
    CHECK(test, add_waits(1));
    cut_items = true;
    icash_sync_scene_run(ASKED, ASKED + 700, answer);
    CHECK_EQ_U64(test, item_doubt()->listings, 0);
    CHECK(test, item_doubt()->cuts > 0 && item_doubt()->cuts < ICASH_SYNC_ADD_CUTS);
    CHECK_EQ_U64(test, item_tell(), ICASH_SYNC_TELL_HELD);
    icash_sync_scene_run(ASKED + 700, ASKED + HOUR, answer);
    CHECK_EQ_U64(test, item_tell(), ICASH_SYNC_TELL_STOP);
    CHECK_EQ_U64(test, sent(ICASH_OP_ADD, ASKED + HOUR), 1);
}

static void t_a_listing_with_an_unread_row_never_counts(ctest_t *test) {
    CHECK(test, add_waits(1));
    unread_row = true;
    icash_sync_scene_run(ASKED, ASKED + 700, answer);
    CHECK_EQ_U64(test, item_doubt()->listings, 0);
    CHECK(test, item_doubt()->cuts > 0);
    icash_sync_scene_run(ASKED + 700, ASKED + HOUR, answer);
    CHECK_EQ_U64(test, item_tell(), ICASH_SYNC_TELL_STOP);
    CHECK_EQ_U64(test, sent(ICASH_OP_ADD, ASKED + HOUR), 1);
}

static void t_a_complete_listing_clears_the_cut_ones(ctest_t *test) {
    CHECK(test, add_waits(1));
    cut_items = true;
    icash_sync_scene_run(ASKED, ASKED + 200, answer);
    cut_items = false;
    icash_sync_scene_run(ASKED + 200, ASKED + HOUR, answer);
    CHECK_EQ_U64(test, item_doubt()->cuts, 0);
    CHECK_EQ_U64(test, sent(ICASH_OP_ADD, ASKED + HOUR), 2);
}

static void t_a_second_unanswered_send_is_the_last(ctest_t *test) {
    CHECK(test, add_waits(2));
    icash_sync_scene_run(ASKED, ASKED + 4 * HOUR, answer);
    CHECK_EQ_U64(test, sent(ICASH_OP_ADD, ASKED + 4 * HOUR), 2);
    CHECK_EQ_U64(test, item_doubt()->sends, 2);
    CHECK_EQ_U64(test, item_tell(), ICASH_SYNC_TELL_STOP);
}

static void t_an_edit_of_the_waiting_add_does_not_pass_the_wait(ctest_t *test) {
    CHECK(test, add_waits(1));
    icash_sync_scene_run(ASKED, ASKED + 200, answer);
    CHECK(test, bench_pos_change(BENCH_CHANGE, 2, BENCH_KEY, POS_CHANGE_ADD));
    icash_sync_scene_run(ASKED + 200, ASKED + 400, answer);
    CHECK_EQ_U64(test, sent(ICASH_OP_ADD, ASKED + 400), 1);
    CHECK_EQ_U64(test, item_tell(), ICASH_SYNC_TELL_HELD);
}

static void t_updates_pass_while_an_add_waits_and_other_adds_do_not(ctest_t *test) {
    CHECK(test, add_waits(1));
    icash_sync_scene_run(ASKED, ASKED + 200, answer);
    CHECK(test, bench_pos_change(OTHER_CHANGE, 1, OTHER_KEY, POS_CHANGE_ADD));
    icash_sync_scene_run(ASKED + 200, ASKED + 400, answer);
    CHECK_EQ_U64(test, sent(ICASH_OP_ADD, ASKED + 400), 1);
    CHECK(test, bench_pos_item(OTHER_KEY, BENCH_POS_ID));
    CHECK(test, bench_pos_change(OTHER_CHANGE + 1, 1, OTHER_KEY, POS_CHANGE_UPDATE));
    icash_sync_scene_run(ASKED + 400, ASKED + 402, answer);
    CHECK_EQ_U64(test, sent(ICASH_OP_UPDATE, ASKED + 402) > 0, 1);
}

static void t_an_unanswered_category_waits_the_same_way(ctest_t *test) {
    CHECK(test, warm(1) && bench_pos_category_add(BENCH_CATEGORY_CHANGE, 1, CATEGORY_KEY, "Invented Specials"));
    cut_groups = true;
    icash_sync_scene_run(ASKED, ASKED + 700, answer);
    CHECK_EQ_U64(test, sent(ICASH_OP_GROUP_ADD, ASKED + 700), 1);
    CHECK(test, icash_sync_scene_state()->doubts.adds[ICASH_SYNC_ADD_GROUP].cuts > 0);
    cut_groups = false;
    icash_sync_scene_run(ASKED + 700, ASKED + HOUR, answer);
    CHECK_EQ_U64(test, sent(ICASH_OP_GROUP_ADD, ASKED + HOUR), 2);
}

static bool tick_with(uint8_t listings, uint8_t sends, uint8_t cuts) {
    static icash_sync_sync image;
    if (!icash_sync_bench_reset() || !bench_pos_change(BENCH_CHANGE, 1, BENCH_KEY, POS_CHANGE_ADD)) return false;
    image = *bench_sync();
    image.doubts.adds[ICASH_SYNC_ADD_ITEM] = (icash_sync_doubt){
        .change = BENCH_CHANGE, .sends = sends, .listings = listings, .cuts = cuts, .absent_utc = BENCH_NOON};
    return icash_sync_bench_preset(&image) && icash_sync_bench_tick(0);
}

static void t_the_first_tick_after_it_says_that_icash_did_not_answer(ctest_t *test) {
    pos_failure held;
    CHECK(test, tick_with(0, 1, 0));
    CHECK(test, icash_sync_bench_output(OUTSIDE_FOREIGN_POS_CHANGE_HELD, &held, sizeof held));
    CHECK_EQ_U64(test, held.change, BENCH_CHANGE);
    CHECK_EQ_U64(test, held.rev, 1);
    CHECK_EQ_STR(test, held.reason, "iCash didn't answer");
    CHECK_EQ_U64(test, bench_sync()->doubts.adds[ICASH_SYNC_ADD_ITEM].shown_rev, 1);
}

static void check_stop(ctest_t *test, const char *reason) {
    static const char title[] = "New on iCash";
    unsigned char raised[NOTIFY_RAISE_BYTES + sizeof title - 1];
    pos_failure stopped;
    notify_raise raise;
    memset(raised, 0, sizeof raised);
    CHECK(test, icash_sync_bench_output(OUTSIDE_FOREIGN_POS_CHANGE_REFUSED, &stopped, sizeof stopped));
    CHECK_EQ_STR(test, stopped.reason, reason);
    CHECK_EQ_U64(test, icash_sync_bench_output_kind(icash_sync_bench_outputs() - 1u), OUTSIDE_FOREIGN_NOTIFY_RAISE);
    CHECK(test, icash_sync_bench_output(OUTSIDE_FOREIGN_NOTIFY_RAISE, raised, sizeof raised));
    CHECK(test, memcmp(raised + NOTIFY_RAISE_BYTES, title, sizeof title - 1) == 0);
    memcpy(&raise, raised, sizeof raise);
    CHECK_EQ_U64(test, raise.kind, NOTIFY_KIND_POS_UNCONFIRMED);
    CHECK_EQ_U64(test, raise.subject[0], BENCH_CHANGE);
    CHECK_EQ_U64(test, bench_sync()->doubts.adds[ICASH_SYNC_ADD_ITEM].told_rev, 1);
}

static void t_the_end_refuses_the_change_and_raises_a_notification(ctest_t *test) {
    CHECK(test, tick_with(ICASH_SYNC_ADD_LISTINGS, ICASH_SYNC_ADD_SENDS, 0));
    check_stop(test, "iCash didn't answer twice; check iCash, then change it again");
    CHECK(test, tick_with(0, 1, ICASH_SYNC_ADD_CUTS));
    check_stop(test, "iCash's list came back incomplete; look in iCash first");
}

CTEST_SUITE("icash_sync_doubt",
            {"an_unanswered_add_waits_for_two_listings_five_minutes_apart",
             t_an_unanswered_add_waits_for_two_listings_five_minutes_apart},
            {"sync_now_does_not_shorten_the_wait", t_sync_now_does_not_shorten_the_wait},
            {"a_restart_keeps_the_wait", t_a_restart_keeps_the_wait},
            {"a_cut_listing_never_counts_and_three_of_them_stop", t_a_cut_listing_never_counts_and_three_of_them_stop},
            {"a_listing_with_an_unread_row_never_counts", t_a_listing_with_an_unread_row_never_counts},
            {"a_complete_listing_clears_the_cut_ones", t_a_complete_listing_clears_the_cut_ones},
            {"a_second_unanswered_send_is_the_last", t_a_second_unanswered_send_is_the_last},
            {"an_edit_of_the_waiting_add_does_not_pass_the_wait", t_an_edit_of_the_waiting_add_does_not_pass_the_wait},
            {"updates_pass_while_an_add_waits_and_other_adds_do_not",
             t_updates_pass_while_an_add_waits_and_other_adds_do_not},
            {"an_unanswered_category_waits_the_same_way", t_an_unanswered_category_waits_the_same_way},
            {"the_first_tick_after_it_says_that_icash_did_not_answer",
             t_the_first_tick_after_it_says_that_icash_did_not_answer},
            {"the_end_refuses_the_change_and_raises_a_notification",
             t_the_end_refuses_the_change_and_raises_a_notification})
