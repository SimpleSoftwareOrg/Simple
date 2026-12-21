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
    CHECK_EQ_U64(test, CHANNELS_DONE_FLAGS_ALL, 15);
}

static void t_refuse_enum_values_are_pinned_by_literal(ctest_t *test) {
    CHECK_EQ_U64(test, CHANNELS_REFUSE_NONE, 0);
    CHECK_EQ_U64(test, CHANNELS_REFUSE_UNSUPPORTED_OP, 1);
    CHECK_EQ_U64(test, CHANNELS_REFUSE_CONTENT_MISSING, 2);
    CHECK_EQ_U64(test, CHANNELS_REFUSE_OVER_LIMIT, 3);
    CHECK_EQ_U64(test, CHANNELS_REFUSE_BAD_ROUTE, 4);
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

CTEST_SUITE("channels_types",
            {"entry_sizes_and_offsets_are_pinned", t_entry_sizes_and_offsets_are_pinned},
            {"watch_entry_sizes_and_offsets_are_pinned", t_watch_entry_sizes_and_offsets_are_pinned},
            {"codec_arg_and_done_arg_match_outcall", t_codec_arg_and_done_arg_match_outcall},
            {"operation_and_service_numbers_are_pinned", t_operation_and_service_numbers_are_pinned},
            {"constants_align_with_editorial_catalog", t_constants_align_with_editorial_catalog},
            {"enum_values_are_pinned_by_literal", t_enum_values_are_pinned_by_literal},
            {"refuse_enum_values_are_pinned_by_literal", t_refuse_enum_values_are_pinned_by_literal},
            {"evcat_values_checks_bounds_and_reserved", t_evcat_values_checks_bounds_and_reserved},
            {"refusal_text_bounds_and_sanitize", t_refusal_text_bounds_and_sanitize})
