#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_setup/tests/chan_setup_audit_kit.h"
#include "systems/posting/shared/posting_halt/posting_halt.h"

static chan_setup_bench chan_setup_audit_status_bench;

static void chan_setup_audit_status_fill_fail(uint8_t channel) {
    chan_sync_channel *sync = &chan_setup_bench_sync()->channels[channel - 1u];
    sync->last_fail_set = 1u;
    sync->last_fail_utc = 1800000100;
    sync->last_fail_result = 5u;
    sync->last_fail_outcome = 1u;
    sync->last_fail_status = 422u;
}

static void chan_setup_audit_status_fill_channel(uint8_t channel) {
    chan_sync_book *book = chan_setup_bench_sync();
    posting_content_state *content = chan_setup_bench_content();
    chan_sync_channel *sync = &book->channels[channel - 1u];
    posting_content_channel *slot = &content->channels[channel - 1u];
    slot->has_desc = 1u;
    slot->has_set = 1u;
    slot->mode = 1u;
    slot->enabled = 1u;
    slot->desc.channel = channel;
    slot->desc.mode = 1u;
    slot->desc.service = 1u;
    slot->desc.enabled = 1u;
    sync->channel = channel;
    sync->has_desc = 1u;
    sync->mode = 1u;
    sync->service = 1u;
    sync->enabled = 1u;
    sync->switch_on = 1u;
    sync->halted = 1u;
    sync->halt_reason = 1u;
    sync->last_ok_set = 1u;
    sync->last_ok_utc = 1800000000;
    sync->last_ok_remote_bytes = 128u;
    memset(sync->last_ok_remote_id, 'Q', 128u);
    chan_setup_audit_status_fill_fail(channel);
}

static void chan_setup_audit_status_fill_all(void) {
    uint8_t channel;
    for (channel = 1u; channel <= 16u; channel++) {
        chan_setup_audit_status_fill_channel(channel);
    }
}

static void t_chan_setup_audit_status_reply_fits_8192_with_16_channels_and_128_byte_ids(ctest_t *test) {
    size_t index;
    uint32_t q_count = 0u;
    chan_setup_audit_open(test, &chan_setup_audit_status_bench);
    chan_setup_audit_status_fill_all();
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_status_bench, 3u, "{}"), EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_status_bench, 6u);
    CHECK(test, chan_setup_audit_status_bench.reply_len < 8192u);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text, "ch=16 ") != NULL);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text, "fail_status=422") != NULL);
    for (index = 0u; index < chan_setup_audit_status_bench.reply_len; index++) {
        if (chan_setup_audit_status_bench.reply_text[index] == 'Q') q_count += 1u;
    }
    CHECK_EQ_U64(test, q_count, 2048u);
}

static void t_chan_setup_audit_status_out_of_range_words_use_safe_defaults(ctest_t *test) {
    chan_sync_channel *sync;
    chan_setup_audit_open(test, &chan_setup_audit_status_bench);
    chan_setup_audit_status_fill_channel(1u);
    sync = &chan_setup_bench_sync()->channels[0];
    sync->mode = 200u;
    sync->halt_reason = 200u;
    sync->last_fail_result = 200u;
    sync->last_fail_outcome = 200u;
    sync->last_fail_status = 600u;
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_status_bench, 3u, "{\"channel\":1}"),
                 EVTEST_OK);
    chan_setup_audit_expect_allowed(test, &chan_setup_audit_status_bench, 6u);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text, "mode=none") != NULL);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text, "why=none") != NULL);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text, "fail_class=none") != NULL);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text, "fail_reason=ok") != NULL);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text, "fail_status=0") != NULL);
}

static void t_chan_setup_audit_status_names_a_post_that_never_left(ctest_t *test) {
    chan_sync_channel *sync;
    chan_setup_audit_open(test, &chan_setup_audit_status_bench);
    chan_setup_audit_status_fill_channel(1u);
    sync = &chan_setup_bench_sync()->channels[0];
    sync->last_fail_result = CHANNELS_RESULT_CONTENT_REFUSED;
    sync->last_fail_outcome = 0u;
    sync->last_fail_status = 0u;
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_status_bench, 3u, "{\"channel\":1}"), EVTEST_OK);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text,
                       "fail_class=content_refused fail_reason=never_sent fail_status=0") != NULL);
}

static void t_chan_setup_audit_status_without_a_channel_says_what_to_do(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_status_bench);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_status_bench, 3u, "{}"), EVTEST_OK);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text, "No channel is set up yet.") != NULL);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text, "posting_channel_set") != NULL);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_status_bench, 0u, "{}"), EVTEST_OK);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text, "No channel is set up yet.") != NULL);
}

static void t_chan_setup_audit_status_with_a_channel_has_no_such_line(ctest_t *test) {
    chan_setup_audit_open(test, &chan_setup_audit_status_bench);
    chan_setup_audit_status_fill_channel(1u);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_status_bench, 3u, "{}"), EVTEST_OK);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text, "ch=1") != NULL);
    CHECK(test, strstr(chan_setup_audit_status_bench.reply_text, "set up yet") == NULL);
}

static void chan_setup_audit_status_stop_all(uint8_t reason) {
    chan_sync_book *book = chan_setup_bench_sync();
    for (uint8_t channel = 1u; channel <= 16u; channel++) {
        book->channels[channel - 1u].halt_reason = reason;
        book->items[channel - 1u] = (chan_sync_item){.channel = channel, .phase = CHAN_PHASE_DUE, .operation = CHANNELS_OP_SEND};
        memset(book->items[channel - 1u].pub_id, channel, sizeof book->items[channel - 1u].pub_id);
    }
}

static void t_chan_setup_audit_status_of_16_channels_that_lost_the_key_store_is_whole(ctest_t *test) {
    static const char stopped[] = " held=1 (waiting, the channel is stopped: the key store does not let Simple read a key it needs)"
                                  " do=give Simple the right to read its keys in the key store; then the channel goes on by itself"
                                  " no default destination: set it with route_ids_set, route_id 0\n";
    uint32_t found = 0u;
    chan_setup_audit_open(test, &chan_setup_audit_status_bench);
    chan_setup_audit_status_fill_all();
    chan_setup_audit_status_stop_all(POSTING_HALT_NO_RIGHT_TO_KEY);
    CHECK_EQ_I64(test, chan_setup_audit_ask_owner(&chan_setup_audit_status_bench, 3u, "{}"), EVTEST_OK);
    for (const char *place = strstr(chan_setup_audit_status_bench.reply_text, stopped); place != NULL; place = strstr(place + 1, stopped)) found += 1u;
    CHECK_EQ_U64(test, found, 16u);
}

CTEST_SUITE("chan_setup_audit_status_reply",
            {"status_without_a_channel_says_what_to_do", t_chan_setup_audit_status_without_a_channel_says_what_to_do},
            {"status_with_a_channel_has_no_such_line", t_chan_setup_audit_status_with_a_channel_has_no_such_line},
            {"names_a_post_that_never_left", t_chan_setup_audit_status_names_a_post_that_never_left},
            {"status_reply_fits_8192_with_16_channels_and_128_byte_ids",
             t_chan_setup_audit_status_reply_fits_8192_with_16_channels_and_128_byte_ids},
            {"status_out_of_range_words_use_safe_defaults",
             t_chan_setup_audit_status_out_of_range_words_use_safe_defaults},
            {"status_of_16_channels_that_lost_the_key_store_is_whole",
             t_chan_setup_audit_status_of_16_channels_that_lost_the_key_store_is_whole})
