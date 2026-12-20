#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static manual_state sel_state;
static manual_pack_summary sel_items[8];

static void open_one(uint8_t seed, uint8_t channel, int64_t due_utc, uint8_t pub_id[ASSIST_ID_BYTES]) {
    manual_fx_spec spec = {.seed = seed, .channel = channel, .due_utc = due_utc};
    (void)manual_fx_open_and_fold(&sel_state, &spec, pub_id);
}

static void t_open_list_is_oldest_first(ctest_t *test) {
    uint8_t first[ASSIST_ID_BYTES];
    uint8_t second[ASSIST_ID_BYTES];
    uint8_t third[ASSIST_ID_BYTES];
    manual_summary_page page = {.items = sel_items, .cap = 8};
    manual_init(&sel_state);
    open_one(1, 6, 3000, third);
    open_one(2, 6, 1000, first);
    open_one(3, 7, 2000, second);
    CHECK_EQ_U64(test, manual_open_list(&sel_state, &page), 3);
    CHECK_EQ_U64(test, page.total, 3);
    CHECK_EQ_U64(test, memcmp(sel_items[0].pub_id, first, 16), 0);
    CHECK_EQ_U64(test, memcmp(sel_items[1].pub_id, second, 16), 0);
    CHECK_EQ_U64(test, memcmp(sel_items[2].pub_id, third, 16), 0);
}

static void t_waiting_count_per_channel_and_pack_lookup(ctest_t *test) {
    uint8_t pub_one[ASSIST_ID_BYTES];
    uint8_t pub_two[ASSIST_ID_BYTES];
    uint8_t pub_three[ASSIST_ID_BYTES];
    manual_pack_summary summary;
    manual_init(&sel_state);
    open_one(10, 6, 1000, pub_one);
    open_one(11, 6, 2000, pub_two);
    open_one(12, 9, 3000, pub_three);
    CHECK_EQ_U64(test, manual_waiting_for_channel(&sel_state, 6), 2);
    CHECK_EQ_U64(test, manual_waiting_for_channel(&sel_state, 9), 1);
    CHECK_EQ_U64(test, manual_waiting_for_channel(&sel_state, 1), 0);
    CHECK_EQ_U64(test, manual_waiting_for_channel(&sel_state, 0), 0);
    CHECK_EQ_U64(test, manual_waiting_for_channel(&sel_state, 17), 0);
    CHECK(test, manual_pack_of(&sel_state, pub_two, &summary));
    CHECK_EQ_U64(test, summary.channel, 6);
    CHECK_EQ_I64(test, summary.due_utc, 2000);
}

static void t_fold_rejects_corrupt_records_and_tracks_unapplied(ctest_t *test) {
    ev_head head = {.len = sizeof(assist_manual_closed), .kind = ASSIST_MANUAL_CLOSED, .reserved = 0, .seq = 1};
    assist_manual_closed closed;
    manual_init(&sel_state);
    memset(&closed, 0, sizeof closed);
    manual_fx_fill_id(closed.pub_id, 5);
    closed.person = 1;
    closed.channel = 6;
    closed.reason = 99;
    CHECK(test, manual_fold(&sel_state, &head, &closed));
    CHECK_EQ_U64(test, sel_state.unapplied, 1);
    closed.reason = ASSIST_MANUAL_CLOSE_CANCELLED;
    closed.reserved[0] = 1;
    CHECK(test, manual_fold(&sel_state, &head, &closed));
    CHECK_EQ_U64(test, sel_state.unapplied, 2);
    CHECK_EQ_U64(test, manual_open_count(&sel_state), 0);
}

CTEST_SUITE("manual_select",
            {"open_list_is_oldest_first", t_open_list_is_oldest_first},
            {"waiting_count_per_channel_and_pack_lookup", t_waiting_count_per_channel_and_pack_lookup},
            {"fold_rejects_corrupt_records_and_tracks_unapplied",
             t_fold_rejects_corrupt_records_and_tracks_unapplied})
