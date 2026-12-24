#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"

static void t_entry_sizes_and_offsets_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(channels_switch_set), 8);
    CHECK_EQ_U64(test, offsetof(channels_switch_set, person), 0);
    CHECK_EQ_U64(test, offsetof(channels_switch_set, channel), 4);
    CHECK_EQ_U64(test, offsetof(channels_switch_set, enabled), 5);
    CHECK_EQ_U64(test, sizeof(channels_started), 32);
    CHECK_EQ_U64(test, offsetof(channels_started, call), 16);
    CHECK_EQ_U64(test, offsetof(channels_started, operation), 20);
    CHECK_EQ_U64(test, offsetof(channels_started, attempt), 22);
    CHECK_EQ_U64(test, offsetof(channels_started, channel), 24);
    CHECK_EQ_U64(test, offsetof(channels_started, service), 25);
    CHECK_EQ_U64(test, offsetof(channels_started, step), 26);
    CHECK_EQ_U64(test, sizeof(channels_ended), 40);
    CHECK_EQ_U64(test, offsetof(channels_ended, wait_s), 20);
    CHECK_EQ_U64(test, offsetof(channels_ended, remote_id_bytes), 30);
    CHECK_EQ_U64(test, offsetof(channels_ended, result), 33);
    CHECK_EQ_U64(test, offsetof(channels_ended, retryable), 37);
    CHECK_EQ_U64(test, sizeof(channels_check_wanted), 24);
    CHECK_EQ_U64(test, offsetof(channels_check_wanted, wait_s), 16);
    CHECK_EQ_U64(test, offsetof(channels_check_wanted, check_number), 22);
    CHECK_EQ_U64(test, sizeof(channels_check_result), 24);
    CHECK_EQ_U64(test, offsetof(channels_check_result, verdict), 21);
    CHECK_EQ_U64(test, sizeof(channels_alert), 32);
    CHECK_EQ_U64(test, offsetof(channels_alert, failure_count), 16);
    CHECK_EQ_U64(test, offsetof(channels_alert, reason), 23);
    CHECK_EQ_U64(test, offsetof(channels_alert, stopped), 24);
}

static void t_address_sizes_and_values_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(channels_address), 24);
    CHECK_EQ_U64(test, offsetof(channels_address, url_bytes), 16);
    CHECK_EQ_U64(test, offsetof(channels_address, channel), 18);
    CHECK_EQ_U64(test, offsetof(channels_address, reserved), 19);
    CHECK_EQ_U64(test, CHANNELS_ADDRESS, 8218);
    CHECK_EQ_U64(test, CHANNELS_OUTCALL_REQUEST_HEADERS, 8222);
    CHECK_EQ_U64(test, CHANNELS_OUTCALL_ANSWERED_HEADERS, 8223);
    CHECK_EQ_U64(test, CHANNELS_ADDRESS_BYTES, 24);
    CHECK_EQ_U64(test, CHANNELS_ADDRESS_MAX, 512);
    CHECK_EQ_U64(test, sizeof(channels_address_slot), 536);
    CHECK_EQ_U64(test, CHANNELS_ADDRESS_CACHE_CAP, 32);
}

