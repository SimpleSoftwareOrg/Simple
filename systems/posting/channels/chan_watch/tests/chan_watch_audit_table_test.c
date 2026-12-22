#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

static editorial_pub_due chan_watch_audit_make_due_for_table(uint32_t pub_num, uint32_t post_num, uint32_t revision,
                                                             uint8_t channel) {
    editorial_pub_due event;
    memset(&event, 0, sizeof event);
    chan_watch_bench_make_id(event.pub_id, pub_num);
    chan_watch_bench_make_id(event.post_id, post_num);
    event.revision = revision;
    event.channel = channel;
    event.mode = EDITORIAL_MODE_API;
    return event;
}

static editorial_pub_live chan_watch_audit_make_live_for_table(uint32_t pub_num, uint8_t channel) {
    editorial_pub_live event;
    memset(&event, 0, sizeof event);
    chan_watch_bench_make_id(event.pub_id, pub_num);
    event.live_utc = CHAN_WATCH_BENCH_BASE_TIME_S;
    event.channel = channel;
    event.actor = EDITORIAL_PUB_ACTOR_SYSTEM;
    return event;
}

static void chan_watch_audit_t_link_table_cap_ignores_extra_pub_due(ctest_t *test) {
    editorial_pub_due extra = chan_watch_audit_make_due_for_table(5000, 9999, 1, 3);
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    for (uint32_t number = 1; number <= 1024; number++) {
        editorial_pub_due event = chan_watch_audit_make_due_for_table(number, 10000 + number, 1, 3);
        CHECK(test, chan_watch_audit_fold_event(CHAN_WATCH_BENCH_PUB_DUE_KIND, &event, NULL, 0));
    }
    CHECK_EQ_U64(test, chan_watch_bench_book()->links[1023].used, 1);
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_fold_event(CHAN_WATCH_BENCH_PUB_DUE_KIND, &extra, NULL, 0));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_link_table_at_cap_updates_existing(ctest_t *test) {
    editorial_pub_due update = chan_watch_audit_make_due_for_table(1, 7777, 9, 3);
    CHECK(test, chan_watch_bench_open());
    for (uint32_t number = 1; number <= 1024; number++) {
        editorial_pub_due event = chan_watch_audit_make_due_for_table(number, 20000 + number, 1, 3);
        CHECK(test, chan_watch_audit_fold_event(CHAN_WATCH_BENCH_PUB_DUE_KIND, &event, NULL, 0));
    }
    CHECK(test, chan_watch_audit_fold_event(CHAN_WATCH_BENCH_PUB_DUE_KIND, &update, NULL, 0));
    CHECK_EQ_U64(test, chan_watch_bench_book()->links[0].revision, 9);
    CHECK_EQ_U64(test, chan_watch_bench_book()->links[0].used, 1);
}

static void chan_watch_audit_t_until_set_at_link_cap_updates_item_only(ctest_t *test) {
    channels_watch_until_set until_event;
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(5000, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x5000"));
    for (uint32_t number = 1; number <= 1024; number++) {
        editorial_pub_due event = chan_watch_audit_make_due_for_table(number, 30000 + number, 1, 3);
        CHECK(test, chan_watch_audit_fold_event(CHAN_WATCH_BENCH_PUB_DUE_KIND, &event, NULL, 0));
    }
    memset(&until_event, 0, sizeof until_event);
    chan_watch_bench_make_id(until_event.pub_id, 5000);
    until_event.until_utc = CHAN_WATCH_BENCH_BASE_TIME_S + 123;
    until_event.channel = 3;
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_fold_event(CHANNELS_WATCH_UNTIL_SET, &until_event, NULL, 0));
    CHECK_EQ_U64(test, memcmp(before.links, chan_watch_bench_book()->links, sizeof before.links), 0);
    CHECK_EQ_I64(test, chan_watch_bench_book()->items[0].until_utc, CHAN_WATCH_BENCH_BASE_TIME_S + 123);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].has_until, 1);
}

static void chan_watch_audit_t_unwatched_table_cap_ignores_extra_live(ctest_t *test) {
    editorial_pub_live extra = chan_watch_audit_make_live_for_table(5000, 1);
    uint8_t extra_id[CHANNELS_ID_BYTES];
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(1, 1, EDITORIAL_MODE_API, EDITORIAL_CLASS_RECORD_ONLY));
    for (uint32_t number = 1; number <= 1024; number++) {
        editorial_pub_live event = chan_watch_audit_make_live_for_table(number, 1);
        CHECK(test, chan_watch_audit_fold_event(CHAN_WATCH_BENCH_PUB_LIVE_KIND, &event, NULL, 0));
    }
    CHECK_EQ_U64(test, chan_watch_bench_book()->unwatched[1023].used, 1);
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 1, NULL, 0), 1024);
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_fold_event(CHAN_WATCH_BENCH_PUB_LIVE_KIND, &extra, NULL, 0));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 1, NULL, 0), 1024);
    chan_watch_bench_make_id(extra_id, 5000);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), extra_id).state, CHAN_WATCH_STATE_NONE);
}

static void chan_watch_audit_t_next_call_zero_starts_at_1073741825(ctest_t *test) {
    static chan_watch_book modified;
    outcall_want want;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(700, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x700"));
    modified = *chan_watch_bench_book();
    modified.next_call = 0;
    CHECK(test, chan_watch_bench_preset(&modified));
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(599));
    CHECK(test, chan_watch_bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.call, 1073741825);
}

static void chan_watch_audit_t_next_call_max_starts_at_1073741825(ctest_t *test) {
    static chan_watch_book modified;
    outcall_want want;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(701, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x701"));
    modified = *chan_watch_bench_book();
    modified.next_call = UINT32_MAX;
    CHECK(test, chan_watch_bench_preset(&modified));
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(599));
    CHECK(test, chan_watch_bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.call, 1073741825);
}

CTEST_SUITE("chan_watch_audit_table",
            {"link_table_cap_ignores_extra_pub_due",
             chan_watch_audit_t_link_table_cap_ignores_extra_pub_due},
            {"link_table_at_cap_updates_existing",
             chan_watch_audit_t_link_table_at_cap_updates_existing},
            {"until_set_at_link_cap_updates_item_only",
             chan_watch_audit_t_until_set_at_link_cap_updates_item_only},
            {"unwatched_table_cap_ignores_extra_live",
             chan_watch_audit_t_unwatched_table_cap_ignores_extra_live},
            {"next_call_zero_starts_at_1073741825",
             chan_watch_audit_t_next_call_zero_starts_at_1073741825},
            {"next_call_max_starts_at_1073741825",
             chan_watch_audit_t_next_call_max_starts_at_1073741825})
