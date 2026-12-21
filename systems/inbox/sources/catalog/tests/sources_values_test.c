#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

static void t_poll_started_and_ended_bounds(ctest_t *test) {
    sources_poll_started started = {.offset = 0, .call = 1, .limit = 20, .timeout_s = 0};
    sources_poll_ended ended = {.next_offset = 10, .call = 1, .retry_after_s = 3600, .http_status = 429, .outcome = 7};
    unsigned char buffer[SOURCES_POLL_ENDED_BYTES];
    memcpy(buffer, &started, sizeof started);
    CHECK_EQ_I64(test, evcat_values(&sources_poll_started_entry, buffer, sizeof started), EVCAT_VALID);
    started.limit = 65;
    memcpy(buffer, &started, sizeof started);
    CHECK_EQ_I64(test, evcat_values(&sources_poll_started_entry, buffer, sizeof started), EVCAT_OUT_OF_RANGE);
    started.limit = 20;
    started.offset = -1;
    memcpy(buffer, &started, sizeof started);
    CHECK_EQ_I64(test, evcat_values(&sources_poll_started_entry, buffer, sizeof started), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &ended, sizeof ended);
    CHECK_EQ_I64(test, evcat_values(&sources_poll_ended_entry, buffer, sizeof ended), EVCAT_VALID);
    ended.http_status = 600;
    memcpy(buffer, &ended, sizeof ended);
    CHECK_EQ_I64(test, evcat_values(&sources_poll_ended_entry, buffer, sizeof ended), EVCAT_OUT_OF_RANGE);
}

static void t_settings_and_stopped_bounds(ctest_t *test) {
    sources_settings_set settings = {.period_s = 60, .timeout_s = 0, .limit = 20, .channel = 1};
    sources_stopped stopped = {.call = 2, .http_status = 409, .reason = 1, .channel = 1};
    unsigned char buffer[SOURCES_SETTINGS_SET_BYTES];
    memcpy(buffer, &settings, sizeof settings);
    CHECK_EQ_I64(test, evcat_values(&sources_settings_set_entry, buffer, sizeof settings), EVCAT_VALID);
    settings.period_s = 9;
    memcpy(buffer, &settings, sizeof settings);
    CHECK_EQ_I64(test, evcat_values(&sources_settings_set_entry, buffer, sizeof settings), EVCAT_OUT_OF_RANGE);
    settings.period_s = 60;
    settings.limit = 0;
    memcpy(buffer, &settings, sizeof settings);
    CHECK_EQ_I64(test, evcat_values(&sources_settings_set_entry, buffer, sizeof settings), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &stopped, sizeof stopped);
    CHECK_EQ_I64(test, evcat_values(&sources_stopped_entry, buffer, sizeof stopped), EVCAT_VALID);
    stopped.reason = 3;
    memcpy(buffer, &stopped, sizeof stopped);
    CHECK_EQ_I64(test, evcat_values(&sources_stopped_entry, buffer, sizeof stopped), EVCAT_OUT_OF_RANGE);
}

static void t_chat_rejected_and_span_bounds(ctest_t *test) {
    sources_chat_change chat = {.channel = 1};
    sources_rejected rejected = {.reason = 6, .channel = 1};
    sources_text_span span = {.in_blob = 1, .channel = 1, .text_bytes = 1048576};
    unsigned char buffer[SOURCES_TEXT_SPAN_BYTES];
    memcpy(buffer, &chat, sizeof chat);
    CHECK_EQ_I64(test, evcat_values(&sources_chat_added_entry, buffer, sizeof chat), EVCAT_VALID);
    chat.reserved[0] = 1;
    memcpy(buffer, &chat, sizeof chat);
    CHECK_EQ_I64(test, evcat_layout(&sources_chat_added_entry, buffer, sizeof chat), EVCAT_NOT_ZERO);
    memcpy(buffer, &rejected, sizeof rejected);
    CHECK_EQ_I64(test, evcat_values(&sources_rejected_entry, buffer, sizeof rejected), EVCAT_VALID);
    rejected.reason = 7;
    memcpy(buffer, &rejected, sizeof rejected);
    CHECK_EQ_I64(test, evcat_values(&sources_rejected_entry, buffer, sizeof rejected), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &span, sizeof span);
    CHECK_EQ_I64(test, evcat_values(&sources_text_span_entry, buffer, sizeof span), EVCAT_VALID);
    span.in_blob = 2;
    memcpy(buffer, &span, sizeof span);
    CHECK_EQ_I64(test, evcat_values(&sources_text_span_entry, buffer, sizeof span), EVCAT_OUT_OF_RANGE);
}

