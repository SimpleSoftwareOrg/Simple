#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

static chan_watch_book preset_book;

static void fill_book_confirmed(void) {
    memset(&preset_book, 0, sizeof preset_book);
    preset_book.channels[2].channel = 3;
    preset_book.channels[2].has_desc = 1;
    preset_book.channels[2].mode_said = posting_channel_mode_by_descriptor(0, EDITORIAL_MODE_API);
    preset_book.channels[2].outcome_class = EDITORIAL_CLASS_LISTING;
    preset_book.channels[2].service = 3;
    preset_book.channels[2].enabled = 1;
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        chan_watch_item *item = &preset_book.items[index];
        chan_watch_bench_make_id(item->pub_id, index + 1);
        item->channel = 3;
        item->state = CHAN_WATCH_STATE_CONFIRMED;
        item->order = index + 1;
        item->live_utc = CHAN_WATCH_BENCH_BASE_TIME_S;
        item->confirmed_utc = (int64_t)CHAN_WATCH_BENCH_BASE_TIME_S + (int64_t)index * 10;
        item->until_utc = (int64_t)CHAN_WATCH_BENCH_BASE_TIME_S + 14 * 86400;
        item->has_until = 1;
        item->wait_s = CHAN_WATCH_DEFAULT_REPEAT_S;
    }
    preset_book.next_order = CHAN_WATCH_CAP;
}

static void t_past_capacity_evicts_oldest_confirmed_first(ctest_t *test) {
    uint8_t oldest_id[CHANNELS_ID_BYTES];
    uint8_t second_id[CHANNELS_ID_BYTES];
    uint8_t added_id[CHANNELS_ID_BYTES];
    fill_book_confirmed();
    preset_book.items[0].confirmed_utc = CHAN_WATCH_BENCH_BASE_TIME_S + 50000;
    preset_book.items[4].confirmed_utc = CHAN_WATCH_BENCH_BASE_TIME_S + 1;
    preset_book.items[7].confirmed_utc = CHAN_WATCH_BENCH_BASE_TIME_S + 2;
    chan_watch_bench_make_id(oldest_id, 5);
    chan_watch_bench_make_id(second_id, 8);
    chan_watch_bench_make_id(added_id, 2001);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_preset(&preset_book));
    CHECK(test, chan_watch_bench_pub_live(2001, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "new1"));
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), oldest_id).state, CHAN_WATCH_STATE_NONE);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), second_id).state, CHAN_WATCH_STATE_CONFIRMED);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), added_id).state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, chan_watch_bench_book()->evicted, 1);
    CHECK(test, chan_watch_bench_pub_live(2002, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "new2"));
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), second_id).state, CHAN_WATCH_STATE_NONE);
    CHECK_EQ_U64(test, chan_watch_bench_book()->evicted, 2);
}

static void t_full_of_waiting_drops_without_evicting_unconfirmed(ctest_t *test) {
    uint8_t first_id[CHANNELS_ID_BYTES];
    uint8_t added_id[CHANNELS_ID_BYTES];
    fill_book_confirmed();
    for (uint32_t index = 0; index < CHAN_WATCH_CAP; index++) {
        preset_book.items[index].state = CHAN_WATCH_STATE_WAITING;
    }
    chan_watch_bench_make_id(first_id, 1);
    chan_watch_bench_make_id(added_id, 3001);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_preset(&preset_book));
    CHECK(test, chan_watch_bench_pub_live(3001, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "drop1"));
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), first_id).state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), added_id).state, CHAN_WATCH_STATE_NONE);
    CHECK_EQ_U64(test, chan_watch_bench_book()->dropped, 1);
    CHECK_EQ_U64(test, chan_watch_bench_book()->evicted, 0);
}

static void t_channel_desc_after_live_promotes_or_relabels(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    chan_watch_unwatched_entry list[4];
    chan_watch_bench_make_id(pub_id, 50);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_pub_live(50, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "late3"));
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_UNWATCHED);
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 3, list, 4), 1);
    CHECK_EQ_U64(test, list[0].reason, 255);
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 3, list, 4), 0);
}

CTEST_SUITE("chan_watch_capacity",
            {"past_capacity_evicts_oldest_confirmed_first", t_past_capacity_evicts_oldest_confirmed_first},
            {"full_of_waiting_drops_without_evicting_unconfirmed",
             t_full_of_waiting_drops_without_evicting_unconfirmed},
            {"channel_desc_after_live_promotes_or_relabels", t_channel_desc_after_live_promotes_or_relabels})
