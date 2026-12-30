#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync_fold/chan_sync_fold.h"

enum {
    LOOKS_CHANNEL = 3,
    LOOKS_TIME_S = 1800000000,
    LOOKS_WAIT_MAX_S = 3600
};

static chan_sync_book looks_book;
static chan_sync_book looks_before;
static ev_head looks_head;

static chan_sync_channel *looks_chan(void) {
    return &looks_book.channels[LOOKS_CHANNEL - 1];
}

static chan_sync_item *looks_reset(void) {
    chan_sync_item *item = &looks_book.items[5];
    memset(&looks_book, 0, sizeof looks_book);
    memset(item->pub_id, 7, CHANNELS_ID_BYTES);
    item->channel = LOOKS_CHANNEL;
    item->phase = CHAN_PHASE_CHECK_IN_FLIGHT;
    item->operation = CHANNELS_OP_CHECK;
    item->step = CHANNELS_STEP_SINGLE;
    item->call = 41u;
    return item;
}

static void looks_read(uint8_t channel, uint32_t used, uint32_t total) {
    channels_quota_read event = {.read_utc = LOOKS_TIME_S, .used = used, .total = total, .channel = channel};
    chan_sync_book_on_quota_read(&looks_book, &looks_head, &event);
}

static void looks_failed(uint8_t result, uint32_t wait_s, uint8_t outcome) {
    channels_quota_failed event = {.wait_s = wait_s, .channel = LOOKS_CHANNEL, .result = result, .outcall_outcome = outcome};
    chan_sync_book_on_quota_failed(&looks_book, &looks_head, &event);
}

static void looks_wanted(uint8_t number, uint32_t wait_s, uint8_t reason) {
    channels_check_wanted event = {.wait_s = wait_s, .channel = LOOKS_CHANNEL, .check_number = number, .reason = reason};
    memset(event.pub_id, 7, CHANNELS_ID_BYTES);
    chan_sync_book_on_check_wanted(&looks_book, &looks_head, &event);
}

static void looks_result(uint8_t number, uint8_t verdict) {
    channels_check_result event = {.channel = LOOKS_CHANNEL, .check_number = number, .verdict = verdict};
    memset(event.pub_id, 7, CHANNELS_ID_BYTES);
    chan_sync_book_on_check_result(&looks_book, &looks_head, &event, (ev_bytes){0});
}

static void looks_alert(uint8_t reason, uint8_t stopped) {
    channels_alert event = {.channel = LOOKS_CHANNEL, .reason = reason, .stopped = stopped};
    memset(event.pub_id, 7, CHANNELS_ID_BYTES);
    chan_sync_book_on_alert(&looks_book, &looks_head, &event);
}

static void t_full_quota_holds_and_room_ends_only_that_hold(ctest_t *test) {
    chan_sync_channel *chan = looks_chan();
    (void)looks_reset();
    looks_read(LOOKS_CHANNEL, 50u, 50u);
    CHECK_EQ_U64(test, chan->quota.set, 1);
    CHECK_EQ_I64(test, chan->quota.read_utc, LOOKS_TIME_S);
    CHECK(test, chan->wait_s > 0u && chan->wait_s <= LOOKS_WAIT_MAX_S);
    CHECK_EQ_U64(test, chan->fresh, 1);
    CHECK_EQ_U64(test, chan->wait_is_quota, 1);
    looks_read(LOOKS_CHANNEL, 49u, 50u);
    CHECK_EQ_U64(test, chan->wait_s, 0);
    CHECK_EQ_U64(test, chan->fresh, 0);
    CHECK_EQ_U64(test, chan->wait_is_quota, 0);
    chan->wait_s = 90u;
    chan->fresh = 1u;
    looks_read(LOOKS_CHANNEL, 1u, 50u);
    CHECK_EQ_U64(test, chan->wait_s, 90);
    CHECK_EQ_U64(test, chan->fresh, 1);
}

static void t_longer_hold_stays(ctest_t *test) {
    chan_sync_channel *chan = looks_chan();
    (void)looks_reset();
    chan->wait_s = 500u;
    looks_failed(CHANNELS_RESULT_RATE_LIMITED, 400u, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, chan->wait_s, 500);
    CHECK_EQ_U64(test, chan->fresh, 0);
    looks_failed(CHANNELS_RESULT_RETRY, 500u, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, chan->wait_s, 500);
    CHECK_EQ_U64(test, chan->fresh, 0);
    CHECK_EQ_U64(test, chan->wait_is_quota, 1);
}

