#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync_fold/chan_sync_fold.h"

static chan_sync_book chan_sync_fold_test_book;
static ev_head chan_sync_fold_test_head;

static void chan_sync_fold_test_reset(void) {
    memset(&chan_sync_fold_test_book, 0, sizeof chan_sync_fold_test_book);
    memset(&chan_sync_fold_test_head, 0, sizeof chan_sync_fold_test_head);
}

static void chan_sync_fold_test_id(uint8_t *out, uint8_t value) {
    memset(out, 0, CHANNELS_ID_BYTES);
    out[0] = value;
    out[1] = 7;
}

static chan_sync_item *chan_sync_fold_test_item(chan_sync_book *book, uint8_t channel, uint8_t value) {
    chan_sync_item *item = &book->items[0];
    chan_sync_fold_test_id(item->pub_id, value);
    item->channel = channel;
    item->phase = CHAN_PHASE_IN_FLIGHT;
    item->operation = CHANNELS_OP_SEND;
    item->step = CHANNELS_STEP_CONTAINER;
    return item;
}

static void t_chan_sync_fold_constants_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, CHAN_SYNC_FOLD_CLASS_LISTING, 1);
    CHECK_EQ_U64(test, CHAN_SYNC_FOLD_TWO_STEP_FLAG, 8);
}

static void t_chan_sync_fold_item_set_stage_resets_item(ctest_t *test) {
    chan_sync_item item;
    memset(&item, 0x5a, sizeof item);
    chan_sync_item_set_stage(&item, CHAN_STAGE_PUBLISH);
    CHECK_EQ_U64(test, item.stage, CHAN_STAGE_PUBLISH);
    CHECK_EQ_U64(test, item.step, CHANNELS_STEP_PUBLISH);
    CHECK_EQ_U64(test, item.operation, CHANNELS_OP_PUBLISH_STEP);
    CHECK_EQ_U64(test, item.phase, CHAN_PHASE_DUE);
    CHECK_EQ_U64(test, item.call, 0);
    CHECK_EQ_U64(test, item.wait_s, 0);
    CHECK_EQ_U64(test, item.fresh, 0);
    CHECK_EQ_U64(test, item.checks_done, 0);
    CHECK_EQ_U64(test, item.retry_count, 0);
    memset(&item, 0x5a, sizeof item);
    chan_sync_item_set_stage(&item, CHAN_STAGE_CAROUSEL_ITEM);
    CHECK_EQ_U64(test, item.stage, CHAN_STAGE_CAROUSEL_ITEM);
    CHECK_EQ_U64(test, item.step, CHANNELS_STEP_CONTAINER);
    CHECK_EQ_U64(test, item.operation, CHANNELS_OP_SEND);
    CHECK_EQ_U64(test, item.phase, CHAN_PHASE_DUE);
}

static void t_chan_sync_fold_switch_set_clears_auth_halt(ctest_t *test) {
    channels_switch_set event = {.person = 9, .channel = 2, .enabled = 1};
    chan_sync_fold_test_reset();
    chan_sync_fold_test_book.channels[1].halted = 1;
    chan_sync_fold_test_book.channels[1].halt_reason = CHANNELS_ALERT_AUTH_EXPIRED;
    chan_sync_fold_test_book.channels[1].refresh_used = 1;
    chan_sync_fold_test_book.channels[1].refresh_pending = 1;
    chan_sync_book_on_switch_set(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[1].switch_on, 1);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[1].halted, 0);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[1].halt_reason, 0);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[1].refresh_used, 0);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[1].refresh_pending, 0);
}

static void t_chan_sync_fold_switch_set_rejects_bad_fields(ctest_t *test) {
    channels_switch_set event = {.person = 9, .channel = 2, .enabled = 1};
    chan_sync_fold_test_reset();
    event.person = 0;
    chan_sync_book_on_switch_set(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[1].switch_on, 0);
    event.person = 9;
    event.enabled = 2;
    chan_sync_book_on_switch_set(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[1].switch_on, 0);
    event.enabled = 1;
    event.channel = 0;
    chan_sync_book_on_switch_set(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[1].switch_on, 0);
    event.channel = 17;
    chan_sync_book_on_switch_set(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[1].switch_on, 0);
}

