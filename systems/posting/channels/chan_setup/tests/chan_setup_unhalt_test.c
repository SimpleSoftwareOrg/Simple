#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_audit_kit.h"

enum { UNHALT_SETUP_SHOW = 0, UNHALT_SETUP_SWITCH = 1, UNHALT_SETUP_STATUS = 3, UNHALT_SETUP_CHANNELS = 16 };

static const char unhalt_setup_on[] = "{\"channel\":1,\"enabled\":true,\"old_publisher_stopped\":true}";
static const char *const unhalt_setup_whys[4] = {"none", "the key is wrong or has expired", "not configured", "repeated failure"};
static const char *const unhalt_setup_steps[4] = {"", "put the right key in place", "put the key in place", "look at the last failure"};
static chan_setup_bench unhalt_setup_bench;

static void unhalt_setup_stop(uint8_t channel, uint8_t reason) {
    chan_sync_book *book = chan_setup_bench_sync();
    chan_sync_channel *sync = &book->channels[channel - 1u];
    chan_sync_item *item = &book->items[channel - 1u];
    sync->channel = channel;
    sync->has_desc = 1u;
    sync->mode = 1u;
    sync->service = 1u;
    sync->enabled = 1u;
    sync->switch_on = 1u;
    sync->halted = 1u;
    sync->halt_reason = reason;
    item->phase = CHAN_PHASE_DUE;
    item->channel = channel;
    item->operation = CHANNELS_OP_SEND;
    memset(item->pub_id, channel, sizeof item->pub_id);
}

static void unhalt_setup_open(ctest_t *test, uint8_t reason) {
    chan_setup_audit_open(test, &unhalt_setup_bench);
    chan_setup_bench_seed_ready_channel(1u, 1u, true, true);
    unhalt_setup_stop(1u, reason);
}

static bool unhalt_setup_said(const char *before, const char *middle, const char *after) {
    char words[256];
    size_t used = strlen(before);
    memcpy(words, before, used);
    memcpy(words + used, middle, strlen(middle));
    used += strlen(middle);
    memcpy(words + used, after, strlen(after) + 1u);
    return strstr(unhalt_setup_bench.reply_text, words) != NULL;
}

static void t_unhalt_setup_on_starts_a_stopped_channel_and_says_why(ctest_t *test) {
    for (uint8_t reason = 1u; reason <= 3u; reason++) {
        unhalt_setup_open(test, reason);
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_SWITCH, unhalt_setup_on),
                     EVTEST_OK);
        CHECK_EQ_U64(test, chan_setup_bench_count(&unhalt_setup_bench, CHANNELS_SWITCH_SET), 1u);
        CHECK_EQ_U64(test, unhalt_setup_bench.reply_error, 0u);
        CHECK(test, unhalt_setup_said("Channel 1 was stopped (", unhalt_setup_whys[reason],
                                      ") and runs again now; it stops again with a new alert if the cause is "
                                      "still there."));
    }
}

static void t_unhalt_setup_plain_switch_answers_as_before(ctest_t *test) {
    static const char off[] = "{\"channel\":1,\"enabled\":false}";
    unhalt_setup_open(test, 2u);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_SWITCH, off), EVTEST_OK);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, "Updated publish switch.") != NULL);
    unhalt_setup_open(test, 0u);
    chan_setup_bench_sync()->channels[0].halted = 0u;
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_SWITCH, unhalt_setup_on), EVTEST_OK);
    CHECK_EQ_U64(test, chan_setup_bench_count(&unhalt_setup_bench, CHANNELS_SWITCH_SET), 0u);
    CHECK_EQ_U64(test, chan_setup_bench_count(&unhalt_setup_bench, CHANNELS_SWITCH_ASKED), 0u);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, "Channel 1 is on already; nothing was changed.") != NULL);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, "was stopped") == NULL);
}

static const char unhalt_setup_first[] = "Before a channel goes on, look at `alerts` first.\n";