static void t_failed_reading_waits_and_is_forgotten(ctest_t *test) {
    chan_sync_channel *chan = looks_chan();
    (void)looks_reset();
    chan->quota.set = 1u;
    looks_failed(CHANNELS_RESULT_RETRY, 0u, OUTCALL_OUTCOME_TIMEOUT);
    CHECK_EQ_U64(test, chan->quota.set, 0);
    CHECK_EQ_U64(test, chan->wait_s, CHAN_SYNC_RETRY_BASE_S);
    CHECK_EQ_U64(test, chan->wait_is_quota, 1);
    CHECK_EQ_U64(test, chan->halted, 0);
    looks_failed(CHANNELS_RESULT_RATE_LIMITED, UINT32_MAX, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, chan->wait_s, LOOKS_WAIT_MAX_S);
    CHECK_EQ_U64(test, chan->wait_is_quota, 0);
}

static void t_refused_key_for_the_quota_halts(ctest_t *test) {
    chan_sync_channel *chan = looks_chan();
    (void)looks_reset();
    looks_failed(CHANNELS_RESULT_AUTH_REFUSED, 60u, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, chan->halted, 1);
    CHECK_EQ_U64(test, chan->halt_reason, CHANNELS_ALERT_AUTH_EXPIRED);
    CHECK_EQ_U64(test, chan->wait_s, 0);
    looks_failed(CHANNELS_RESULT_AUTH_REFUSED, 60u, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK_EQ_U64(test, chan->halt_reason, CHANNELS_ALERT_NOT_CONFIGURED);
}

static void t_wanted_look_waits_with_its_number(ctest_t *test) {
    const chan_sync_item *item = looks_reset();
    looks_wanted(3u, 240u, CHANNELS_UNKNOWN_TIMEOUT);
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_UNKNOWN_WAIT);
    CHECK_EQ_U64(test, item->call, 0);
    CHECK_EQ_U64(test, item->wait_s, 240);
    CHECK_EQ_U64(test, item->fresh, 1);
    CHECK_EQ_U64(test, item->checks_done, 2);
    CHECK_EQ_U64(test, item->unknown_reason, CHANNELS_UNKNOWN_TIMEOUT);
    looks_wanted(0u, 0u, CHANNELS_UNKNOWN_MAX + 1u);
    CHECK_EQ_U64(test, item->fresh, 0);
    CHECK_EQ_U64(test, item->checks_done, 2);
    CHECK_EQ_U64(test, item->unknown_reason, CHANNELS_UNKNOWN_RESTART);
}

static void t_look_number_only_grows(ctest_t *test) {
    const chan_sync_item *item = looks_reset();
    looks_result(2u, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, item->checks_done, 2);
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_CHECK_IN_FLIGHT);
    looks_result(1u, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, item->checks_done, 2);
    looks_result(CHANNELS_CHECKS_MAX + 1u, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, item->checks_done, 2);
}

static void t_absent_look_makes_the_step_due_again(ctest_t *test) {
    chan_sync_item *item = looks_reset();
    item->wait_s = 60u;
    item->fresh = 1u;
    item->unknown_reason = CHANNELS_UNKNOWN_LOST;
    looks_result(3u, CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_DUE);
    CHECK_EQ_U64(test, item->call, 0);
    CHECK_EQ_U64(test, item->wait_s, 0);
    CHECK_EQ_U64(test, item->fresh, 0);
    CHECK_EQ_U64(test, item->checks_done, 0);
    CHECK_EQ_U64(test, item->unknown_reason, 0);
    CHECK_EQ_U64(test, item->operation, CHANNELS_OP_SEND);
    item->step = CHANNELS_STEP_PUBLISH;
    looks_result(1u, CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, item->operation, CHANNELS_OP_PUBLISH_STEP);
}