static void t_chan_sync_fold_started_allocates_and_updates_item(ctest_t *test) {
    channels_started event;
    memset(&event, 0, sizeof event);
    chan_sync_fold_test_reset();
    chan_sync_fold_test_id(event.pub_id, 3);
    event.call = 11;
    event.operation = CHANNELS_OP_SEND;
    event.attempt = 2;
    event.channel = 1;
    event.service = CHANNELS_SERVICE_PHOTO_NET;
    event.step = CHANNELS_STEP_CONTAINER;
    chan_sync_book_on_started(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].phase, CHAN_PHASE_IN_FLIGHT);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].call, 11);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].operation, CHANNELS_OP_SEND);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].attempt, 2);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].step, CHANNELS_STEP_CONTAINER);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.next_call, 11);
    event.call = 12;
    event.operation = CHANNELS_OP_CHECK;
    event.step = CHANNELS_STEP_MAX + 3;
    chan_sync_book_on_started(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].phase, CHAN_PHASE_CHECK_IN_FLIGHT);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].call, 12);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].step, CHANNELS_STEP_CONTAINER);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.next_call, 12);
}

static void t_chan_sync_fold_started_quota_does_not_use_queue(ctest_t *test) {
    channels_started event;
    memset(&event, 0, sizeof event);
    chan_sync_fold_test_reset();
    event.call = 17;
    event.operation = CHANNELS_OP_CHECK;
    event.channel = 3;
    event.service = 5;
    event.step = CHANNELS_STEP_SINGLE;
    chan_sync_book_on_started(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[2].quota.call, 17);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].phase, CHAN_PHASE_FREE);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.next_call, 17);
}

static void t_chan_sync_fold_started_token_refresh_records_time(ctest_t *test) {
    channels_started event;
    memset(&event, 0, sizeof event);
    chan_sync_fold_test_reset();
    chan_sync_fold_test_head.time_us = 1200000000;
    chan_sync_fold_test_book.channels[0].refresh_used = 0;
    chan_sync_fold_test_book.channels[0].refresh_pending = 1;
    event.call = 21;
    event.operation = CHANNELS_OP_TOKEN_REFRESH;
    event.channel = 1;
    event.service = 2;
    event.step = CHANNELS_STEP_SINGLE;
    chan_sync_book_on_started(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].refresh_used, 1);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].refresh_pending, 0);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].refresh_time_set, 1);
    CHECK_EQ_I64(test, chan_sync_fold_test_book.channels[0].last_refresh_utc, 1200);
}

static void t_chan_sync_fold_started_rejects_bad_fields(ctest_t *test) {
    channels_started event;
    memset(&event, 0, sizeof event);
    chan_sync_fold_test_reset();
    event.call = 5;
    event.operation = CHANNELS_OP_SEND;
    event.channel = 0;
    event.service = 1;
    chan_sync_book_on_started(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event);
    event.channel = 1;
    event.service = 0;
    chan_sync_book_on_started(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event);
    event.service = 1;
    event.operation = 0;
    chan_sync_book_on_started(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].phase, CHAN_PHASE_FREE);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.next_call, 0);
}

static void chan_sync_fold_test_carousel_send(uint8_t channel, uint8_t slot, uint8_t total, const char *text) {
    channels_carousel_item_ready ready;
    size_t length = strlen(text);
    memset(&ready, 0, sizeof ready);
    chan_sync_fold_test_id(ready.pub_id, 40);
    ready.channel = channel;
    ready.slot = slot;
    ready.total = total;
    ready.container_id_bytes = (uint16_t)length;
    chan_sync_book_on_carousel_item_ready(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &ready,
                                          (ev_bytes){.bytes = (const unsigned char *)text, .len = (uint32_t)length});
}