static void t_watch_entry_sizes_and_offsets_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(channels_watch_config), 16);
    CHECK_EQ_U64(test, offsetof(channels_watch_config, first_delay_s), 4);
    CHECK_EQ_U64(test, offsetof(channels_watch_config, repeat_s), 8);
    CHECK_EQ_U64(test, offsetof(channels_watch_config, watch_days), 12);
    CHECK_EQ_U64(test, sizeof(channels_watch_started), 32);
    CHECK_EQ_U64(test, offsetof(channels_watch_started, call), 16);
    CHECK_EQ_U64(test, offsetof(channels_watch_started, operation), 20);
    CHECK_EQ_U64(test, sizeof(channels_confirmed), 32);
    CHECK_EQ_U64(test, offsetof(channels_confirmed, confirmed_utc), 16);
    CHECK_EQ_U64(test, offsetof(channels_confirmed, remote_id_bytes), 24);
    CHECK_EQ_U64(test, sizeof(channels_gone), 32);
    CHECK_EQ_U64(test, offsetof(channels_gone, gone_utc), 16);
    CHECK_EQ_U64(test, offsetof(channels_gone, absent_count), 26);
    CHECK_EQ_U64(test, sizeof(channels_rejected_after), 32);
    CHECK_EQ_U64(test, offsetof(channels_rejected_after, rejected_utc), 16);
    CHECK_EQ_U64(test, offsetof(channels_rejected_after, error_code), 24);
    CHECK_EQ_U64(test, sizeof(channels_watch_until_set), 32);
    CHECK_EQ_U64(test, offsetof(channels_watch_until_set, until_utc), 16);
    CHECK_EQ_U64(test, sizeof(channels_refusal_text), 32);
    CHECK_EQ_U64(test, offsetof(channels_refusal_text, go_seq), 16);
    CHECK_EQ_U64(test, offsetof(channels_refusal_text, call), 24);
    CHECK_EQ_U64(test, offsetof(channels_refusal_text, http_status), 28);
    CHECK_EQ_U64(test, offsetof(channels_refusal_text, channel), 30);
    CHECK_EQ_U64(test, offsetof(channels_refusal_text, text_bytes), 31);
}

static void t_carousel_quota_entry_sizes_and_offsets_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(channels_carousel_item_ready), 24);
    CHECK_EQ_U64(test, offsetof(channels_carousel_item_ready, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(channels_carousel_item_ready, channel), 16);
    CHECK_EQ_U64(test, offsetof(channels_carousel_item_ready, slot), 17);
    CHECK_EQ_U64(test, offsetof(channels_carousel_item_ready, container_id_bytes), 18);
    CHECK_EQ_U64(test, offsetof(channels_carousel_item_ready, total), 20);
    CHECK_EQ_U64(test, offsetof(channels_carousel_item_ready, reserved), 21);
    CHECK_EQ_U64(test, sizeof(channels_quota_read), 24);
    CHECK_EQ_U64(test, offsetof(channels_quota_read, used), 0);
    CHECK_EQ_U64(test, offsetof(channels_quota_read, total), 4);
    CHECK_EQ_U64(test, offsetof(channels_quota_read, read_utc), 8);
    CHECK_EQ_U64(test, offsetof(channels_quota_read, channel), 16);
    CHECK_EQ_U64(test, offsetof(channels_quota_read, reserved), 17);
    CHECK_EQ_U64(test, sizeof(channels_quota_failed), 16);
    CHECK_EQ_U64(test, offsetof(channels_quota_failed, channel), 0);
    CHECK_EQ_U64(test, offsetof(channels_quota_failed, result), 1);
    CHECK_EQ_U64(test, offsetof(channels_quota_failed, wait_s), 4);
    CHECK_EQ_U64(test, offsetof(channels_quota_failed, outcall_outcome), 8);
    CHECK_EQ_U64(test, offsetof(channels_quota_failed, reserved_tail), 9);
    CHECK_EQ_U64(test, CHANNELS_CAROUSEL_ITEM_READY, 8219);
    CHECK_EQ_U64(test, CHANNELS_QUOTA_READ, 8220);
    CHECK_EQ_U64(test, CHANNELS_QUOTA_FAILED, 8221);
    CHECK_EQ_U64(test, CHANNELS_CAROUSEL_ITEM_READY_BYTES, 24);
    CHECK_EQ_U64(test, CHANNELS_QUOTA_READ_BYTES, 24);
    CHECK_EQ_U64(test, CHANNELS_QUOTA_FAILED_BYTES, 16);
    CHECK_EQ_U64(test, CHANNELS_CAROUSEL_MIN, 2);
    CHECK_EQ_U64(test, CHANNELS_CAROUSEL_MAX, 4);
    CHECK_EQ_U64(test, CHANNELS_CAROUSEL_ID_MAX, 31);
}

