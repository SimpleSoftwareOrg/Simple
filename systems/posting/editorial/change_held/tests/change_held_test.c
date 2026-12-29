#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/alert_book/alert_book_write.h"
#include "systems/posting/editorial/change_held/change_held.h"

enum { HELD_CHANNEL = 3, HELD_OTHER = 4, HELD_NOW = 1800000000 };

static posting_alerts_state held_alerts;
static pub_follow_state held_follow;
static publications_channel held_channels[EDITORIAL_CHANNELS_MAX];
static const uint8_t HELD_PUB[EDITORIAL_ID_BYTES] = {7};

static void held_open(uint8_t status, uint8_t reason) {
    posting_alerts_init(&held_alerts);
    memset(&held_follow, 0, sizeof held_follow);
    memset(held_channels, 0, sizeof held_channels);
    held_channels[HELD_CHANNEL - 1] = (publications_channel){.channel = HELD_CHANNEL, .mode = EDITORIAL_MODE_API, .enabled = 1};
    posting_alerts_note_switch(&held_alerts, HELD_CHANNEL, true);
    held_follow.action_count = 1;
    held_follow.actions[0] = (pub_follow_action){.channel = HELD_CHANNEL, .operation = EDITORIAL_FOLLOW_OP_DELETE, .status = status, .reason = reason};
    memcpy(held_follow.actions[0].pub_id, HELD_PUB, sizeof HELD_PUB);
}

static change_held_why held_now(int64_t now_utc, uint8_t operation) {
    const change_held_facts facts = {.alerts = &held_alerts, .follow = &held_follow, .channels = held_channels, .now_utc = now_utc};
    return change_held_of(&facts, HELD_PUB, HELD_CHANNEL, operation);
}

static void t_a_waiting_deletion_is_held_by_the_channel(ctest_t *test) {
    held_open(PUB_FOLLOW_STATUS_PENDING, 0);
    CHECK_EQ_U64(test, held_now(HELD_NOW, EDITORIAL_FOLLOW_OP_DELETE), CHANGE_HELD_NOT);
    posting_alerts_note_switch(&held_alerts, HELD_CHANNEL, false);
    CHECK_EQ_U64(test, held_now(HELD_NOW, EDITORIAL_FOLLOW_OP_DELETE), CHANGE_HELD_OFF);
    CHECK_EQ_U64(test, held_now(HELD_NOW, EDITORIAL_FOLLOW_OP_EDIT), CHANGE_HELD_NOT);
}

static void t_a_pause_holds_until_it_is_over(ctest_t *test) {
    held_open(PUB_FOLLOW_STATUS_PENDING, 0);
    posting_stops_pause(&held_alerts.stops, HELD_CHANNEL, (int64_t)HELD_NOW * 1000000, 30);
    CHECK_EQ_U64(test, held_now(HELD_NOW + 29, EDITORIAL_FOLLOW_OP_DELETE), CHANGE_HELD_PAUSED);
    CHECK_EQ_U64(test, held_now(HELD_NOW + 30, EDITORIAL_FOLLOW_OP_DELETE), CHANGE_HELD_NOT);
    posting_alerts_note_switch(&held_alerts, HELD_CHANNEL, false);
    CHECK_EQ_U64(test, held_now(HELD_NOW, EDITORIAL_FOLLOW_OP_DELETE), CHANGE_HELD_OFF);
}

static void t_a_call_on_its_way_is_not_held(ctest_t *test) {
    held_open(PUB_FOLLOW_STATUS_IN_FLIGHT, 0);
    posting_alerts_note_switch(&held_alerts, HELD_CHANNEL, false);
    CHECK_EQ_U64(test, held_now(HELD_NOW, EDITORIAL_FOLLOW_OP_DELETE), CHANGE_HELD_NOT);
    held_open(PUB_FOLLOW_STATUS_IN_FLIGHT, PUB_FOLLOW_BACK_FOR_A_PAUSE);
    CHECK_EQ_U64(test, held_now(HELD_NOW, EDITORIAL_FOLLOW_OP_DELETE), CHANGE_HELD_PAUSED);
    held_open(PUB_FOLLOW_STATUS_FAILED, 0);
    posting_alerts_note_switch(&held_alerts, HELD_CHANNEL, false);
    CHECK_EQ_U64(test, held_now(HELD_NOW, EDITORIAL_FOLLOW_OP_DELETE), CHANGE_HELD_NOT);
}

static void t_only_the_own_channel_counts(ctest_t *test) {
    const change_held_facts facts = {.alerts = &held_alerts, .follow = &held_follow, .now_utc = HELD_NOW};
    const change_held_facts nothing = {.follow = &held_follow, .now_utc = HELD_NOW};
    held_open(PUB_FOLLOW_STATUS_PENDING, 0);
    CHECK_EQ_U64(test, change_held_by_channel(&facts, HELD_OTHER), CHANGE_HELD_OFF);
    CHECK_EQ_U64(test, change_held_by_channel(&facts, HELD_CHANNEL), CHANGE_HELD_NOT);
    CHECK_EQ_U64(test, change_held_by_channel(&nothing, HELD_OTHER), CHANGE_HELD_NOT);
}