static void t_chan_sync_fold_carousel_ready_advances_stage(ctest_t *test) {
    chan_sync_fold_test_reset();
    (void)chan_sync_fold_test_item(&chan_sync_fold_test_book, 5, 40);
    chan_sync_fold_test_carousel_send(5, 1, 3, "one");
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].carousel.done, 1);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].carousel.total, 3);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].stage, CHAN_STAGE_CAROUSEL_ITEM);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].operation, CHANNELS_OP_SEND);
    chan_sync_fold_test_carousel_send(5, 3, 3, "three");
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].carousel.done, 3);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].stage, CHAN_STAGE_CAROUSEL);
}

static void t_chan_sync_fold_carousel_ready_rejects_bad_events(ctest_t *test) {
    chan_sync_fold_test_reset();
    (void)chan_sync_fold_test_item(&chan_sync_fold_test_book, 5, 40);
    chan_sync_fold_test_carousel_send(4, 1, 3, "one");
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].carousel.done, 0);
    chan_sync_fold_test_carousel_send(5, 4, 3, "one");
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].carousel.done, 0);
    chan_sync_fold_test_carousel_send(5, 1, 3, "bad id!");
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].carousel.done, 0);
    chan_sync_book_on_carousel_item_ready(NULL, &chan_sync_fold_test_head, NULL, (ev_bytes){0});
}

static void chan_sync_fold_test_ended_event(channels_ended *event, uint8_t channel, uint8_t result) {
    memset(event, 0, sizeof *event);
    chan_sync_fold_test_id(event->pub_id, 50);
    event->channel = channel;
    event->result = result;
    event->operation = CHANNELS_OP_SEND;
    event->step = CHANNELS_STEP_CONTAINER;
}

static void t_chan_sync_fold_ended_live_records_success_and_live_post(ctest_t *test) {
    channels_ended event;
    chan_sync_fold_test_reset();
    chan_sync_fold_test_head.time_us = 5000000;
    chan_sync_fold_test_book.channels[0].flags = CHAN_SYNC_FOLD_TWO_STEP_FLAG;
    chan_sync_fold_test_book.channels[0].refresh_used = 1;
    (void)chan_sync_fold_test_item(&chan_sync_fold_test_book, 1, 50);
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_LIVE);
    event.remote_id_bytes = 3;
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = (const unsigned char *)"abc", .len = 3});
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].last_ok_set, 1);
    CHECK_EQ_I64(test, chan_sync_fold_test_book.channels[0].last_ok_utc, 5);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].last_ok_remote_bytes, 3);
    CHECK_EQ_MEM(test, chan_sync_fold_test_book.channels[0].last_ok_remote_id, 3, "abc", 3);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].refresh_used, 0);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].quota.live_count, 1);
    CHECK_EQ_I64(test, chan_sync_fold_test_book.channels[0].quota.live_utc[0], 5);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].phase, CHAN_PHASE_FREE);
}

static void t_chan_sync_fold_ended_failure_and_refused_rearm(ctest_t *test) {
    channels_ended event;
    chan_sync_fold_test_reset();
    chan_sync_fold_test_head.time_us = 7000000;
    chan_sync_fold_test_book.channels[0].refresh_used = 1;
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_CONTENT_REFUSED);
    event.http_status = 422;
    event.outcall_outcome = OUTCALL_OUTCOME_REFUSED;
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].last_fail_set, 1);
    CHECK_EQ_I64(test, chan_sync_fold_test_book.channels[0].last_fail_utc, 7);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].last_fail_status, 422);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].last_fail_result, CHANNELS_RESULT_CONTENT_REFUSED);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].last_fail_outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].fail_streak, 1);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].refresh_used, 0);
}

static void t_chan_sync_fold_ended_queue_busy_is_not_failure(ctest_t *test) {
    channels_ended event;
    chan_sync_fold_test_reset();
    chan_sync_fold_test_head.time_us = 9000000;
    chan_sync_item *item = chan_sync_fold_test_item(&chan_sync_fold_test_book, 1, 50);
    item->call = 8;
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_QUEUE_BUSY);
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].last_fail_set, 0);
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_DUE);
    CHECK_EQ_U64(test, item->call, 0);
    CHECK_EQ_U64(test, item->wait_s, CHAN_SYNC_BUSY_WAIT_S);
    CHECK_EQ_U64(test, item->fresh, 1);
}