static void t_story_refused_entry_layout_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(channels_story_refused), 24);
    CHECK_EQ_U64(test, offsetof(channels_story_refused, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(channels_story_refused, channel), 16);
    CHECK_EQ_U64(test, offsetof(channels_story_refused, reason), 17);
    CHECK_EQ_U64(test, offsetof(channels_story_refused, reserved), 18);
    CHECK_EQ_U64(test, CHANNELS_STORY_REFUSED, 8224);
    CHECK_EQ_U64(test, CHANNELS_STORY_REFUSED_BYTES, 24);
}

static void t_new_entries_check_bounds_and_tail(ctest_t *test) {
    channels_carousel_item_ready ready = {.channel = 5, .slot = 2, .container_id_bytes = 4, .total = 3};
    channels_quota_read read_event = {.used = 7, .total = 100, .read_utc = 1796032800, .channel = 5};
    channels_quota_failed failed = {.channel = 5, .result = 3, .wait_s = 360, .outcall_outcome = 7};
    unsigned char ready_buf[sizeof ready + 4];
    unsigned char raw[32];
    memcpy(ready_buf, &ready, sizeof ready);
    memcpy(ready_buf + sizeof ready, "ctr7", 4);
    CHECK_EQ_I64(test, evcat_values(&channels_carousel_item_ready_entry, ready_buf, sizeof ready_buf), EVCAT_VALID);
    ready.slot = 5;
    memcpy(ready_buf, &ready, sizeof ready);
    CHECK(test, evcat_values(&channels_carousel_item_ready_entry, ready_buf, sizeof ready_buf) != EVCAT_VALID);
    memcpy(raw, &read_event, sizeof read_event);
    CHECK_EQ_I64(test, evcat_values(&channels_quota_read_entry, raw, sizeof read_event), EVCAT_VALID);
    read_event.channel = 0;
    memcpy(raw, &read_event, sizeof read_event);
    CHECK(test, evcat_values(&channels_quota_read_entry, raw, sizeof read_event) != EVCAT_VALID);
    memcpy(raw, &failed, sizeof failed);
    CHECK_EQ_I64(test, evcat_values(&channels_quota_failed_entry, raw, sizeof failed), EVCAT_VALID);
    failed.result = 1;
    memcpy(raw, &failed, sizeof failed);
    CHECK(test, evcat_values(&channels_quota_failed_entry, raw, sizeof failed) != EVCAT_VALID);
}

static void t_story_refused_entry_bounds(ctest_t *test) {
    channels_story_refused story = {.channel = 5, .reason = 2};
    unsigned char raw[32];
    memset(story.pub_id, 1, sizeof story.pub_id);
    memcpy(raw, &story, sizeof story);
    CHECK_EQ_I64(test, evcat_values(&channels_story_refused_entry, raw, sizeof story), EVCAT_VALID);
    story.reason = 3;
    memcpy(raw, &story, sizeof story);
    CHECK(test, evcat_values(&channels_story_refused_entry, raw, sizeof story) != EVCAT_VALID);
    story.reason = 1;
    story.channel = 0;
    memcpy(raw, &story, sizeof story);
    CHECK(test, evcat_values(&channels_story_refused_entry, raw, sizeof story) != EVCAT_VALID);
}

