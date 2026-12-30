#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

static void run_one_outcome(ctest_t *test, uint32_t pub_num, uint8_t outcome, uint16_t status) {
    outcall_want want;
    outcall_done done;
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    CHECK(test, bench_queue_pub(pub_num, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    done = bench_make_done(want.call, 1, 1, outcome);
    done.http_status = status;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static void t_selectors_report_last_success_and_last_failure(ctest_t *test) {
    int64_t ok_time = 0;
    chan_sync_failure fail;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1, 1, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_set_switch(1, 1));
    CHECK(test, !chan_sync_last_success(chan_sync_bench_book(), 1, &ok_time));
    CHECK(test, !chan_sync_last_failure(chan_sync_bench_book(), 1, &fail));
    run_one_outcome(test, 1, OUTCALL_OUTCOME_OK, 200);
    CHECK(test, chan_sync_last_success(chan_sync_bench_book(), 1, &ok_time));
    CHECK_EQ_I64(test, ok_time, BENCH_BASE_TIME_S + 1);
    run_one_outcome(test, 2, OUTCALL_OUTCOME_REFUSED, 422);
    CHECK(test, chan_sync_last_failure(chan_sync_bench_book(), 1, &fail));
    CHECK_EQ_U64(test, fail.http_status, 422);
    CHECK_EQ_U64(test, fail.result, 5);
    CHECK_EQ_U64(test, fail.outcall_outcome, 1);
    CHECK_EQ_U64(test, fail.streak, 1);
}

static void t_waiting_selector_reports_disabled_and_switch_off(ctest_t *test) {
    chan_sync_waiting_info wait;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_queue_pub(1, 2, EDITORIAL_MODE_API));
    wait = chan_sync_waiting(chan_sync_bench_book(), 2);
    CHECK_EQ_U64(test, wait.total, 1);
    CHECK_EQ_I64(test, wait.reason, CHAN_WAIT_NO_DESC);
    CHECK(test, bench_add_channel(2, 2, EDITORIAL_CLASS_RECORD_ONLY, 0));
    wait = chan_sync_waiting(chan_sync_bench_book(), 2);
    CHECK_EQ_U64(test, wait.switch_off, 1);
    CHECK_EQ_I64(test, wait.reason, CHAN_WAIT_SWITCH_OFF);
    CHECK(test, bench_set_channel_enabled(2, 0));
    wait = chan_sync_waiting(chan_sync_bench_book(), 2);
    CHECK_EQ_U64(test, wait.disabled, 1);
    CHECK_EQ_I64(test, wait.reason, CHAN_WAIT_DISABLED);
}

static void t_queue_takes_48_posts_and_counts_the_rest(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1, 1, EDITORIAL_CLASS_RECORD_ONLY, 0));
    for (uint32_t num = 1; num <= 48; num++) {
        CHECK(test, bench_queue_pub(num, 1, EDITORIAL_MODE_API));
    }
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 48);
    CHECK_EQ_U64(test, chan_sync_bench_book()->dropped, 0);
    CHECK(test, bench_queue_pub(65, 1, EDITORIAL_MODE_API));
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 48);
    CHECK_EQ_U64(test, chan_sync_bench_book()->dropped, 1);
}

static void t_backoff_schedule_pinned_by_literal_values(ctest_t *test) {
    CHECK_EQ_U64(test, chan_sync_backoff_s(60, 900, 0), 60);
    CHECK_EQ_U64(test, chan_sync_backoff_s(60, 900, 1), 120);
    CHECK_EQ_U64(test, chan_sync_backoff_s(60, 900, 2), 240);
    CHECK_EQ_U64(test, chan_sync_backoff_s(60, 900, 3), 480);
    CHECK_EQ_U64(test, chan_sync_backoff_s(60, 900, 4), 900);
    CHECK_EQ_U64(test, chan_sync_backoff_s(60, 900, 5), 900);
}

static void t_out_of_range_channel_returns_empty(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, chan_sync_channel_of(chan_sync_bench_book(), 0) == NULL);
    CHECK(test, chan_sync_channel_of(chan_sync_bench_book(), 17) == NULL);
    CHECK(test, !chan_sync_switch_is_on(chan_sync_bench_book(), 0));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 17) == NULL);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 0).total, 0);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 17).total, 0);
}