static void t_a_disabled_channel_comes_first(ctest_t *test) {
    const change_held_facts no_alerts = {.follow = &held_follow, .channels = held_channels, .now_utc = HELD_NOW};
    held_open(PUB_FOLLOW_STATUS_PENDING, 0);
    held_channels[HELD_CHANNEL - 1].enabled = 0;
    CHECK_EQ_U64(test, held_now(HELD_NOW, EDITORIAL_FOLLOW_OP_DELETE), CHANGE_HELD_DISABLED);
    posting_alerts_note_switch(&held_alerts, HELD_CHANNEL, false);
    posting_stops_pause(&held_alerts.stops, HELD_CHANNEL, (int64_t)HELD_NOW * 1000000, 30);
    CHECK_EQ_U64(test, held_now(HELD_NOW, EDITORIAL_FOLLOW_OP_DELETE), CHANGE_HELD_DISABLED);
    CHECK_EQ_U64(test, change_held_by_channel(&no_alerts, HELD_CHANNEL), CHANGE_HELD_DISABLED);
    CHECK_EQ_U64(test, change_held_by_channel(&no_alerts, HELD_OTHER), CHANGE_HELD_NOT);
    held_channels[HELD_CHANNEL - 1].enabled = 1;
    CHECK_EQ_U64(test, held_now(HELD_NOW, EDITORIAL_FOLLOW_OP_DELETE), CHANGE_HELD_OFF);
}

static void t_a_store_without_a_key_holds_what_waits_to_leave(ctest_t *test) {
    const change_held_facts facts = {.alerts = &held_alerts, .follow = &held_follow, .channels = held_channels, .now_utc = HELD_NOW};
    held_open(PUB_FOLLOW_STATUS_PENDING, 0);
    CHECK_EQ_U64(test, change_held_by_key(&facts, HELD_CHANNEL), CHANGE_HELD_NOT);
    posting_stops_key_all(&held_alerts.stops, POSTING_STOPS_KEY_LOCKED);
    CHECK_EQ_U64(test, change_held_by_key(&facts, HELD_CHANNEL), CHANGE_HELD_KEY_LOCKED);
    CHECK_EQ_U64(test, change_held_by_key(&facts, HELD_OTHER), CHANGE_HELD_OFF);
    CHECK_EQ_U64(test, change_held_by_channel(&facts, HELD_CHANNEL), CHANGE_HELD_NOT);
    posting_stops_key_store_open(&held_alerts.stops);
    CHECK_EQ_U64(test, change_held_by_key(&facts, HELD_CHANNEL), CHANGE_HELD_NOT);
    posting_stops_key_missed(&held_alerts.stops, HELD_CHANNEL);
    CHECK_EQ_U64(test, change_held_by_key(&facts, HELD_CHANNEL), CHANGE_HELD_KEY_AWAY);
}

static void t_every_cause_has_words(ctest_t *test) {
    CHECK_EQ_STR(test, change_held_words(CHANGE_HELD_NOT), "");
    CHECK_EQ_STR(test, change_held_words(CHANGE_HELD_OFF), "the channel is switched off");
    CHECK_EQ_STR(test, change_held_words(CHANGE_HELD_STOPPED), "the channel is stopped");
    CHECK_EQ_STR(test, change_held_words(CHANGE_HELD_PAUSED), "the channel asked for a pause");
    CHECK_EQ_STR(test, change_held_words(CHANGE_HELD_DISABLED), "the channel is disabled");
    CHECK_EQ_STR(test, change_held_words(CHANGE_HELD_QUEUED), "the bot takes no call for this channel now");
    CHECK_EQ_STR(test, change_held_words(CHANGE_HELD_KEY_LOCKED), "the key store is locked");
    CHECK_EQ_STR(test, change_held_words(CHANGE_HELD_KEY_AWAY), "the key store gives no answer");
}

CTEST_SUITE("change_held", {"a_waiting_deletion_is_held_by_the_channel", t_a_waiting_deletion_is_held_by_the_channel},
            {"a_pause_holds_until_it_is_over", t_a_pause_holds_until_it_is_over},
            {"a_call_on_its_way_is_not_held", t_a_call_on_its_way_is_not_held},
            {"only_the_own_channel_counts", t_only_the_own_channel_counts},
            {"a_disabled_channel_comes_first", t_a_disabled_channel_comes_first},
            {"a_store_without_a_key_holds_what_waits_to_leave", t_a_store_without_a_key_holds_what_waits_to_leave},
            {"every_cause_has_words", t_every_cause_has_words})
