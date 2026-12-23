#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/io/httpsx/httpsx.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/system/tests/posting_viber_app.h"
#include "systems/posting/system/tests/posting_viber_events.h"

enum {
    POSTING_VIBER_TEST_WIRE_BYTES = 4096,
    POSTING_VIBER_TEST_RUN_MS = 80000,
    POSTING_VIBER_TEST_RESTART_MS = 600000
};

static bool test_contains(core_str_t haystack, const char *needle) {
    size_t length = strlen(needle);
    if (length == 0u || length > haystack.len) return false;
    for (size_t index = 0u; index + length <= haystack.len; index++) {
        if (memcmp(haystack.ptr + index, needle, length) == 0) return true;
    }
    return false;
}

static void test_check_wire(ctest_t *test, const posting_viber_seen *seen, const char *expected_body) {
    static char storage[POSTING_VIBER_TEST_WIRE_BYTES];
    static core_buf_t out;
    static httpsx_request_t request;
    static httpsx_extra_t extra;
    core_str_t built;
    memset(&request, 0, sizeof request);
    memset(&extra, 0, sizeof extra);
    request.method = (core_str_t){seen->method, seen->method_len};
    request.host = (core_str_t){seen->host, seen->host_len};
    request.path = (core_str_t){seen->path, seen->path_len};
    request.content_type = core_str_from_cstr("application/json");
    request.body = (core_str_t){seen->body, seen->body_len};
    extra.count = (uint8_t)seen->header_count;
    for (uint32_t index = 0u; index < seen->header_count; index++) {
        extra.headers[index].name = (core_str_t){seen->header_name[index], seen->header_name_len[index]};
        extra.headers[index].value = (core_str_t){seen->header_value[index], seen->header_value_len[index]};
    }
    CHECK(test, core_buf_init(&out, storage, sizeof storage));
    CHECK(test, httpsx_request_build(&out, &request, &extra, core_str_from_cstr("simple-club/0.2")));
    built = core_buf_str(&out);
    CHECK(test, test_contains(built, "POST /pa/post HTTP/1.1\r\nHost: chatapi.viber.com\r\n"));
    CHECK(test, test_contains(built, "X-Viber-Auth-Token: "));
    CHECK(test, test_contains(built, posting_viber_app_token()));
    CHECK_EQ_MEM(test, seen->body, seen->body_len, expected_body, strlen(expected_body));
}

static void test_check_seen_header(ctest_t *test, const posting_viber_seen *seen) {
    CHECK_EQ_U64(test, seen->calls, 1u);
    CHECK_EQ_U64(test, seen->header_count, 1u);
    CHECK_EQ_MEM(test, seen->header_name[0], seen->header_name_len[0], "X-Viber-Auth-Token", 18u);
    CHECK_EQ_MEM(test, seen->header_value[0], seen->header_value_len[0], posting_viber_app_token(),
                 strlen(posting_viber_app_token()));
}

static bool test_boot_channel(ctest_t *test) {
    CHECK(test, posting_viber_app_boot());
    CHECK(test, posting_viber_events_setup());
    return posting_viber_app_seen() != NULL;
}

static int64_t test_due_soon(void) {
    return (int64_t)hostsim_wall_ms(posting_viber_app_host()) / 1000 + 50;
}

static void t_text_post_reaches_twin_with_token_header_and_nothing_stored(ctest_t *test) {
    static const char body[] =
        "{\"from\":\"viber-member-01\",\"type\":\"text\",\"text\":\"Viber text post\"}";
    CHECK(test, test_boot_channel(test));
    CHECK(test, posting_viber_events_publish_text(1u, "Viber text post", test_due_soon()));
    CHECK_EQ_I64(test, posting_viber_app_run(POSTING_VIBER_TEST_RUN_MS), HOSTSIM_RUNNING);
    test_check_seen_header(test, posting_viber_app_seen());
    test_check_wire(test, posting_viber_app_seen(), body);
    CHECK(test, !posting_viber_events_token_in_log());
    CHECK(test, !posting_viber_events_token_in_states());
    CHECK_EQ_I64(test, posting_viber_app_stop(), ROOT_EXIT_OK);
}