static void t_codec_arg_and_done_arg_match_outcall(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(channels_call_arg), 56);
    CHECK_EQ_U64(test, sizeof(channels_call_arg), sizeof(((outcall_want *)0)->arg));
    CHECK_EQ_U64(test, sizeof(channels_call_arg), sizeof(((outcall_go *)0)->arg));
    CHECK_EQ_U64(test, offsetof(channels_call_arg, pub_id), 0);
    CHECK_EQ_U64(test, offsetof(channels_call_arg, revision), 16);
    CHECK_EQ_U64(test, offsetof(channels_call_arg, attempt), 20);
    CHECK_EQ_U64(test, offsetof(channels_call_arg, channel), 22);
    CHECK_EQ_U64(test, offsetof(channels_call_arg, step), 23);
    CHECK_EQ_U64(test, offsetof(channels_call_arg, ref_bytes), 24);
    CHECK_EQ_U64(test, offsetof(channels_call_arg, ref), 25);
    CHECK_EQ_U64(test, sizeof(channels_done_arg), 48);
    CHECK_EQ_U64(test, sizeof(channels_done_arg), sizeof(((outcall_result *)0)->done_arg));
    CHECK_EQ_U64(test, sizeof(channels_done_arg), sizeof(((outcall_done *)0)->done_arg));
    CHECK_EQ_U64(test, offsetof(channels_done_arg, expires_in_s), 0);
    CHECK_EQ_U64(test, offsetof(channels_done_arg, error_code), 4);
    CHECK_EQ_U64(test, offsetof(channels_done_arg, flags), 8);
    CHECK_EQ_U64(test, offsetof(channels_done_arg, check_verdict), 9);
    CHECK_EQ_U64(test, offsetof(channels_done_arg, remote_id_bytes), 10);
    CHECK_EQ_U64(test, offsetof(channels_done_arg, remote_id), 12);
}

static void t_operation_and_service_numbers_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, CHANNELS_OP_NONE, 0);
    CHECK_EQ_U64(test, CHANNELS_OP_SEND, 1);
    CHECK_EQ_U64(test, CHANNELS_OP_EDIT, 2);
    CHECK_EQ_U64(test, CHANNELS_OP_DELETE, 3);
    CHECK_EQ_U64(test, CHANNELS_OP_CHECK, 4);
    CHECK_EQ_U64(test, CHANNELS_OP_TOKEN_REFRESH, 5);
    CHECK_EQ_U64(test, CHANNELS_OP_PUBLISH_STEP, 6);
    CHECK_EQ_U64(test, channels_service_of_slot(1), 1);
    CHECK_EQ_U64(test, channels_service_of_slot(2), 2);
    CHECK_EQ_U64(test, channels_service_of_slot(3), 3);
    CHECK_EQ_U64(test, channels_service_of_slot(4), 4);
    CHECK_EQ_U64(test, channels_service_of_slot(5), 5);
    CHECK_EQ_U64(test, channels_service_of_slot(6), 0);
    CHECK_EQ_U64(test, channels_service_of_slot(7), 0);
    CHECK_EQ_U64(test, channels_service_of_slot(0), 0);
    CHECK_EQ_U64(test, channels_service_of_slot(16), 0);
}

static void t_constants_align_with_editorial_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, CHANNELS_ID_BYTES, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, CHANNELS_CHANNELS_MAX, EDITORIAL_CHANNELS_MAX);
    CHECK_EQ_U64(test, CHANNELS_SERVICES_MAX, EDITORIAL_SERVICES_MAX);
    CHECK_EQ_U64(test, CHANNELS_ATTEMPTS_MAX, EDITORIAL_ATTEMPTS_MAX);
    CHECK_EQ_U64(test, CHANNELS_CHECKS_MAX, EDITORIAL_CHECKS_MAX);
    CHECK_EQ_U64(test, CHANNELS_HTTP_STATUS_MAX, EDITORIAL_HTTP_STATUS_MAX);
    CHECK_EQ_U64(test, CHANNELS_REMOTE_ID_MAX, EDITORIAL_REMOTE_ID_MAX);
    CHECK_EQ_U64(test, CHANNELS_UNKNOWN_RESTART, EDITORIAL_UNKNOWN_RESTART);
    CHECK_EQ_U64(test, CHANNELS_UNKNOWN_LOST, EDITORIAL_UNKNOWN_LOST);
    CHECK_EQ_U64(test, CHANNELS_UNKNOWN_TIMEOUT, EDITORIAL_UNKNOWN_TIMEOUT);
    CHECK_EQ_U64(test, CHANNELS_UNKNOWN_BAD_ANSWER, EDITORIAL_UNKNOWN_BAD_ANSWER);
    CHECK_EQ_U64(test, CHANNELS_UNKNOWN_LEASE_EXPIRED, EDITORIAL_UNKNOWN_LEASE_EXPIRED);
}