static void t_limits_and_sizes_pinned_by_literal(ctest_t *test) {
    CHECK_EQ_U64(test, CHAN_SYNC_QUEUE_CAP, 64);
    CHECK_EQ_U64(test, CHAN_SYNC_CHECKS_MAX, 5);
    CHECK_EQ_U64(test, CHAN_SYNC_RATE_MIN_S, 360);
    CHECK_EQ_U64(test, CHAN_SYNC_RATE_MAX_S, 3600);
    CHECK_EQ_U64(test, CHAN_SYNC_ALERT_STREAK, 5);
    CHECK_EQ_U64(test, CHAN_SYNC_REFRESH_FLOOR_S, 600);
    CHECK_EQ_U64(test, sizeof(chan_sync_channel), 1256);
    CHECK_EQ_U64(test, sizeof(chan_sync_item), 248);
    CHECK_EQ_U64(test, sizeof(chan_sync_book), 36656);
}


static void chan_sync_select_seed_ok(ctest_t *test) {
    outcall_want want;
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 6, .remote_id = "post99"};
    outcall_done done;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(3, 3, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_set_switch(3, 1));
    CHECK(test, bench_queue_pub(1, 3, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    done = bench_make_done(want.call, 3, 1, OUTCALL_OUTCOME_OK);
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static void t_selectors_report_last_success_remote_id(ctest_t *test) {
    const char *remote = NULL;
    chan_sync_select_seed_ok(test);
    CHECK_EQ_U64(test, chan_sync_last_success_remote(chan_sync_bench_book(), 3, &remote), 6u);
    CHECK(test, remote != NULL);
    if (remote != NULL) CHECK_EQ_MEM(test, remote, 6u, "post99", 6u);
    CHECK_EQ_U64(test, chan_sync_last_success_remote(chan_sync_bench_book(), 4, &remote), 0u);
    CHECK(test, remote == NULL);
}

static void t_token_life_is_counted_with_a_margin(ctest_t *test) {
    CHECK_EQ_U64(test, chan_sync_token_use(0u), 60);
    CHECK_EQ_U64(test, chan_sync_token_use(360u), 60);
    CHECK_EQ_U64(test, chan_sync_token_use(361u), 61);
    CHECK_EQ_U64(test, chan_sync_token_use(3599u), 3299);
    CHECK_EQ_U64(test, chan_sync_token_use(3600u), 3300);
    CHECK_EQ_U64(test, chan_sync_token_use(3920u), 3300);
    CHECK_EQ_U64(test, chan_sync_token_use(UINT32_MAX), 3300);
}

static void t_token_is_held_until_its_last_second(ctest_t *test) {
    static chan_sync_channel chan;
    memset(&chan, 0, sizeof chan);
    chan.service = 3u;
    chan.token_use_s = 100u;
    chan.refresh_time_set = 1u;
    chan.last_refresh_utc = 1000;
    CHECK(test, chan_sync_token_held(&chan, 1000) && chan_sync_token_held(&chan, 1099));
    CHECK(test, !chan_sync_token_held(&chan, 1100) && !chan_sync_token_held(&chan, 999));
    chan.token_use_s = 0;
    CHECK(test, !chan_sync_token_held(&chan, 1000));
    chan.service = 2u;
    CHECK(test, chan_sync_token_held(&chan, 1000));
}

static void t_token_is_asked_for_once_in_a_minute(ctest_t *test) {
    static chan_sync_channel chan;
    memset(&chan, 0, sizeof chan);
    chan.service = 3u;
    chan.refresh_time_set = 1u;
    chan.last_refresh_utc = 1000;
    CHECK_EQ_U64(test, chan_sync_token_wait(&chan, 1000), 60);
    CHECK_EQ_U64(test, chan_sync_token_wait(&chan, 1059), 1);
    CHECK_EQ_U64(test, chan_sync_token_wait(&chan, 1060), 0);
    CHECK_EQ_U64(test, chan_sync_token_wait(&chan, 900), 0);
    chan.refresh_time_set = 0;
    CHECK_EQ_U64(test, chan_sync_token_wait(&chan, 1000), 0);
}

static void t_only_google_fetches_its_token(ctest_t *test) {
    for (uint32_t service = 0; service <= UINT8_MAX; service++) {
        CHECK(test, chan_sync_takes_token((uint8_t)service) == (service == 3u));
    }
}

static void t_only_the_photo_network_sends_a_container(ctest_t *test) {
    for (uint32_t service = 0; service <= UINT8_MAX; service++) {
        CHECK_EQ_U64(test, chan_sync_send_step((uint8_t)service), service == 5u ? CHANNELS_STEP_CONTAINER : CHANNELS_STEP_SINGLE);
    }
}

static void t_only_an_api_channel_is_used(ctest_t *test) {
    static chan_sync_book book;
    chan_sync_channel *chan = &book.channels[0];
    memset(&book, 0, sizeof book);
    chan->has_desc = 1u;
    chan->service = 1u;
    chan->enabled = 1u;
    chan->switch_on = 1u;
    book.items[0].channel = 1u;
    book.items[0].phase = CHAN_PHASE_DUE;
    for (uint8_t mode = 1u; mode <= 3u; mode++) {
        chan->mode = mode;
        chan->halted = 0;
        CHECK(test, chan_sync_chan_usable(chan) == (mode == 1u));
        CHECK_EQ_U64(test, chan_sync_waiting(&book, 1u).ready, mode == 1u ? 1u : 0u);
        CHECK_EQ_U64(test, chan_sync_waiting(&book, 1u).disabled, mode == 1u ? 0u : 1u);
        chan->halted = 1u;
        chan->refresh_pending = 1u;
        CHECK(test, chan_sync_refresh_due(chan) == (mode == 1u));
    }
}

static void t_a_setting_that_shuts_a_channel_is_known(ctest_t *test) {
    static const chan_sync_channel before = {.has_desc = 1, .enabled = 1, .mode = EDITORIAL_MODE_API, .service = 1};
    static const chan_sync_channel fresh = {0};
    CHECK(test, !chan_sync_setting_shuts(&before, EDITORIAL_MODE_API, 1, 1));
    CHECK(test, !chan_sync_setting_shuts(&fresh, EDITORIAL_MODE_API, 1, 2));
    CHECK(test, chan_sync_setting_shuts(&before, EDITORIAL_MODE_API, 0, 1));
    CHECK(test, chan_sync_setting_shuts(&before, EDITORIAL_MODE_DESK, 1, 0));
    CHECK(test, chan_sync_setting_shuts(&before, EDITORIAL_MODE_API, 1, 2));
}

static void t_a_shut_channel_is_disabled_or_not_at_the_api(ctest_t *test) {
    static chan_sync_channel chan;
    chan.has_desc = 1;
    chan.enabled = 1;
    chan.mode = EDITORIAL_MODE_API;
    chan.service = 1;
    CHECK(test, !chan_sync_is_shut(&chan) && !chan_sync_is_shut(NULL));
    chan.enabled = 0;
    CHECK(test, chan_sync_is_shut(&chan));
    chan.enabled = 1;
    chan.mode = EDITORIAL_MODE_MANUAL;
    chan.service = 0;
    CHECK(test, chan_sync_is_shut(&chan));
    chan.has_desc = 0;
    CHECK(test, !chan_sync_is_shut(&chan));
}

static bool select_a_call_is_wanted(void) {
    outcall_want want;
    return bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want);
}

static void select_shut_a_channel_that_is_on(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1, 1, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_set_switch(1, 1));
    CHECK(test, bench_set_channel_enabled(1, 0));
    CHECK(test, !chan_sync_switch_is_on(chan_sync_bench_book(), 1));
}

