#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_media/posting_media.h"

static posting_media_done_input pmedia_test_done_input(void) {
    posting_media_done_input input;
    memset(&input, 0, sizeof input);
    return input;
}

static void pmedia_test_done_ok_publish_is_live_and_copies_remote(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.operation = 2;
    input.remote_id_bytes = 3;
    memcpy(input.remote_id, "abc", 3);
    input.retry_after_s = 999;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 1);
    CHECK_EQ_U64(test, output.reason, 0);
    CHECK_EQ_U64(test, output.retryable, 0);
    CHECK_EQ_U64(test, output.remote_bytes, 3);
    CHECK_EQ_MEM(test, output.remote_id, 3, "abc", 3);
    CHECK_EQ_U64(test, output.wait_s, 0);
    CHECK_EQ_U64(test, output.http_status, 0);
}

static void pmedia_test_done_remote_bytes_cap_at_36(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.remote_id_bytes = 40;
    memset(input.remote_id, 'r', sizeof input.remote_id);
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 1);
    CHECK_EQ_U64(test, output.remote_bytes, 36);
    CHECK_EQ_U64(test, sizeof output.remote_id, 36);
    CHECK_EQ_MEM(test, output.remote_id, 36, input.remote_id, 36);
}

static void pmedia_test_done_two_step_container_is_ready(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.operation = 2;
    input.two_step = 1;
    input.step = 1;
    input.expires_in_s = 4;
    input.remote_id_bytes = 5;
    memcpy(input.remote_id, "ctr_9", 5);
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 8);
    CHECK_EQ_U64(test, output.reason, 0);
    CHECK_EQ_U64(test, output.media_count, 4);
    CHECK_EQ_U64(test, output.remote_bytes, 5);
    CHECK_EQ_MEM(test, output.remote_id, 5, "ctr_9", 5);
    input.expires_in_s = 0;
    input.remote_id_bytes = 31;
    memset(input.remote_id, 'q', 31);
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 8);
    CHECK_EQ_U64(test, output.media_count, 0);
    CHECK_EQ_U64(test, output.remote_bytes, 31);
}

static void pmedia_test_done_two_step_container_media_count_bounds(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.two_step = 1;
    input.step = 1;
    input.remote_id_bytes = 1;
    input.expires_in_s = 5;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 8);
    CHECK_EQ_U64(test, output.media_count, 0);
    input.expires_in_s = 1;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.media_count, 1);
}

static void pmedia_test_done_two_step_container_rejects_remote_id_length(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.two_step = 1;
    input.step = 1;
    input.expires_in_s = 3;
    input.remote_id_bytes = 0;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 7);
    CHECK_EQ_U64(test, output.reason, 4);
    CHECK_EQ_U64(test, output.remote_bytes, 0);
    CHECK_EQ_U64(test, output.media_count, 0);
    input.remote_id_bytes = 32;
    memset(input.remote_id, 'z', 32);
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 7);
    CHECK_EQ_U64(test, output.reason, 4);
    CHECK_EQ_U64(test, output.remote_bytes, 0);
}

static void pmedia_test_done_two_step_publish_step_is_live(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.two_step = 1;
    input.step = 2;
    input.remote_id_bytes = 2;
    memcpy(input.remote_id, "ab", 2);
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 1);
    CHECK_EQ_U64(test, output.remote_bytes, 2);
    input.two_step = 0;
    input.step = 1;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 1);
    CHECK_EQ_U64(test, output.remote_bytes, 2);
}

static void pmedia_test_done_ok_check_verdict_and_refresh(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.operation = 4;
    input.expires_in_s = 3;
    input.remote_id_bytes = 2;
    memcpy(input.remote_id, "rv", 2);
    input.check_verdict = 1;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 1);
    CHECK_EQ_U64(test, output.verdict, 1);
    CHECK_EQ_U64(test, output.media_count, 3);
    CHECK_EQ_U64(test, output.remote_bytes, 2);
    input.check_verdict = 4;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.verdict, 4);
    input.check_verdict = 5;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.verdict, 3);
    input.operation = 5;
    input.flags = 4;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 9);
    CHECK_EQ_U64(test, output.remote_bytes, 0);
    CHECK_EQ_U64(test, output.media_count, 0);
    input.flags = 0;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 6);
}

static void pmedia_test_done_delete_404_of_a_refused_key_or_unreadable_is_not_live(ctest_t *test) {
    posting_media_done_input input;
    posting_media_done_output output;
    memset(&input, 0, sizeof input);
    input.operation = POSTING_MEDIA_OP_DELETE;
    input.outcome = POSTING_MEDIA_OUTCOME_UNAUTHORIZED;
    input.http_status = 404;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, POSTING_MEDIA_RESULT_AUTH_REFUSED);
    input.outcome = POSTING_MEDIA_OUTCOME_BAD_ANSWER;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, POSTING_MEDIA_RESULT_UNKNOWN);
}

static void pmedia_test_done_delete_404_is_live(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.operation = 3;
    input.http_status = 404;
    input.outcome = 2;
    input.remote_id_bytes = 2;
    memcpy(input.remote_id, "xx", 2);
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 1);
    CHECK_EQ_U64(test, output.http_status, 404);
    CHECK_EQ_U64(test, output.remote_bytes, 0);
    input.http_status = 599;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.http_status, 599);
    input.http_status = 600;
    input.outcome = 1;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 5);
    CHECK_EQ_U64(test, output.http_status, 0);
}