static void t_enum_values_are_pinned_by_literal(ctest_t *test) {
    CHECK_EQ_U64(test, CHANNELS_STEP_SINGLE, 0);
    CHECK_EQ_U64(test, CHANNELS_STEP_CONTAINER, 1);
    CHECK_EQ_U64(test, CHANNELS_STEP_PUBLISH, 2);
    CHECK_EQ_U64(test, CHANNELS_RESULT_LIVE, 1);
    CHECK_EQ_U64(test, CHANNELS_RESULT_RETRY, 2);
    CHECK_EQ_U64(test, CHANNELS_RESULT_RATE_LIMITED, 3);
    CHECK_EQ_U64(test, CHANNELS_RESULT_QUEUE_BUSY, 4);
    CHECK_EQ_U64(test, CHANNELS_RESULT_CONTENT_REFUSED, 5);
    CHECK_EQ_U64(test, CHANNELS_RESULT_AUTH_REFUSED, 6);
    CHECK_EQ_U64(test, CHANNELS_RESULT_UNKNOWN, 7);
    CHECK_EQ_U64(test, CHANNELS_RESULT_CONTAINER_READY, 8);
    CHECK_EQ_U64(test, CHANNELS_RESULT_REFRESHED, 9);
    CHECK_EQ_U64(test, CHANNELS_CHECK_NONE, 0);
    CHECK_EQ_U64(test, CHANNELS_CHECK_PRESENT, 1);
    CHECK_EQ_U64(test, CHANNELS_CHECK_ABSENT, 2);
    CHECK_EQ_U64(test, CHANNELS_CHECK_UNSURE, 3);
    CHECK_EQ_U64(test, CHANNELS_CHECK_REJECTED_AFTER, 4);
    CHECK_EQ_U64(test, CHANNELS_ALERT_AUTH_EXPIRED, 1);
    CHECK_EQ_U64(test, CHANNELS_ALERT_NOT_CONFIGURED, 2);
    CHECK_EQ_U64(test, CHANNELS_ALERT_REPEATED_FAILURE, 3);
    CHECK_EQ_U64(test, CHANNELS_ALERT_UNKNOWN_GAVE_UP, 4);
    CHECK_EQ_U64(test, CHANNELS_ALERT_POST_GONE, 5);
    CHECK_EQ_U64(test, CHANNELS_ALERT_REJECTED_AFTER, 6);
    CHECK_EQ_U64(test, CHANNELS_DONE_FLAG_EXCHANGED, 1);
    CHECK_EQ_U64(test, CHANNELS_DONE_FLAG_NOT_SENT, 2);
    CHECK_EQ_U64(test, CHANNELS_DONE_FLAG_CAPTURED, 4);
    CHECK_EQ_U64(test, CHANNELS_DONE_FLAG_REFRESH, 8);
    CHECK_EQ_U64(test, CHANNELS_DONE_FLAG_TWO_FIT, 16);
    CHECK_EQ_U64(test, CHANNELS_DONE_FLAG_LIST_GOES_ON, 32);
    CHECK_EQ_U64(test, CHANNELS_DONE_FLAGS_ALL, 63);
    CHECK_EQ_U64(test, CHANNELS_DOUBT_TWO_FIT, 0x32);
    CHECK_EQ_U64(test, CHANNELS_DOUBT_LIST_GOES_ON, 0x2b);
}

