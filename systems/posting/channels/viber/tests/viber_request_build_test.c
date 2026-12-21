#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static posting_content_view view_slot;
static viber_capture_out cap_slot;

static const unsigned char build_expected_template[] = {
    2u, 0u, 16u, 0u, 'V', 'I', 'B', 'E', 'R', '_', 'A', 'U', 'T', 'H', '_', 'T', 'O', 'K', 'E', 'N'
};

static void build_check_header(ctest_t *test, const outcall_request_headers *fixed, const viber_parts *parts) {
    CHECK_EQ_U64(test, fixed->header_count, 1);
    CHECK_EQ_U64(test, fixed->header_secret[0], 1);
    CHECK_EQ_U64(test, fixed->header_secret[1], 0);
    CHECK_EQ_U64(test, fixed->header_secret[2], 0);
    CHECK_EQ_U64(test, fixed->header_secret[3], 0);
    CHECK_EQ_U64(test, fixed->header_name_bytes_1, 18);
    CHECK_EQ_U64(test, fixed->header_name_bytes_2, 0);
    CHECK_EQ_U64(test, fixed->header_name_bytes_3, 0);
    CHECK_EQ_U64(test, fixed->header_name_bytes_4, 0);
    CHECK_EQ_U64(test, fixed->header_value_bytes_1, 20);
    CHECK_EQ_U64(test, fixed->header_value_bytes_2, 0);
    CHECK_EQ_U64(test, fixed->header_value_bytes_3, 0);
    CHECK_EQ_U64(test, fixed->header_value_bytes_4, 0);
    CHECK_EQ_MEM(test, parts->header_name[0].ptr, parts->header_name[0].len,
                 "X-Viber-Auth-Token", 18);
    CHECK_EQ_MEM(test, parts->header_value[0].ptr, parts->header_value[0].len,
                 build_expected_template, 20);
}

static void build_check_literal_template(ctest_t *test, core_str_t part, const char *body, size_t body_len) {
    CHECK_EQ_U64(test, part.len, body_len + 4u);
    CHECK_EQ_U64(test, (unsigned char)part.ptr[0], 1);
    CHECK_EQ_U64(test, (unsigned char)part.ptr[1], 0);
    CHECK_EQ_U64(test, (unsigned char)part.ptr[2], body_len & 0xFFu);
    CHECK_EQ_U64(test, (unsigned char)part.ptr[3], (body_len >> 8) & 0xFFu);
    CHECK_EQ_MEM(test, part.ptr + 4, body_len, body, body_len);
}

static void build_check_common(ctest_t *test, const outcall_request_headers *fixed, const viber_parts *parts) {
    CHECK_EQ_U64(test, fixed->auth_bytes, 0);
    CHECK_EQ_U64(test, fixed->capture_bytes, 0);
    CHECK_EQ_U64(test, fixed->to_blob, 0);
    CHECK_EQ_MEM(test, parts->method.ptr, parts->method.len, "POST", 4);
    CHECK_EQ_MEM(test, parts->host.ptr, parts->host.len, "chatapi.viber.com", 17);
    build_check_literal_template(test, parts->path, "/pa/post", 8);
    CHECK_EQ_MEM(test, parts->content_type.ptr, parts->content_type.len, "application/json", 16);
    CHECK_EQ_U64(test, parts->auth.len, 0);
    CHECK_EQ_U64(test, parts->capture.len, 0);
    build_check_header(test, fixed, parts);
}

static void check_refused_err(ctest_t *test, uint16_t operation, uint32_t expected_err) {
    outcall_go req;
    outcall_result res;
    channels_done_arg done;
    viber_bench_init_view(&view_slot, 13, 1, "Hello");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_init_go(&req, 13, 2, operation);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&res, cap_slot.bytes, sizeof res);
    memcpy(&done, res.done_arg, sizeof done);
    CHECK_EQ_U64(test, res.outcome, 1);
    CHECK_EQ_U64(test, res.exchanged, 0);
    CHECK_EQ_U64(test, res.http_status, 0);
    CHECK_EQ_U64(test, done.flags, 2);
    CHECK_EQ_U64(test, done.error_code, expected_err);
}