static void pmedia_test_done_refused_and_auth_outcomes(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.outcome = 1;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 5);
    input.outcome = 5;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 5);
    input.outcome = 6;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 6);
    CHECK_EQ_U64(test, output.retryable, 0);
    input.outcome = 8;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 6);
}

static void pmedia_test_done_limited_queue_busy_and_rate_wait(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.outcome = 7;
    input.attempts = 0;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 4);
    CHECK_EQ_U64(test, output.retryable, 1);
    CHECK_EQ_U64(test, output.wait_s, 5);
    input.attempts = 1;
    input.retry_after_s = 0;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 3);
    CHECK_EQ_U64(test, output.retryable, 0);
    CHECK_EQ_U64(test, output.wait_s, 360);
    input.retry_after_s = 360;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.wait_s, 360);
    input.retry_after_s = 500;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.wait_s, 500);
    input.retry_after_s = 5000;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.wait_s, 3600);
}

static void pmedia_test_done_transport_retry_when_not_sent(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.outcome = 2;
    input.flags = 2;
    input.http_status = 499;
    input.retry_count = 0;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 2);
    CHECK_EQ_U64(test, output.retryable, 1);
    CHECK_EQ_U64(test, output.wait_s, 60);
    input.retry_count = 1;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.wait_s, 120);
    input.retry_count = 4;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.wait_s, 900);
    input.http_status = 600;
    input.retry_count = 0;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 2);
    CHECK_EQ_U64(test, output.http_status, 0);
}

static void pmedia_test_done_transport_5xx_and_exchanged_are_unknown(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.outcome = 2;
    input.flags = 2;
    input.http_status = 500;
    input.retry_after_s = 90;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 7);
    CHECK_EQ_U64(test, output.reason, 3);
    CHECK_EQ_U64(test, output.wait_s, 90);
    input.http_status = 599;
    input.outcome = 10;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.reason, 2);
    input.http_status = 0;
    input.flags = 3;
    input.outcome = 3;
    input.retry_after_s = 5000;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 7);
    CHECK_EQ_U64(test, output.reason, 3);
    CHECK_EQ_U64(test, output.wait_s, 3600);
}

static void pmedia_test_done_unknown_reasons_and_remote_copy(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    input.outcome = 9;
    input.remote_id_bytes = 5;
    memcpy(input.remote_id, "k1234", 5);
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.result, 7);
    CHECK_EQ_U64(test, output.reason, 1);
    CHECK_EQ_U64(test, output.remote_bytes, 5);
    CHECK_EQ_MEM(test, output.remote_id, 5, "k1234", 5);
    input.outcome = 4;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.reason, 4);
    input.outcome = 10;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.reason, 2);
    input.outcome = 9;
    input.remote_id_bytes = 32;
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.remote_bytes, 0);
    input.remote_id_bytes = 31;
    memset(input.remote_id, 'm', 31);
    posting_media_done_classify(&input, &output);
    CHECK_EQ_U64(test, output.remote_bytes, 31);
}

static void pmedia_test_done_null_arguments_leave_output(ctest_t *test) {
    posting_media_done_input input = pmedia_test_done_input();
    posting_media_done_output output;
    memset(&output, 0x5a, sizeof output);
    posting_media_done_classify(NULL, &output);
    CHECK_EQ_U64(test, output.result, 0x5a);
    posting_media_done_classify(&input, NULL);
    posting_media_done_classify(NULL, NULL);
    CHECK_EQ_U64(test, output.http_status, 0x5a5a);
}

CTEST_SUITE("posting_media_done",
            {"ok_publish_is_live_and_copies_remote", pmedia_test_done_ok_publish_is_live_and_copies_remote},
            {"remote_bytes_cap_at_36", pmedia_test_done_remote_bytes_cap_at_36},
            {"two_step_container_is_ready", pmedia_test_done_two_step_container_is_ready},
            {"two_step_container_media_count_bounds", pmedia_test_done_two_step_container_media_count_bounds},
            {"two_step_container_rejects_remote_id_length", pmedia_test_done_two_step_container_rejects_remote_id_length},
            {"two_step_publish_step_is_live", pmedia_test_done_two_step_publish_step_is_live},
            {"ok_check_verdict_and_refresh", pmedia_test_done_ok_check_verdict_and_refresh},
            {"delete_404_is_live", pmedia_test_done_delete_404_is_live},
            {"delete_404_of_a_refused_key_or_unreadable_is_not_live", pmedia_test_done_delete_404_of_a_refused_key_or_unreadable_is_not_live},
            {"refused_and_auth_outcomes", pmedia_test_done_refused_and_auth_outcomes},
            {"limited_queue_busy_and_rate_wait", pmedia_test_done_limited_queue_busy_and_rate_wait},
            {"transport_retry_when_not_sent", pmedia_test_done_transport_retry_when_not_sent},
            {"transport_5xx_and_exchanged_are_unknown", pmedia_test_done_transport_5xx_and_exchanged_are_unknown},
            {"unknown_reasons_and_remote_copy", pmedia_test_done_unknown_reasons_and_remote_copy},
            {"null_arguments_leave_output", pmedia_test_done_null_arguments_leave_output})