static void t_refuse_enum_values_are_pinned_by_literal(ctest_t *test) {
    CHECK_EQ_U64(test, CHANNELS_REFUSE_NONE, 0);
    CHECK_EQ_U64(test, CHANNELS_REFUSE_UNSUPPORTED_OP, 1);
    CHECK_EQ_U64(test, CHANNELS_REFUSE_CONTENT_MISSING, 2);
    CHECK_EQ_U64(test, CHANNELS_REFUSE_OVER_LIMIT, 3);
    CHECK_EQ_U64(test, CHANNELS_REFUSE_BAD_ROUTE, 4);
    CHECK_EQ_U64(test, CHANNELS_REFUSE_STORY_NO_IMAGE, 5);
    CHECK_EQ_U64(test, CHANNELS_REFUSE_STORY_MANY_IMAGES, 6);
}

static void t_evcat_values_checks_bounds_and_reserved(ctest_t *test) {
    channels_switch_set toggle = {.person = 1, .channel = 3, .enabled = 1};
    channels_ended ended = {.channel = 3, .operation = 1, .result = 1, .remote_id_bytes = 4};
    unsigned char raw[sizeof toggle];
    unsigned char buf[sizeof ended + 4];
    memcpy(raw, &toggle, sizeof toggle);
    CHECK_EQ_I64(test, evcat_values(&channels_switch_set_entry, raw, sizeof raw), EVCAT_VALID);
    toggle.person = 0;
    memcpy(raw, &toggle, sizeof toggle);
    CHECK(test, evcat_values(&channels_switch_set_entry, raw, sizeof raw) != EVCAT_VALID);
    toggle.person = 1;
    toggle.reserved[0] = 1;
    memcpy(raw, &toggle, sizeof toggle);
    CHECK_EQ_I64(test, evcat_layout(&channels_switch_set_entry, raw, sizeof raw), EVCAT_NOT_ZERO);
    memcpy(buf, &ended, sizeof ended);
    memcpy(buf + sizeof ended, "ab12", 4);
    CHECK_EQ_I64(test, evcat_values(&channels_ended_entry, buf, sizeof buf), EVCAT_VALID);
    ended.wait_s = 3601;
    memcpy(buf, &ended, sizeof ended);
    CHECK(test, evcat_values(&channels_ended_entry, buf, sizeof buf) != EVCAT_VALID);
}

static void t_refusal_text_bounds_and_sanitize(ctest_t *test) {
    channels_refusal_text note = {.go_seq = 5, .call = 2, .http_status = 400, .channel = 1, .text_bytes = 5};
    unsigned char buf[sizeof note + 5];
    char clean[CHANNELS_REFUSAL_TEXT_MAX];
    char dirty[] = "bad\n\t\x7fok";
    uint8_t written;
    memcpy(buf, &note, sizeof note);
    memcpy(buf + sizeof note, "hello", 5);
    CHECK_EQ_I64(test, evcat_values(&channels_refusal_text_entry, buf, sizeof buf), EVCAT_VALID);
    note.text_bytes = 129;
    memcpy(buf, &note, sizeof note);
    CHECK(test, evcat_values(&channels_refusal_text_entry, buf, sizeof buf) != EVCAT_VALID);
    written = channels_sanitize_refusal(dirty, 8, clean);
    CHECK_EQ_U64(test, written, 8);
    CHECK_EQ_MEM(test, clean, 8, "bad   ok", 8);
}

static void channels_types_address_case(ctest_t *test, const char *text, bool want) {
    CHECK(test, channels_address_valid(text, strlen(text)) == want);
}

static void t_channels_types_address_validator(ctest_t *test) {
    static const char longest_prefix[] = "https://events.example/";
    static char longest[513];
    size_t prefix_len = sizeof longest_prefix - 1u;
    memcpy(longest, longest_prefix, prefix_len);
    memset(longest + prefix_len, 'a', sizeof longest - 1u - prefix_len);
    longest[512] = '\0';
    channels_types_address_case(test, "https://events.example/post/1", true);
    channels_types_address_case(test, "https://events.example/post/1?id=7", true);
    CHECK(test, channels_address_valid(longest, 512u));
    channels_types_address_case(test, "http://events.example/post/1", false);
    channels_types_address_case(test, "https://user:pass@events.example/1", false);
    channels_types_address_case(test, "https://events.example/1?access_token=abc", false);
    channels_types_address_case(test, "https://events.example/1?api_key=abc", false);
    channels_types_address_case(test, "https://events.example/1?session=abc", false);
    channels_types_address_case(test, "https://events.example/1 ", false);
    channels_types_address_case(test, "https:///post", false);
    CHECK(test, !channels_address_valid(longest, 513u));
}