static void t_chan_sync_fold_ended_container_ready_keeps_id_and_stage(ctest_t *test) {
    channels_ended event;
    chan_sync_fold_test_reset();
    chan_sync_item *item = chan_sync_fold_test_item(&chan_sync_fold_test_book, 5, 50);
    item->call = 4;
    chan_sync_fold_test_ended_event(&event, 5, CHANNELS_RESULT_CONTAINER_READY);
    event.remote_id_bytes = 4;
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = (const unsigned char *)"ctr9", .len = 4});
    CHECK_EQ_U64(test, item->stage, CHAN_STAGE_PUBLISH);
    CHECK_EQ_U64(test, item->step, CHANNELS_STEP_PUBLISH);
    CHECK_EQ_U64(test, item->operation, CHANNELS_OP_PUBLISH_STEP);
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_DUE);
    CHECK_EQ_U64(test, item->container_bytes, 4);
    CHECK_EQ_MEM(test, item->container_id, 4, "ctr9", 4);
    CHECK_EQ_U64(test, item->call, 0);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[4].last_ok_remote_bytes, 4);
}

static void t_chan_sync_fold_ended_retry_and_rate_limit(ctest_t *test) {
    channels_ended event;
    chan_sync_fold_test_reset();
    chan_sync_item *item = chan_sync_fold_test_item(&chan_sync_fold_test_book, 1, 50);
    item->retry_count = 2;
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_RETRY);
    event.wait_s = 120;
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_DUE);
    CHECK_EQ_U64(test, item->wait_s, 120);
    CHECK_EQ_U64(test, item->fresh, 1);
    CHECK_EQ_U64(test, item->retry_count, 3);
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_RATE_LIMITED);
    event.wait_s = 5000;
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].wait_s, 3600);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].fresh, 1);
}

static void t_chan_sync_fold_ended_unknown_unauthorized_saves_container(ctest_t *test) {
    channels_ended event;
    chan_sync_fold_test_reset();
    chan_sync_fold_test_book.channels[0].outcome_class = CHAN_SYNC_FOLD_CLASS_LISTING;
    chan_sync_item *item = chan_sync_fold_test_item(&chan_sync_fold_test_book, 1, 50);
    item->call = 4;
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_UNKNOWN);
    event.reason = CHANNELS_UNKNOWN_BAD_ANSWER;
    event.outcall_outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    event.remote_id_bytes = 3;
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = (const unsigned char *)"ctr", .len = 3});
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_UNKNOWN_WAIT);
    CHECK_EQ_U64(test, item->call, 0);
    CHECK_EQ_U64(test, item->unknown_reason, CHANNELS_UNKNOWN_BAD_ANSWER);
    CHECK_EQ_U64(test, item->container_bytes, 3);
    CHECK_EQ_MEM(test, item->container_id, 3, "ctr", 3);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].halted, 1);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].halt_reason, CHANNELS_ALERT_AUTH_EXPIRED);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].refresh_pending, 1);
}

static void t_chan_sync_fold_ended_unknown_follow_and_checks_limit(ctest_t *test) {
    channels_ended event;
    chan_sync_fold_test_reset();
    chan_sync_fold_test_book.channels[0].outcome_class = CHAN_SYNC_FOLD_CLASS_LISTING;
    chan_sync_item *item = chan_sync_fold_test_item(&chan_sync_fold_test_book, 1, 50);
    item->operation = CHANNELS_OP_EDIT;
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_UNKNOWN);
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_FREE);
    item = chan_sync_fold_test_item(&chan_sync_fold_test_book, 1, 50);
    item->checks_done = CHAN_SYNC_CHECKS_MAX;
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_UNKNOWN);
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_FREE);
    item = chan_sync_fold_test_item(&chan_sync_fold_test_book, 1, 50);
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_UNKNOWN);
    event.reason = 200;
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_UNKNOWN_WAIT);
    CHECK_EQ_U64(test, item->unknown_reason, CHANNELS_UNKNOWN_RESTART);
}

