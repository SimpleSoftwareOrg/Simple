#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { FREE_POST = 1002, FREE_STEP_CHANNEL = 5, FREE_STEP_PUB = 55 };

static void free_open(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_set_gap(1, 0));
    CHECK(test, bench_set_switch(1, 1));
}

static bool free_said(const char *words, size_t words_bytes) {
    channels_refusal_text refusal;
    char text[128];
    bench_tail_buf buf = {.fixed = &refusal, .fixed_len = sizeof refusal, .tail = text, .tail_cap = sizeof text};
    if (!bench_find_output_tail(CHANNELS_REFUSAL_TEXT, 0, &buf) || refusal.text_bytes != words_bytes) return false;
    return memcmp(text, words, words_bytes) == 0;
}

static void free_refused(ctest_t *test, uint8_t reason) {
    static const char not_free[] = "not sent: an older message of this post is online or could be";
    static const char no_room[] = "not sent: Simple has no room for another message";
    channels_ended ended;
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_STARTED), 0);
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK_EQ_U64(test, ended.reason, reason);
    CHECK_EQ_U64(test, ended.call, 0);
    CHECK(test, reason == 0 ? free_said(no_room, sizeof no_room - 1) : free_said(not_free, sizeof not_free - 1));
}

static void t_free_an_older_message_stops_every_new_one(ctest_t *test) {
    for (uint32_t story = 0; story < 4; story++) {
        posting_book_pub *old;
        free_open(test);
        CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
        old = bench_hold_message(1, FREE_POST, 1);
        old->state = story < 2 ? POSTING_BOOK_PUB_LIVE : POSTING_BOOK_PUB_DUE;
        old->deletion = story == 1 ? POSTING_BOOK_DELETION_RUNS : POSTING_BOOK_DELETION_NONE;
        old->is_call_out = story == 2 ? 1 : 0;
        old->is_lost = story == 3 ? 1 : 0;
        CHECK(test, bench_tick(0));
        free_refused(test, CHANNELS_REFUSED_NOT_FREE);
        CHECK(test, bench_tick(0));
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
        CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 0);
    }
}

static void t_free_a_due_one_or_another_post_stops_nothing(ctest_t *test) {
    free_open(test);
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    (void)bench_hold_message(1, FREE_POST, 1);
    bench_hold_message(3, FREE_POST + 1, 1)->state = POSTING_BOOK_PUB_LIVE;
    bench_hold_message(4, FREE_POST, 2)->state = POSTING_BOOK_PUB_LIVE;
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0);
}

static void t_free_nothing_goes_out_without_its_own_row(ctest_t *test) {
    free_open(test);
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    bench_hold_message(2, FREE_POST, 1)->used = 0;
    CHECK(test, bench_tick(0));
    free_refused(test, 0);
}

static void t_free_the_last_row_does_not_stop_its_own_message(ctest_t *test) {
    free_open(test);
    for (uint32_t num = 1; num <= POSTING_BOOK_PUBS; num++) {
        if (num != 2) (void)bench_hold_message(num, FREE_POST + num, 1);
    }
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_free_a_change_or_a_deletion_does_not_ask(ctest_t *test) {
    static const uint8_t operations[] = {EDITORIAL_FOLLOW_OP_EDIT, EDITORIAL_FOLLOW_OP_DELETE};
    for (size_t index = 0; index < sizeof operations; index++) {
        editorial_pub_follow_op event = {.revision = 2, .operation = operations[index], .channel = 1, .remote_id_bytes = 2};
        unsigned char room[sizeof event + 2];
        free_open(test);
        bench_make_id(event.pub_id, 2);
        bench_make_id(event.old_pub_id, 1);
        bench_make_id(event.post_id, FREE_POST);
        memcpy(room, &event, sizeof event);
        memcpy(room + sizeof event, "42", 2);
        bench_hold_message(1, FREE_POST, 1)->state = POSTING_BOOK_PUB_LIVE;
        CHECK(test, chan_sync_bench_step(BENCH_PUB_FOLLOW_KIND, room, sizeof room));
        CHECK(test, bench_tick(0));
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
    }
}

static void free_answer(ctest_t *test, uint16_t operation, const channels_done_arg *arg) {
    outcall_want want = {0};
    outcall_done done;
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, operation);
    done = bench_make_done(want.call, FREE_STEP_CHANNEL, operation, OUTCALL_OUTCOME_OK);
    done = bench_done_with_arg(&done, arg);
    CHECK(test, bench_answer(&done));
}

static void free_two_step(ctest_t *test) {
    const channels_done_arg quota = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .expires_in_s = 100};
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(FREE_STEP_CHANNEL, 5, EDITORIAL_CLASS_LISTING, EDITORIAL_CHAN_TWO_STEP));
    CHECK(test, bench_set_switch(FREE_STEP_CHANNEL, 1));
    CHECK(test, bench_queue_pub(FREE_STEP_PUB, FREE_STEP_CHANNEL, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    free_answer(test, CHANNELS_OP_CHECK, &quota);
}

static void t_free_a_container_and_its_publishing_ask_too(ctest_t *test) {
    const channels_done_arg ready = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 5, .remote_id = "ctr42"};
    free_two_step(test);
    bench_hold_message(1, FREE_STEP_PUB + 1000, FREE_STEP_CHANNEL)->state = POSTING_BOOK_PUB_LIVE;
    CHECK(test, bench_tick(0));
    free_refused(test, CHANNELS_REFUSED_NOT_FREE);
    free_two_step(test);
    CHECK(test, bench_tick(0));
    free_answer(test, CHANNELS_OP_SEND, &ready);
    bench_hold_message(1, FREE_STEP_PUB + 1000, FREE_STEP_CHANNEL)->state = POSTING_BOOK_PUB_LIVE;
    CHECK(test, bench_tick(0) && bench_tick(59));
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), FREE_STEP_CHANNEL).total, 0);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

CTEST_SUITE("chan_sync_free",
            {"an_older_message_stops_every_new_one", t_free_an_older_message_stops_every_new_one},
            {"a_due_one_or_another_post_stops_nothing", t_free_a_due_one_or_another_post_stops_nothing},
            {"nothing_goes_out_without_its_own_row", t_free_nothing_goes_out_without_its_own_row},
            {"the_last_row_does_not_stop_its_own_message", t_free_the_last_row_does_not_stop_its_own_message},
            {"a_change_or_a_deletion_does_not_ask", t_free_a_change_or_a_deletion_does_not_ask},
            {"a_container_and_its_publishing_ask_too", t_free_a_container_and_its_publishing_ask_too})