static channels_address_cache channels_types_cache;

static void channels_types_cache_put_id(uint32_t number, const char *url) {
    channels_address event;
    size_t len = strlen(url);
    uint16_t url_bytes = 0;
    memcpy(&url_bytes, &len, sizeof url_bytes);
    memset(&event, 0, sizeof event);
    memcpy(event.pub_id, &number, sizeof number);
    event.url_bytes = url_bytes;
    event.channel = 1u;
    channels_address_cache_put(&channels_types_cache, &event, url, len);
}

static channels_address_slice channels_types_cache_get_id(uint32_t number) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    memset(pub_id, 0, sizeof pub_id);
    memcpy(pub_id, &number, sizeof number);
    return channels_address_cache_get(&channels_types_cache, pub_id, 1u);
}

static void t_address_cache_keeps_latest_and_evicts_oldest(ctest_t *test) {
    static const char url[] = "https://events.example/post/1";
    channels_address_slice slice;
    memset(&channels_types_cache, 0, sizeof channels_types_cache);
    for (uint32_t index = 0; index < 33u; index++) channels_types_cache_put_id(index, url);
    slice = channels_types_cache_get_id(0u);
    CHECK(test, !slice.found);
    slice = channels_types_cache_get_id(32u);
    CHECK(test, slice.found);
    CHECK_EQ_U64(test, slice.bytes, sizeof url - 1u);
    CHECK_EQ_MEM(test, slice.url, slice.bytes, url, sizeof url - 1u);
    memset(&channels_types_cache, 0, sizeof channels_types_cache);
    channels_types_cache_put_id(7u, "http://events.example/post/1");
    CHECK(test, !channels_types_cache_get_id(7u).found);
}

CTEST_SUITE("channels_types",
            {"entry_sizes_and_offsets_are_pinned", t_entry_sizes_and_offsets_are_pinned},
            {"carousel_quota_entry_sizes_and_offsets_are_pinned",
             t_carousel_quota_entry_sizes_and_offsets_are_pinned},
            {"story_refused_entry_layout_is_pinned", t_story_refused_entry_layout_is_pinned},
            {"new_entries_check_bounds_and_tail", t_new_entries_check_bounds_and_tail},
            {"story_refused_entry_bounds", t_story_refused_entry_bounds},
            {"address_sizes_and_values_are_pinned", t_address_sizes_and_values_are_pinned},
            {"watch_entry_sizes_and_offsets_are_pinned", t_watch_entry_sizes_and_offsets_are_pinned},
            {"codec_arg_and_done_arg_match_outcall", t_codec_arg_and_done_arg_match_outcall},
            {"operation_and_service_numbers_are_pinned", t_operation_and_service_numbers_are_pinned},
            {"constants_align_with_editorial_catalog", t_constants_align_with_editorial_catalog},
            {"enum_values_are_pinned_by_literal", t_enum_values_are_pinned_by_literal},
            {"refuse_enum_values_are_pinned_by_literal", t_refuse_enum_values_are_pinned_by_literal},
            {"evcat_values_checks_bounds_and_reserved", t_evcat_values_checks_bounds_and_reserved},
            {"refusal_text_bounds_and_sanitize", t_refusal_text_bounds_and_sanitize},
            {"address_validator_accepts_only_public_https", t_channels_types_address_validator},
            {"address_cache_keeps_latest_and_evicts_oldest", t_address_cache_keeps_latest_and_evicts_oldest})