static void t_a_channel_that_was_shut_comes_back_switched_off(ctest_t *test) {
    select_shut_a_channel_that_is_on(test);
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_set_channel_enabled(1, 1));
    CHECK(test, !select_a_call_is_wanted());
    CHECK(test, bench_tick(0));
    CHECK(test, !select_a_call_is_wanted());
    CHECK(test, bench_set_switch(1, 1) && bench_tick(1));
    CHECK(test, select_a_call_is_wanted());
}

CTEST_SUITE("chan_sync_select",
            {"a_setting_that_shuts_a_channel_is_known", t_a_setting_that_shuts_a_channel_is_known},
            {"a_shut_channel_is_disabled_or_not_at_the_api", t_a_shut_channel_is_disabled_or_not_at_the_api},
            {"a_channel_that_was_shut_comes_back_switched_off", t_a_channel_that_was_shut_comes_back_switched_off},
            {"only_an_api_channel_is_used", t_only_an_api_channel_is_used},
            {"only_google_fetches_its_token", t_only_google_fetches_its_token},
            {"only_the_photo_network_sends_a_container", t_only_the_photo_network_sends_a_container},
            {"token_life_is_counted_with_a_margin", t_token_life_is_counted_with_a_margin},
            {"token_is_held_until_its_last_second", t_token_is_held_until_its_last_second},
            {"token_is_asked_for_once_in_a_minute", t_token_is_asked_for_once_in_a_minute},
            {"selectors_report_last_success_and_last_failure", t_selectors_report_last_success_and_last_failure},
            {"waiting_selector_reports_disabled_and_switch_off", t_waiting_selector_reports_disabled_and_switch_off},
            {"queue_takes_48_posts_and_counts_the_rest", t_queue_takes_48_posts_and_counts_the_rest},
            {"backoff_schedule_pinned_by_literal_values", t_backoff_schedule_pinned_by_literal_values},
            {"out_of_range_channel_returns_empty", t_out_of_range_channel_returns_empty},
            {"limits_and_sizes_pinned_by_literal", t_limits_and_sizes_pinned_by_literal},
            {"selectors_report_last_success_remote_id", t_selectors_report_last_success_remote_id})