static void t_message_ready_bounds(ctest_t *test) {
    sources_message_ready ready;
    unsigned char buffer[SOURCES_MESSAGE_READY_BYTES];
    memset(&ready, 0, sizeof ready);
    ready.channel = 1;
    ready.text_bytes = 1048576;
    memcpy(buffer, &ready, sizeof ready);
    CHECK_EQ_I64(test, evcat_values(&sources_message_ready_entry, buffer, sizeof ready), EVCAT_VALID);
    ready.channel = 17;
    memcpy(buffer, &ready, sizeof ready);
    CHECK_EQ_I64(test, evcat_values(&sources_message_ready_entry, buffer, sizeof ready), EVCAT_OUT_OF_RANGE);
    ready.channel = 1;
    ready.text_bytes = 1048577;
    memcpy(buffer, &ready, sizeof ready);
    CHECK_EQ_I64(test, evcat_values(&sources_message_ready_entry, buffer, sizeof ready), EVCAT_OUT_OF_RANGE);
}

static void t_review_seen_and_summary_bounds(ctest_t *test) {
    sources_review_seen seen = {.created_utc = 1, .updated_utc = 2, .stars = 5, .has_reply = 1, .channel = 2};
    sources_reviews_summary sum = {.call = 1, .total_count = 10, .average_milli = 4600,
                                     .has_rating = 1, .has_total = 1, .channel = 2};
    unsigned char buffer[SOURCES_REVIEW_SEEN_BYTES];
    memcpy(buffer, &seen, sizeof seen);
    CHECK_EQ_I64(test, evcat_values(&sources_review_seen_entry, buffer, sizeof seen), EVCAT_VALID);
    seen.stars = 6;
    memcpy(buffer, &seen, sizeof seen);
    CHECK_EQ_I64(test, evcat_values(&sources_review_seen_entry, buffer, sizeof seen), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &sum, sizeof sum);
    CHECK_EQ_I64(test, evcat_values(&sources_reviews_summary_entry, buffer, sizeof sum), EVCAT_VALID);
    sum.average_milli = 5001;
    memcpy(buffer, &sum, sizeof sum);
    CHECK_EQ_I64(test, evcat_values(&sources_reviews_summary_entry, buffer, sizeof sum), EVCAT_OUT_OF_RANGE);
}

static void t_review_control_entries_bounds(ctest_t *test) {
    sources_reviews_stopped stopped = {.call = 1, .http_status = 404, .reason = 4, .channel = 2};
    sources_reviews_settings cfg = {.period_s = 3600, .cold_start_days = 7, .channel = 2};
    sources_reviews_page page = {.page_index = 2, .channel = 2, .token_bytes = 0};
    sources_reviews_mark mark = {.mark_utc = 100, .mark_nanos = 999999999, .call = 1, .channel = 2};
    unsigned char buffer[SOURCES_REVIEWS_PAGE_BYTES];
    memcpy(buffer, &stopped, sizeof stopped);
    CHECK_EQ_I64(test, evcat_values(&sources_reviews_stopped_entry, buffer, sizeof stopped), EVCAT_VALID);
    stopped.reason = 5;
    memcpy(buffer, &stopped, sizeof stopped);
    CHECK_EQ_I64(test, evcat_values(&sources_reviews_stopped_entry, buffer, sizeof stopped), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &cfg, sizeof cfg);
    CHECK_EQ_I64(test, evcat_values(&sources_reviews_settings_entry, buffer, sizeof cfg), EVCAT_VALID);
    cfg.cold_start_days = 91;
    memcpy(buffer, &cfg, sizeof cfg);
    CHECK_EQ_I64(test, evcat_values(&sources_reviews_settings_entry, buffer, sizeof cfg), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &page, sizeof page);
    CHECK_EQ_I64(test, evcat_values(&sources_reviews_page_entry, buffer, sizeof page), EVCAT_VALID);
    memcpy(buffer, &mark, sizeof mark);
    CHECK_EQ_I64(test, evcat_values(&sources_reviews_mark_entry, buffer, sizeof mark), EVCAT_VALID);
}

static void t_reviews_target_bounds(ctest_t *test) {
    sources_reviews_target target = {.account_bytes = 6, .location_bytes = 6};
    unsigned char buffer[SOURCES_REVIEWS_TARGET_BYTES];
    memcpy(target.account, "100001", 6);
    memcpy(target.location, "200002", 6);
    memcpy(buffer, &target, sizeof target);
    CHECK_EQ_I64(test, evcat_values(&sources_reviews_target_entry, buffer, sizeof target), EVCAT_VALID);
    target.account_bytes = 33;
    memcpy(buffer, &target, sizeof target);
    CHECK_EQ_I64(test, evcat_values(&sources_reviews_target_entry, buffer, sizeof target), EVCAT_OUT_OF_RANGE);
    target.account_bytes = 0;
    memcpy(buffer, &target, sizeof target);
    CHECK_EQ_I64(test, evcat_values(&sources_reviews_target_entry, buffer, sizeof target), EVCAT_OUT_OF_RANGE);
}