static void t_unhalt_setup_status_names_the_step_and_the_held_posts(ctest_t *test) {
    for (uint8_t reason = 1u; reason <= 3u; reason++) {
        unhalt_setup_open(test, reason);
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{\"channel\":1}"),
                     EVTEST_OK);
        CHECK(test, strncmp(unhalt_setup_bench.reply_text, unhalt_setup_first, sizeof unhalt_setup_first - 1u) == 0);
        CHECK(test, unhalt_setup_said(" held=1 (waiting, the channel is stopped: ", unhalt_setup_whys[reason], ")"));
        CHECK(test, unhalt_setup_said(" do=", unhalt_setup_steps[reason], ", then switch the channel on again"));
        chan_setup_bench_sync()->channels[0].halted = 0u;
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{\"channel\":1}"),
                     EVTEST_OK);
        CHECK(test, strstr(unhalt_setup_bench.reply_text, " do=") == NULL);
        CHECK(test, strstr(unhalt_setup_bench.reply_text, unhalt_setup_first) == NULL);
        CHECK(test, strstr(unhalt_setup_bench.reply_text, " held=") == NULL);
    }
}

static void unhalt_setup_lacks_its_key(ctest_t *test, uint8_t switch_on, const char *words) {
    unhalt_setup_open(test, 2u);
    chan_setup_bench_sync()->store_runs = 1u;
    chan_setup_bench_sync()->keys.lacking = UINT32_MAX;
    chan_setup_bench_sync()->channels[0].switch_on = switch_on;
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{\"channel\":1}"), EVTEST_OK);
    CHECK_EQ_STR(test, strstr(unhalt_setup_bench.reply_text, words) != NULL ? words : unhalt_setup_bench.reply_text, words);
}

static void t_unhalt_setup_status_looks_at_the_switch_when_the_key_is_missing(ctest_t *test) {
    unhalt_setup_lacks_its_key(test, 1u, " do=put the key in place in the key store; then the channel goes on by itself");
    unhalt_setup_lacks_its_key(test, 0u, " do=put the key in place in the key store; the channel stays off until a person switches it on");
    CHECK(test, strstr(unhalt_setup_bench.reply_text, "by itself") == NULL);
}

static void t_unhalt_setup_status_says_or_more_when_the_queue_was_full(ctest_t *test) {
    unhalt_setup_open(test, 2u);
    chan_setup_bench_sync()->channels[0].no_room = CHAN_NO_ROOM_SEND;
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{\"channel\":1}"),
                 EVTEST_OK);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, " held=1 or more (waiting, the channel is stopped: ") != NULL);
}

static void t_unhalt_setup_status_says_what_waits_for_the_switch(ctest_t *test) {
    unhalt_setup_open(test, 0u);
    chan_setup_bench_sync()->channels[0].halted = 0u;
    chan_setup_bench_sync()->channels[0].switch_on = 0u;
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{\"channel\":1}"),
                 EVTEST_OK);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, " held=1 (waits, the channel is switched off) do=switch the channel on,"
                                                      " or withdraw the posts\n") != NULL);
    chan_setup_bench_sync()->items[0].phase = 0u;
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{\"channel\":1}"),
                 EVTEST_OK);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, unhalt_setup_first) != NULL);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, " held=") == NULL);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, "destination") == NULL);
}

static void t_unhalt_setup_status_says_disabled_before_a_stop(ctest_t *test) {
    unhalt_setup_open(test, 2u);
    chan_setup_bench_sync()->channels[0].has_desc = 1u;
    chan_setup_bench_sync()->channels[0].enabled = 0u;
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{\"channel\":1}"), EVTEST_OK);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, " held=1 (waits, the channel is disabled) do=enable the channel with channel_set, then"
                                                      " switch it on with switch_set, or withdraw the posts\n") != NULL);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, "then switch the channel on again") == NULL);
    chan_setup_bench_sync()->channels[0].enabled = 1u;
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{\"channel\":1}"), EVTEST_OK);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, " held=1 (waiting, the channel is stopped: ") != NULL);
}

static void t_unhalt_setup_says_that_no_destination_is_set(ctest_t *test) {
    static const char said[] = " no default destination: set it with route_ids_set, route_id 0\n";
    unhalt_setup_open(test, 0u);
    memset(&chan_setup_bench_content()->places.channel_route_ids[0], 0, sizeof(posting_content_route_ids));
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{\"channel\":1}"), EVTEST_OK);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, said) != NULL);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_SHOW, "{\"channel\":1}"), EVTEST_OK);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, said) != NULL);
}

static void t_unhalt_setup_status_counts_missed_posts(ctest_t *test) {
    posting_content_state *content = chan_setup_bench_content();
    unhalt_setup_open(test, 0u);
    chan_setup_bench_sync()->channels[0].halted = 0u;
    for (uint32_t slot = 0; slot < 4u; slot++) {
        content->posts[slot].used = 1u;
        content->posts[slot].missed = 1u;
        content->posts[slot].channel = slot == 3u ? 2u : 1u;
        content->posts[slot].state = slot == 2u ? EDITORIAL_POST_WITHDRAWN_STATE : EDITORIAL_POST_SCHEDULED_STATE;
    }
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{\"channel\":1}"),
                 EVTEST_OK);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, " missed=2") != NULL);
    content->posts[0].event_start_utc = 1000;
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{\"channel\":1}"),
                 EVTEST_OK);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, " missed=1") != NULL);
}