static void t_picture_post_reaches_twin_with_token_header_and_nothing_stored(ctest_t *test) {
    static const char body[] =
        "{\"from\":\"viber-member-01\",\"type\":\"picture\",\"text\":\"Poster caption\","
        "\"media\":\"https://media.example.test/poster.jpg\"}";
    CHECK(test, test_boot_channel(test));
    CHECK(test, posting_viber_events_publish_picture(2u, "Poster caption",
                                                 "https://media.example.test/poster.jpg", test_due_soon()));
    CHECK_EQ_I64(test, posting_viber_app_run(POSTING_VIBER_TEST_RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, posting_viber_app_stop(), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, posting_viber_events_count_kind(EDITORIAL_POST_DRAFTED), 1u);
    CHECK_EQ_U64(test, posting_viber_events_count_kind(EDITORIAL_POST_APPROVED), 1u);
    CHECK_EQ_U64(test, posting_viber_events_count_kind(EDITORIAL_POST_SCHEDULED), 1u);
    CHECK_EQ_U64(test, posting_viber_app_seen()->calls, 1u);
    test_check_seen_header(test, posting_viber_app_seen());
    test_check_wire(test, posting_viber_app_seen(), body);
    CHECK(test, !posting_viber_events_token_in_log());
    CHECK(test, !posting_viber_events_token_in_states());
}

static void t_non_jpeg_picture_is_refused_before_any_call(ctest_t *test) {
    CHECK(test, test_boot_channel(test));
    CHECK(test, posting_viber_events_publish_picture(4u, "Bad picture",
                                                    "https://media.example.test/poster.png", test_due_soon()));
    CHECK_EQ_I64(test, posting_viber_app_run(POSTING_VIBER_TEST_RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, posting_viber_app_stop(), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, posting_viber_app_seen()->calls, 0u);
    CHECK_EQ_U64(test, posting_viber_events_count_kind(CHANNELS_OUTCALL_REQUEST_HEADERS), 0u);
    CHECK_EQ_U64(test, posting_viber_events_count_kind(CHANNELS_OUTCALL_REQUEST), 0u);
    CHECK_EQ_U64(test, posting_viber_events_count_kind(CHANNELS_OUTCALL_RESULT), 1u);
}

static void t_a_missing_webhook_leaves_the_channel_open_for_the_next_post(ctest_t *test) {
    CHECK(test, test_boot_channel(test));
    posting_viber_app_answer(200u, "{\"status\":10,\"status_message\":\"webhookNotSet\"}");
    CHECK(test, posting_viber_events_publish_text(5u, "Before the webhook", test_due_soon()));
    CHECK_EQ_I64(test, posting_viber_app_run(POSTING_VIBER_TEST_RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, posting_viber_app_seen()->calls, 1u);
    posting_viber_app_answer(200u, "{\"status\":0,\"status_message\":\"ok\",\"message_token\":123}");
    CHECK(test, posting_viber_events_publish_text(6u, "After the webhook", test_due_soon()));
    CHECK_EQ_I64(test, posting_viber_app_run(POSTING_VIBER_TEST_RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, posting_viber_app_seen()->calls, 2u);
    CHECK_EQ_I64(test, posting_viber_app_stop(), ROOT_EXIT_OK);
}

static void t_unknown_outcome_is_not_retried_across_restart(ctest_t *test) {
    CHECK(test, test_boot_channel(test));
    posting_viber_app_answer(500u, "");
    CHECK(test, posting_viber_events_publish_text(3u, "Maybe sent post", test_due_soon()));
    CHECK_EQ_I64(test, posting_viber_app_run(POSTING_VIBER_TEST_RUN_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, posting_viber_app_seen()->calls, 1u);
    CHECK_EQ_I64(test, posting_viber_app_stop(), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, posting_viber_events_count_kind(CHANNELS_OUTCALL_REQUEST_HEADERS), 1u);
    CHECK(test, posting_viber_app_restart());
    CHECK_EQ_I64(test, posting_viber_app_run(POSTING_VIBER_TEST_RESTART_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, posting_viber_app_seen()->calls, 1u);
    CHECK_EQ_I64(test, posting_viber_app_stop(), ROOT_EXIT_OK);
    CHECK_EQ_U64(test, posting_viber_events_count_kind(CHANNELS_OUTCALL_REQUEST_HEADERS), 1u);
}

CTEST_SUITE("posting_viber_system",
            {"text_post_reaches_twin_with_token_header_and_nothing_stored",
             t_text_post_reaches_twin_with_token_header_and_nothing_stored},
            {"picture_post_reaches_twin_with_token_header_and_nothing_stored",
             t_picture_post_reaches_twin_with_token_header_and_nothing_stored},
            {"non_jpeg_picture_is_refused_before_any_call",
             t_non_jpeg_picture_is_refused_before_any_call},
            {"a_missing_webhook_leaves_the_channel_open_for_the_next_post",
             t_a_missing_webhook_leaves_the_channel_open_for_the_next_post},
            {"unknown_outcome_is_not_retried_across_restart",
             t_unknown_outcome_is_not_retried_across_restart})