static void t_hook_received_and_settings_bounds(ctest_t *test) {
    sources_hook_received received = {.arrived_utc = 100, .byte_count = 1048576, .product = 1};
    sources_hook_settings cfg = {.dm_window_s = 86400, .comment_window_s = 604800, .account_count = 0};
    unsigned char buffer[SOURCES_HOOK_RECEIVED_BYTES];
    memcpy(buffer, &received, sizeof received);
    CHECK_EQ_I64(test, evcat_values(&sources_hook_received_entry, buffer, sizeof received), EVCAT_VALID);
    received.product = 3;
    memcpy(buffer, &received, sizeof received);
    CHECK_EQ_I64(test, evcat_values(&sources_hook_received_entry, buffer, sizeof received), EVCAT_OUT_OF_RANGE);
    received.product = 1;
    received.byte_count = 1048577;
    memcpy(buffer, &received, sizeof received);
    CHECK_EQ_I64(test, evcat_values(&sources_hook_received_entry, buffer, sizeof received), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &cfg, sizeof cfg);
    CHECK_EQ_I64(test, evcat_values(&sources_hook_settings_entry, buffer, sizeof cfg), EVCAT_VALID);
    cfg.account_count = 9;
    memcpy(buffer, &cfg, sizeof cfg);
    CHECK_EQ_I64(test, evcat_values(&sources_hook_settings_entry, buffer, sizeof cfg), EVCAT_OUT_OF_RANGE);
}

static void t_hook_seen_and_ended_bounds(ctest_t *test) {
    sources_hook_seen seen = {.item_utc = 100, .window_closes_utc = 86500, .channel = 3, .no_text = 1, .edited = 1};
    sources_hook_ended ended = {.accepted = 1, .product = 2};
    unsigned char buffer[SOURCES_HOOK_SEEN_BYTES];
    memcpy(buffer, &seen, sizeof seen);
    CHECK_EQ_I64(test, evcat_values(&sources_hook_seen_entry, buffer, sizeof seen), EVCAT_VALID);
    seen.no_text = 2;
    memcpy(buffer, &seen, sizeof seen);
    CHECK_EQ_I64(test, evcat_values(&sources_hook_seen_entry, buffer, sizeof seen), EVCAT_OUT_OF_RANGE);
    seen.no_text = 0;
    seen.edited = 2;
    memcpy(buffer, &seen, sizeof seen);
    CHECK_EQ_I64(test, evcat_values(&sources_hook_seen_entry, buffer, sizeof seen), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &ended, sizeof ended);
    CHECK_EQ_I64(test, evcat_values(&sources_hook_ended_entry, buffer, sizeof ended), EVCAT_VALID);
    ended.product = 0;
    memcpy(buffer, &ended, sizeof ended);
    CHECK_EQ_I64(test, evcat_values(&sources_hook_ended_entry, buffer, sizeof ended), EVCAT_OUT_OF_RANGE);
}

static void t_submit_settings_and_seen_bounds(ctest_t *test) {
    sources_submit_settings cfg = {.rate_per_hour = 120, .max_text_bytes = 1048576,
                                   .worker_count = 4, .site_count = 0};
    sources_submit_seen seen = {.submitted_utc = 100, .message_utc = 90};
    unsigned char buffer[SOURCES_SUBMIT_SETTINGS_BYTES];
    memcpy(buffer, &cfg, sizeof cfg);
    CHECK_EQ_I64(test, evcat_values(&sources_submit_settings_entry, buffer, sizeof cfg), EVCAT_VALID);
    cfg.rate_per_hour = 257;
    memcpy(buffer, &cfg, sizeof cfg);
    CHECK_EQ_I64(test, evcat_values(&sources_submit_settings_entry, buffer, sizeof cfg), EVCAT_OUT_OF_RANGE);
    cfg.rate_per_hour = 120;
    cfg.worker_count = 5;
    memcpy(buffer, &cfg, sizeof cfg);
    CHECK_EQ_I64(test, evcat_values(&sources_submit_settings_entry, buffer, sizeof cfg), EVCAT_OUT_OF_RANGE);
    cfg.worker_count = 4;
    cfg.site_count = 17;
    memcpy(buffer, &cfg, sizeof cfg);
    CHECK_EQ_I64(test, evcat_values(&sources_submit_settings_entry, buffer, sizeof cfg), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &seen, sizeof seen);
    CHECK_EQ_I64(test, evcat_values(&sources_submit_seen_entry, buffer, sizeof seen), EVCAT_VALID);
    seen.submitted_utc = -1;
    memcpy(buffer, &seen, sizeof seen);
    CHECK_EQ_I64(test, evcat_values(&sources_submit_seen_entry, buffer, sizeof seen), EVCAT_OUT_OF_RANGE);
}