static void t_send_text_emits_headers_request(ctest_t *test) {
    outcall_go req;
    outcall_request_headers fixed;
    viber_parts parts;
    static const char expected_body[] = "{\"from\":\"admin-member-01=\",\"type\":\"text\",\"text\":\"Hello\"}";
    viber_bench_init_view(&view_slot, 13, 1, "Hello");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_init_go(&req, 13, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST_HEADERS);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    build_check_common(test, &fixed, &parts);
    build_check_literal_template(test, parts.body, expected_body, sizeof expected_body - 1u);
}

static void t_send_picture_emits_headers_request(ctest_t *test) {
    outcall_go req;
    outcall_request_headers fixed;
    viber_parts parts;
    static const char expected_body[] =
        "{\"from\":\"admin-member-02=\",\"type\":\"picture\",\"text\":\"Poster caption\","
        "\"media\":\"https://media.example.test/poster.jpg\"}";
    viber_bench_init_view(&view_slot, 11, 1, "Poster caption");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-02=");
    viber_bench_set_pic(&view_slot, "https://media.example.test/poster.jpg");
    viber_bench_init_go(&req, 11, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST_HEADERS);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    build_check_common(test, &fixed, &parts);
    build_check_literal_template(test, parts.body, expected_body, sizeof expected_body - 1u);
}

static void t_member_id_fallback_sends_text(ctest_t *test) {
    outcall_go req;
    channels_call_arg arg;
    outcall_request_headers fixed;
    viber_parts parts;
    static const char expected_body[] = "{\"from\":\"route-ref-01\",\"type\":\"text\",\"text\":\"Hi\"}";
    viber_bench_init_view(&view_slot, 12, 1, "Hi");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_init_go(&req, 12, 2, 1);
    memcpy(&arg, req.arg, sizeof arg);
    arg.ref_bytes = 12;
    memcpy(arg.ref, "route-ref-01", 12);
    memcpy(req.arg, &arg, sizeof arg);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST_HEADERS);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    build_check_common(test, &fixed, &parts);
    build_check_literal_template(test, parts.body, expected_body, sizeof expected_body - 1u);
}

static void t_unsupported_operations_are_refused_before_call(ctest_t *test) {
    check_refused_err(test, 2, 1);
    check_refused_err(test, 3, 1);
    check_refused_err(test, 4, 1);
    check_refused_err(test, 5, 1);
    check_refused_err(test, 6, 1);
    check_refused_err(test, 0, 1);
    check_refused_err(test, 7, 1);
}

static void t_wrong_service_is_ignored_on_handler(ctest_t *test) {
    outcall_go req;
    viber_bench_init_view(&view_slot, 14, 1, "Hello");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_init_go(&req, 14, 1, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 0);
}

static void t_send_picture_empty_caption_emits_request(ctest_t *test) {
    outcall_go req;
    outcall_request_headers fixed;
    viber_parts parts;
    static const char expected_body[] =
        "{\"from\":\"admin-member-01=\",\"type\":\"picture\",\"text\":\"\","
        "\"media\":\"https://media.example.test/img.jpg\"}";
    viber_bench_init_view(&view_slot, 15, 1, "");
    viber_bench_set_desc(&view_slot, true);
    viber_bench_set_member(&view_slot, "admin-member-01=");
    viber_bench_set_pic(&view_slot, "https://media.example.test/img.jpg");
    viber_bench_init_go(&req, 15, 2, 1);
    viber_bench_run_request(&view_slot, &req, &cap_slot);
    CHECK_EQ_U64(test, cap_slot.count, 1);
    CHECK_EQ_U64(test, cap_slot.kind, CHANNELS_OUTCALL_REQUEST_HEADERS);
    viber_bench_split_request(cap_slot.bytes, cap_slot.len, &fixed, &parts);
    build_check_common(test, &fixed, &parts);
    build_check_literal_template(test, parts.body, expected_body, sizeof expected_body - 1u);
}

CTEST_SUITE("viber_request_build",
            {"send_text_emits_headers_request", t_send_text_emits_headers_request},
            {"send_picture_emits_headers_request", t_send_picture_emits_headers_request},
            {"member_id_fallback_sends_text", t_member_id_fallback_sends_text},
            {"unsupported_operations_are_refused_before_call", t_unsupported_operations_are_refused_before_call},
            {"wrong_service_is_ignored_on_handler", t_wrong_service_is_ignored_on_handler},
            {"send_picture_empty_caption_emits_request", t_send_picture_empty_caption_emits_request})