static void unhalt_setup_fill_long(uint8_t channel) {
    chan_sync_channel *sync = &chan_setup_bench_sync()->channels[channel - 1u];
    posting_content_channel *slot = &chan_setup_bench_content()->channels[channel - 1u];
    chan_setup_bench_seed_ready_channel(channel, 1u, false, false);
    slot->mode = 1u;
    sync->last_ok_set = 1u;
    sync->last_ok_utc = 1800000000;
    sync->last_ok_remote_bytes = 128u;
    memset(sync->last_ok_remote_id, 'Q', 128u);
    sync->last_fail_set = 1u;
    sync->last_fail_utc = 1800000100;
    sync->last_fail_result = 5u;
    sync->last_fail_outcome = 1u;
    sync->last_fail_status = 422u;
}

static void t_unhalt_setup_status_of_sixteen_stopped_channels_fits(ctest_t *test) {
    for (uint8_t reason = 1u; reason <= 3u; reason++) {
        unhalt_setup_open(test, reason);
        for (uint8_t channel = 1u; channel <= UNHALT_SETUP_CHANNELS; channel++) {
            unhalt_setup_stop(channel, reason);
            unhalt_setup_fill_long(channel);
        }
        CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{}"), EVTEST_OK);
        CHECK_EQ_U64(test, unhalt_setup_bench.reply_error, 0u);
        CHECK(test, unhalt_setup_bench.reply_len < 8192u);
        CHECK(test, strstr(unhalt_setup_bench.reply_text, "ch=16 ") != NULL);
        CHECK(test, strstr(strstr(unhalt_setup_bench.reply_text, "ch=16 "), "switch the channel on again") != NULL);
    }
}

static void unhalt_setup_expect_400(ctest_t *test, uint8_t service, const char *words) {
    chan_sync_channel *sync;
    unhalt_setup_open(test, 1u);
    sync = &chan_setup_bench_sync()->channels[0];
    sync->service = service;
    sync->last_fail_set = 1u;
    sync->last_fail_result = CHANNELS_RESULT_AUTH_REFUSED;
    sync->last_fail_status = 400u;
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&unhalt_setup_bench, UNHALT_SETUP_STATUS, "{\"channel\":1}"), EVTEST_OK);
    CHECK(test, strstr(unhalt_setup_bench.reply_text, words) != NULL);
}

static void t_unhalt_setup_status_of_a_refused_refresh_blames_the_key_alone(ctest_t *test) {
    unhalt_setup_expect_400(test, 1u, "stopped: the key, the channel's number or the right to post was refused)");
    unhalt_setup_expect_400(test, 3u, "stopped: the key is wrong or has expired) do=put the right key in place, then switch");
}

CTEST_SUITE("chan_setup_unhalt",
            {"status_looks_at_the_switch_when_the_key_is_missing", t_unhalt_setup_status_looks_at_the_switch_when_the_key_is_missing},
            {"status_of_a_refused_refresh_blames_the_key_alone", t_unhalt_setup_status_of_a_refused_refresh_blames_the_key_alone},
            {"on_starts_a_stopped_channel_and_says_why", t_unhalt_setup_on_starts_a_stopped_channel_and_says_why},
            {"status_says_disabled_before_a_stop", t_unhalt_setup_status_says_disabled_before_a_stop},
            {"status_says_what_waits_for_the_switch", t_unhalt_setup_status_says_what_waits_for_the_switch},
            {"says_that_no_destination_is_set", t_unhalt_setup_says_that_no_destination_is_set},
            {"status_counts_missed_posts", t_unhalt_setup_status_counts_missed_posts},
            {"plain_switch_answers_as_before", t_unhalt_setup_plain_switch_answers_as_before},
            {"status_names_the_step_and_the_held_posts", t_unhalt_setup_status_names_the_step_and_the_held_posts},
            {"status_says_or_more_when_the_queue_was_full", t_unhalt_setup_status_says_or_more_when_the_queue_was_full},
            {"status_of_sixteen_stopped_channels_fits", t_unhalt_setup_status_of_sixteen_stopped_channels_fits})