static void t_chan_sync_fold_ended_terminal_auth_stops_channel(ctest_t *test) {
    channels_ended event;
    chan_sync_fold_test_reset();
    chan_sync_item *item = chan_sync_fold_test_item(&chan_sync_fold_test_book, 1, 50);
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_AUTH_REFUSED);
    event.outcall_outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].halted, 1);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].halt_reason, CHANNELS_ALERT_AUTH_EXPIRED);
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_DUE);
}

static void t_chan_sync_fold_ended_not_configured_keeps_due_item(ctest_t *test) {
    channels_ended event;
    chan_sync_fold_test_reset();
    chan_sync_item *item = chan_sync_fold_test_item(&chan_sync_fold_test_book, 1, 50);
    item->call = 3;
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_AUTH_REFUSED);
    event.outcall_outcome = OUTCALL_OUTCOME_NOT_CONFIGURED;
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].halted, 1);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].halt_reason, CHANNELS_ALERT_NOT_CONFIGURED);
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_DUE);
    CHECK_EQ_U64(test, item->call, 0);
}

static void t_chan_sync_fold_ended_check_unauthorized_moves_to_unknown_wait(ctest_t *test) {
    channels_ended event;
    chan_sync_fold_test_reset();
    chan_sync_item *item = chan_sync_fold_test_item(&chan_sync_fold_test_book, 1, 50);
    item->operation = CHANNELS_OP_CHECK;
    item->call = 3;
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_AUTH_REFUSED);
    event.operation = CHANNELS_OP_CHECK;
    event.outcall_outcome = OUTCALL_OUTCOME_UNAUTHORIZED;
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_UNKNOWN_WAIT);
    CHECK_EQ_U64(test, item->call, 0);
}

static void t_chan_sync_fold_ended_refreshed_clears_halt_and_keeps_used(ctest_t *test) {
    channels_ended event;
    chan_sync_fold_test_reset();
    chan_sync_fold_test_book.channels[0].halted = 1;
    chan_sync_fold_test_book.channels[0].halt_reason = CHANNELS_ALERT_AUTH_EXPIRED;
    chan_sync_fold_test_book.channels[0].refresh_pending = 1;
    chan_sync_fold_test_book.channels[0].refresh_used = 1;
    chan_sync_item *item = chan_sync_fold_test_item(&chan_sync_fold_test_book, 1, 50);
    item->operation = CHANNELS_OP_TOKEN_REFRESH;
    chan_sync_fold_test_ended_event(&event, 1, CHANNELS_RESULT_REFRESHED);
    event.operation = CHANNELS_OP_TOKEN_REFRESH;
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].halted, 0);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].halt_reason, 0);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].refresh_pending, 0);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].refresh_used, 1);
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_FREE);
}

static void t_chan_sync_fold_ended_rejects_bad_channel(ctest_t *test) {
    channels_ended event;
    chan_sync_fold_test_reset();
    chan_sync_fold_test_ended_event(&event, 0, CHANNELS_RESULT_LIVE);
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    chan_sync_fold_test_ended_event(&event, 17, CHANNELS_RESULT_LIVE);
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event,
                            (ev_bytes){.bytes = NULL, .len = 0});
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].last_ok_set, 0);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.channels[0].last_fail_set, 0);
}

static chan_sync_channel *chan_sync_fold_test_refresh(uint8_t service, uint8_t result, uint32_t wait_s) {
    channels_ended event = {.channel = 3u, .operation = CHANNELS_OP_TOKEN_REFRESH, .result = result, .wait_s = wait_s};
    chan_sync_channel *chan = &chan_sync_fold_test_book.channels[2];
    chan_sync_fold_test_reset();
    chan_sync_fold_test_book.items[0].channel = 3u;
    chan_sync_fold_test_book.items[0].phase = CHAN_PHASE_IN_FLIGHT;
    chan_sync_fold_test_book.items[0].operation = CHANNELS_OP_TOKEN_REFRESH;
    chan->service = service;
    chan->token_use_s = 7u;
    chan->halted = 1u;
    chan->halt_reason = 1u;
    chan->refresh_pending = 1u;
    chan_sync_book_on_ended(&chan_sync_fold_test_book, &chan_sync_fold_test_head, &event, (ev_bytes){0});
    return chan;
}