static void t_submit_refused_and_answered_bounds(ctest_t *test) {
    sources_submit_refused ref = {.reason = 11, .tool = 1};
    sources_submit_answered ans = {
        .call = {.ticket = {.caller = 2}, .address = {.system = 8, .slot = 2}},
        .outcome = 1, .reason = 11, .text_bytes = 6};
    unsigned char buffer[SOURCES_SUBMIT_ANSWERED_BYTES];
    memcpy(buffer, &ref, sizeof ref);
    CHECK_EQ_I64(test, evcat_values(&sources_submit_refused_entry, buffer, sizeof ref), EVCAT_VALID);
    ref.reason = 12;
    memcpy(buffer, &ref, sizeof ref);
    CHECK_EQ_I64(test, evcat_values(&sources_submit_refused_entry, buffer, sizeof ref), EVCAT_OUT_OF_RANGE);
    ref.reason = 1;
    ref.tool = 2;
    memcpy(buffer, &ref, sizeof ref);
    CHECK_EQ_I64(test, evcat_values(&sources_submit_refused_entry, buffer, sizeof ref), EVCAT_OUT_OF_RANGE);
    memcpy(buffer, &ans, sizeof ans);
    CHECK_EQ_I64(test, evcat_values(&sources_submit_answered_entry, buffer, sizeof ans), EVCAT_VALID);
    ans.outcome = 7;
    memcpy(buffer, &ans, sizeof ans);
    CHECK_EQ_I64(test, evcat_values(&sources_submit_answered_entry, buffer, sizeof ans), EVCAT_OUT_OF_RANGE);
}

static void t_message_window_bounds(ctest_t *test) {
    sources_message_window item;
    unsigned char buffer[SOURCES_MESSAGE_WINDOW_BYTES];
    memset(&item, 0, sizeof item);
    item.window_closes_utc = 1;
    item.channel = 3;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&sources_message_window_entry, buffer, sizeof buffer), EVCAT_VALID);
    item.window_closes_utc = 0;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&sources_message_window_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
    item.window_closes_utc = 100;
    item.channel = 0;
    memcpy(buffer, &item, sizeof item);
    CHECK_EQ_I64(test, evcat_values(&sources_message_window_entry, buffer, sizeof buffer), EVCAT_OUT_OF_RANGE);
}

static void t_send_wanted_page_bounds(ctest_t *test) {
    sources_send_wanted_page page = {.send_seq = 1, .window_closes_utc = 0, .revision = 1,
                                     .text_bytes = 10, .recipient_blob_bytes = 10, .approved_by = 1,
                                     .channel = 3};
    unsigned char buffer[SOURCES_SEND_WANTED_PAGE_BYTES];
    memset(&page.reply_id, 1, 16);
    memset(&page.thread_id, 2, 16);
    memset(page.recipient_blob_hash, 3, SOURCES_HASH_BYTES);
    memset(page.text_hash, 4, SOURCES_HASH_BYTES);
    memset(page.recipient_mark_hash, 5, SOURCES_HASH_BYTES);
    memcpy(buffer, &page, sizeof page);
    CHECK_EQ_I64(test, evcat_values(&sources_send_wanted_page_entry, buffer, sizeof page), EVCAT_VALID);
    page.window_closes_utc = -1;
    memcpy(buffer, &page, sizeof page);
    CHECK_EQ_I64(test, evcat_values(&sources_send_wanted_page_entry, buffer, sizeof page), EVCAT_OUT_OF_RANGE);
}

CTEST_SUITE("sources_values",
            {"poll_started_and_ended_bounds", t_poll_started_and_ended_bounds},
            {"settings_and_stopped_bounds", t_settings_and_stopped_bounds},
            {"chat_rejected_and_span_bounds", t_chat_rejected_and_span_bounds},
            {"message_ready_bounds", t_message_ready_bounds},
            {"review_seen_and_summary_bounds", t_review_seen_and_summary_bounds},
            {"review_control_entries_bounds", t_review_control_entries_bounds},
            {"reviews_target_bounds", t_reviews_target_bounds},
            {"hook_received_and_settings_bounds", t_hook_received_and_settings_bounds},
            {"hook_seen_and_ended_bounds", t_hook_seen_and_ended_bounds},
            {"submit_settings_and_seen_bounds", t_submit_settings_and_seen_bounds},
            {"submit_refused_and_answered_bounds", t_submit_refused_and_answered_bounds},
            {"message_window_bounds", t_message_window_bounds},
            {"send_wanted_page_bounds", t_send_wanted_page_bounds})