static void t_alert_halts_or_frees_the_item(ctest_t *test) {
    const chan_sync_item *item = looks_reset();
    const chan_sync_channel *chan = looks_chan();
    looks_alert(CHANNELS_ALERT_AUTH_EXPIRED, 0u);
    CHECK_EQ_U64(test, chan->halted, 0);
    CHECK_EQ_U64(test, item->channel, LOOKS_CHANNEL);
    looks_alert(CHANNELS_ALERT_AUTH_EXPIRED, 1u);
    CHECK_EQ_U64(test, chan->halted, 1);
    CHECK_EQ_U64(test, chan->halt_reason, CHANNELS_ALERT_AUTH_EXPIRED);
    looks_alert(CHANNELS_ALERT_MAX + 1u, 1u);
    CHECK_EQ_U64(test, chan->halt_reason, CHANNELS_ALERT_REPEATED_FAILURE);
    looks_alert(CHANNELS_ALERT_UNKNOWN_GAVE_UP, 0u);
    CHECK_EQ_U64(test, item->channel, 0);
    CHECK_EQ_U64(test, item->phase, CHAN_PHASE_FREE);
}

static void t_unknown_channel_changes_nothing(ctest_t *test) {
    channels_quota_failed failed = {.channel = CHANNELS_CHANNELS_MAX + 1u, .result = CHANNELS_RESULT_AUTH_REFUSED};
    channels_check_wanted wanted = {.channel = 0u, .check_number = 1u};
    channels_check_result result = {.channel = 0u, .check_number = 1u, .verdict = CHANNELS_CHECK_ABSENT};
    channels_alert alert = {.channel = 0u, .reason = CHANNELS_ALERT_UNKNOWN_GAVE_UP};
    (void)looks_reset();
    memset(wanted.pub_id, 7, CHANNELS_ID_BYTES);
    memset(result.pub_id, 7, CHANNELS_ID_BYTES);
    memset(alert.pub_id, 7, CHANNELS_ID_BYTES);
    memcpy(&looks_before, &looks_book, sizeof looks_before);
    looks_read(0u, 9u, 9u);
    looks_read(CHANNELS_CHANNELS_MAX + 1u, 9u, 9u);
    chan_sync_book_on_quota_failed(&looks_book, &looks_head, &failed);
    chan_sync_book_on_check_wanted(&looks_book, &looks_head, &wanted);
    chan_sync_book_on_check_result(&looks_book, &looks_head, &result, (ev_bytes){0});
    chan_sync_book_on_alert(&looks_book, &looks_head, &alert);
    CHECK(test, memcmp(&looks_before, &looks_book, sizeof looks_before) == 0);
}

static void t_a_look_of_an_unknown_post_takes_the_step_it_names(ctest_t *test) {
    static const uint8_t named[] = {CHANNELS_STEP_SINGLE, CHANNELS_STEP_CONTAINER, CHANNELS_STEP_PUBLISH, CHANNELS_STEP_MAX + 3};
    static const uint8_t taken[] = {CHANNELS_STEP_SINGLE, CHANNELS_STEP_CONTAINER, CHANNELS_STEP_PUBLISH, CHANNELS_STEP_SINGLE};
    for (size_t index = 0; index < sizeof named; index++) {
        const channels_started event = {.pub_id = {9}, .call = 13, .operation = CHANNELS_OP_CHECK, .attempt = 1,
                                        .channel = LOOKS_CHANNEL, .service = CHANNELS_SERVICE_PHOTO_NET, .step = named[index]};
        memset(&looks_book, 0, sizeof looks_book);
        chan_sync_book_on_started(&looks_book, &looks_head, &event);
        CHECK_EQ_U64(test, looks_book.items[0].call, 13u);
        CHECK_EQ_U64(test, looks_book.items[0].step, taken[index]);
    }
}

CTEST_SUITE("chan_sync_fold_looks",
            {"full_quota_holds_and_room_ends_only_that_hold", t_full_quota_holds_and_room_ends_only_that_hold},
            {"longer_hold_stays", t_longer_hold_stays},
            {"failed_reading_waits_and_is_forgotten", t_failed_reading_waits_and_is_forgotten},
            {"refused_key_for_the_quota_halts", t_refused_key_for_the_quota_halts},
            {"wanted_look_waits_with_its_number", t_wanted_look_waits_with_its_number},
            {"look_number_only_grows", t_look_number_only_grows},
            {"absent_look_makes_the_step_due_again", t_absent_look_makes_the_step_due_again},
            {"alert_halts_or_frees_the_item", t_alert_halts_or_frees_the_item},
            {"unknown_channel_changes_nothing", t_unknown_channel_changes_nothing},
            {"a_look_of_an_unknown_post_takes_the_step_it_names", t_a_look_of_an_unknown_post_takes_the_step_it_names})