static void t_chan_sync_fold_refresh_keeps_the_life_of_the_token(ctest_t *test) {
    CHECK_EQ_U64(test, chan_sync_fold_test_refresh(3u, CHANNELS_RESULT_REFRESHED, 3599u)->token_use_s, 3299);
    CHECK_EQ_U64(test, chan_sync_fold_test_refresh(3u, CHANNELS_RESULT_AUTH_REFUSED, 0u)->token_use_s, 0);
    CHECK_EQ_U64(test, chan_sync_fold_test_refresh(2u, CHANNELS_RESULT_REFRESHED, 3599u)->token_use_s, 7);
}

static void t_chan_sync_fold_refresh_that_waits_does_not_halt(ctest_t *test) {
    const chan_sync_channel *chan = chan_sync_fold_test_refresh(3u, CHANNELS_RESULT_RETRY, 120u);
    CHECK_EQ_U64(test, chan->wait_s, 120);
    CHECK_EQ_U64(test, chan->fresh, 1);
    CHECK_EQ_U64(test, chan->halted, 0);
    CHECK_EQ_U64(test, chan->halt_reason, 0);
    CHECK_EQ_U64(test, chan->refresh_pending, 0);
    CHECK_EQ_U64(test, chan_sync_fold_test_book.items[0].phase, 0);
}

CTEST_SUITE("chan_sync_fold",
            {"refresh_keeps_the_life_of_the_token", t_chan_sync_fold_refresh_keeps_the_life_of_the_token},
            {"refresh_that_waits_does_not_halt", t_chan_sync_fold_refresh_that_waits_does_not_halt},
            {"constants_pinned", t_chan_sync_fold_constants_pinned},
            {"item_set_stage_resets_item", t_chan_sync_fold_item_set_stage_resets_item},
            {"switch_set_clears_auth_halt", t_chan_sync_fold_switch_set_clears_auth_halt},
            {"switch_set_rejects_bad_fields", t_chan_sync_fold_switch_set_rejects_bad_fields},
            {"started_allocates_and_updates_item", t_chan_sync_fold_started_allocates_and_updates_item},
            {"started_quota_does_not_use_queue", t_chan_sync_fold_started_quota_does_not_use_queue},
            {"started_token_refresh_records_time", t_chan_sync_fold_started_token_refresh_records_time},
            {"started_rejects_bad_fields", t_chan_sync_fold_started_rejects_bad_fields},
            {"carousel_ready_advances_stage", t_chan_sync_fold_carousel_ready_advances_stage},
            {"carousel_ready_rejects_bad_events", t_chan_sync_fold_carousel_ready_rejects_bad_events},
            {"ended_live_records_success_and_live_post",
             t_chan_sync_fold_ended_live_records_success_and_live_post},
            {"ended_failure_and_refused_rearm", t_chan_sync_fold_ended_failure_and_refused_rearm},
            {"ended_queue_busy_is_not_failure", t_chan_sync_fold_ended_queue_busy_is_not_failure},
            {"ended_container_ready_keeps_id_and_stage",
             t_chan_sync_fold_ended_container_ready_keeps_id_and_stage},
            {"ended_retry_and_rate_limit", t_chan_sync_fold_ended_retry_and_rate_limit},
            {"ended_unknown_unauthorized_saves_container",
             t_chan_sync_fold_ended_unknown_unauthorized_saves_container},
            {"ended_unknown_follow_and_checks_limit", t_chan_sync_fold_ended_unknown_follow_and_checks_limit},
            {"ended_terminal_auth_stops_channel", t_chan_sync_fold_ended_terminal_auth_stops_channel},
            {"ended_not_configured_keeps_due_item", t_chan_sync_fold_ended_not_configured_keeps_due_item},
            {"ended_check_unauthorized_moves_to_unknown_wait",
             t_chan_sync_fold_ended_check_unauthorized_moves_to_unknown_wait},
            {"ended_refreshed_clears_halt_and_keeps_used",
             t_chan_sync_fold_ended_refreshed_clears_halt_and_keeps_used},
            {"ended_rejects_bad_channel", t_chan_sync_fold_ended_rejects_bad_channel})
