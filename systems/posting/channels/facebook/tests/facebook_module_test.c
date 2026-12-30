#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/facebook/tests/facebook_bench.h"

static posting_content_view fb_view;

static outcall_go make_go(uint16_t service, uint16_t operation, const char *ref_text) {
    outcall_go event;
    channels_call_arg arg;
    memset(&event, 0, sizeof event);
    memset(&arg, 0, sizeof arg);
    arg.pub_id[0] = 0xAAu;
    arg.revision = 1u;
    arg.channel = FACEBOOK_CHANNEL_SLOT;
    arg.step = CHANNELS_STEP_SINGLE;
    event.starts = 1;
    event.call = 12;
    event.service = service;
    event.operation = operation;
    event.budget_ms = 10000;
    event.attempt = 1;
    if (ref_text != NULL) {
        size_t len = strlen(ref_text);
        uint8_t len_u8 = 0;
        memcpy(&len_u8, &len, sizeof len_u8);
        arg.ref_bytes = len_u8;
        memcpy(arg.ref, ref_text, len);
    }
    memcpy(event.arg, &arg, sizeof arg);
    return event;
}

static void load_send_view(const char *page_id, const char *message, uint8_t approved) {
    memset(&fb_view, 0, sizeof fb_view);
    fb_view.pub_id[0] = 0xAAu;
    fb_view.revision = 1u;
    fb_view.channel = FACEBOOK_CHANNEL_SLOT;
    fb_view.approved = approved;
    fb_view.text = core_str_from_cstr(message);
    if (page_id != NULL) {
        uint8_t plen = 0;
        size_t raw = strlen(page_id);
        memcpy(&plen, &raw, sizeof plen);
        fb_view.route_ids.present = 1u;
        fb_view.route_ids.count = 1u;
        fb_view.route_ids.channel = FACEBOOK_CHANNEL_SLOT;
        fb_view.route_ids.items[0].kind = EDITORIAL_ROUTE_ID_PAGE;
        fb_view.route_ids.items[0].len = plen;
        memcpy(fb_view.route_ids.items[0].value, page_id, plen);
    }
    bench_set_content(&fb_view);
}

static void t_module_builds_check_without_leaking_credentials(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request fixed;
    bench_filled_request filled;
    outcall_go check_go = make_go(4, 4, NULL);
    CHECK(test, facebook_bench_open());
    CHECK(test, bench_step_go(&check_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, !bench_contains(payload, head.len, FX_TOKEN));
    CHECK(test, !bench_contains(payload, head.len, FX_PAGE_ID));
    memcpy(&fixed, payload, sizeof fixed);
    CHECK(test, bench_fill_event(&fixed, payload + sizeof fixed, head.len - (uint32_t)sizeof fixed, &filled));
    CHECK(test, bench_str_is(filled.method, "GET"));
    CHECK(test, bench_str_is(filled.path, "/v26.0/100000000001/feed?fields=id,message,created_time&limit=10"));
    CHECK(test, bench_str_is(filled.auth, FX_EXPECTED_AUTH));
}

static void t_module_leaves_a_message_of_another_place_alone(ctest_t *test) {
    static const uint16_t operations[2] = {CHANNELS_OP_DELETE, CHANNELS_OP_EDIT};
    for (uint32_t index = 0; index < 4u; index++) {
        const bool is_moved = index % 2u != 0;
        outcall_go change_go = make_go(4, operations[index / 2u], FX_POST_ID);
        ev_head head;
        const unsigned char *payload = NULL;
        CHECK(test, facebook_bench_open());
        load_send_view(FX_PAGE_ID, "Approved text", 1u);
        if (is_moved) bench_content()->pubs[1].sent.place.items[0].value[0] ^= 1;
        CHECK(test, bench_step_go(&change_go, NULL));
        CHECK_EQ_U64(test, bench_out_count(), 1);
        CHECK(test, bench_out_at(0, &head, &payload));
        CHECK_EQ_U64(test, head.kind, is_moved ? CHANNELS_OUTCALL_RESULT : CHANNELS_OUTCALL_REQUEST);
    }
}

static void t_module_builds_delete_without_leaking_credentials(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_go delete_go = make_go(4, 3, FX_POST_ID);
    CHECK(test, facebook_bench_open());
    load_send_view(FX_PAGE_ID, "Approved text", 1u);
    CHECK(test, bench_step_go(&delete_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, !bench_contains(payload, head.len, FX_TOKEN));
}

static void t_module_send_uses_posting_content_and_route_page_id(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request fixed;
    bench_filled_request filled;
    outcall_go send_go = make_go(4, 1, NULL);
    CHECK(test, facebook_bench_open());
    load_send_view(FX_PAGE_ID, "Approved show text", 1u);
    CHECK(test, bench_step_go(&send_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, !bench_contains(payload, head.len, FX_TOKEN));
    memcpy(&fixed, payload, sizeof fixed);
    CHECK(test, bench_fill_event(&fixed, payload + sizeof fixed, head.len - (uint32_t)sizeof fixed, &filled));
    CHECK(test, bench_str_is(filled.method, "POST"));
    CHECK(test, bench_str_is(filled.path, "/v26.0/100000000001/feed"));
    CHECK(test, bench_str_is(filled.body, "message=Approved%20show%20text"));
}

static void t_module_refuses_unsupported_ops_and_ignores_other_services(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    channels_done_arg done;
    outcall_go refresh_go = make_go(4, 5, NULL);
    outcall_go other_go = make_go(1, 4, NULL);
    outcall_go send_go = make_go(4, 1, NULL);
    CHECK(test, facebook_bench_open());
    CHECK(test, bench_step_go(&other_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 0);
    CHECK(test, bench_step_go(&refresh_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, result.outcome, 1);
    CHECK_EQ_U64(test, done.error_code, 1);
    load_send_view(FX_PAGE_ID, "Draft only", 0u);
    CHECK(test, bench_step_go(&send_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    memcpy(&result, payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, result.outcome, 1);
    CHECK_EQ_U64(test, done.error_code, 2);
}

static void t_module_refusal_emits_refusal_text_before_result(ctest_t *test) {
    static const char err_body[] = "{\"error\":{\"message\":\"Bad param\\nline\",\"code\":100}}";
    uint64_t go_seq = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    channels_refusal_text ref;
    outcall_result result;
    outcall_go send_go = make_go(4, 1, NULL);
    outcall_answered answered;
    CHECK(test, facebook_bench_open());
    load_send_view(FX_PAGE_ID, "Approved show text", 1u);
    CHECK(test, bench_step_go(&send_go, &go_seq));
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 400;
    answered.exchanged = 1;
    answered.body_bytes = (uint32_t)(sizeof err_body - 1u);
    CHECK(test, bench_step_answered(&answered, core_str_from_cstr(err_body)));
    CHECK_EQ_U64(test, bench_out_count(), 2);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_REFUSAL_TEXT);
    memcpy(&ref, payload, sizeof ref);
    CHECK_EQ_U64(test, ref.http_status, 400);
    CHECK_EQ_U64(test, ref.channel, 4);
    CHECK_EQ_MEM(test, payload + sizeof ref, ref.text_bytes, "Bad param line", 14);
    CHECK(test, bench_out_at(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, 1);
}

static void add_view_image(posting_content_view *view, uint8_t slot, const char *variant, const char *url) {
    size_t var_raw = strlen(variant);
    size_t url_raw = strlen(url);
    uint8_t var_len = 0u;
    uint16_t url_len = 0u;
    memcpy(&var_len, &var_raw, sizeof var_len);
    memcpy(&url_len, &url_raw, sizeof url_len);
    view->images[slot].variant_len = var_len;
    view->images[slot].has_url = 1u;
    view->images[slot].url_len = url_len;
    memcpy(view->images[slot].variant, variant, var_len);
    memcpy(view->images[slot].url, url, url_len);
}

static void check_photo_answer(ctest_t *test, uint64_t go_seq) {
    static const char photo_ok[] = "{\"id\":\"999888777\",\"post_id\":\"100000000001_555666\"}";
    size_t body_raw = sizeof photo_ok - 1u;
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_answered answered;
    outcall_result result;
    channels_done_arg done;
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.exchanged = 1;
    memcpy(&answered.body_bytes, &body_raw, sizeof answered.body_bytes);
    CHECK(test, bench_step_answered(&answered, core_str_from_cstr(photo_ok)));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, result.outcome, 0);
    CHECK_EQ_MEM(test, done.remote_id, done.remote_id_bytes, "100000000001_555666", 19);
}

static outcall_request fb_photo_fixed;
static bench_filled_request fb_photo_filled;

static void t_module_send_photo_posts_to_photos_and_parses_photo_answer(ctest_t *test) {
    uint64_t go_seq = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_go send_go = make_go(4, 1, NULL);
    CHECK(test, facebook_bench_open());
    load_send_view(FX_PAGE_ID, "Photo show tonight", 1u);
    fb_view.image_count = 1u;
    add_view_image(&fb_view, 0u, "poster", FX_IMAGE_URL);
    bench_set_content(&fb_view);
    CHECK(test, bench_step_go(&send_go, &go_seq));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    memcpy(&fb_photo_fixed, payload, sizeof fb_photo_fixed);
    CHECK(test, bench_fill_event(&fb_photo_fixed, payload + sizeof fb_photo_fixed,
                                 head.len - (uint32_t)sizeof fb_photo_fixed, &fb_photo_filled));
    CHECK(test, bench_str_is(fb_photo_filled.path, "/v26.0/100000000001/photos"));
    CHECK(test, bench_str_is(fb_photo_filled.body,
                             "url=https%3A%2F%2Fimg.example.test%2Fposter.jpg&message=Photo%20show%20tonight"));
    check_photo_answer(test, go_seq);
}

static void t_module_send_multiple_images_is_refused(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    channels_done_arg done;
    outcall_go send_go = make_go(4, 1, NULL);
    CHECK(test, facebook_bench_open());
    load_send_view(FX_PAGE_ID, "Two photos", 1u);
    fb_view.image_count = 2u;
    add_view_image(&fb_view, 0u, "poster", FX_IMAGE_URL);
    add_view_image(&fb_view, 1u, "second", "https://img.example.test/second.jpg");
    bench_set_content(&fb_view);
    CHECK(test, bench_step_go(&send_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, result.outcome, 1);
    CHECK_EQ_U64(test, done.error_code, 3);
    CHECK_EQ_U64(test, done.flags, 2);
}

static void t_module_parses_delete_answer_and_ignores_after_restart(ctest_t *test) {
    uint64_t go_seq = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    outcall_go delete_go = make_go(4, 3, FX_POST_ID);
    outcall_answered answered;
    CHECK(test, facebook_bench_open());
    CHECK(test, bench_step_go(&delete_go, &go_seq));
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.outcome = 0;
    answered.exchanged = 1;
    answered.body_bytes = 16;
    CHECK(test, bench_step_answered(&answered, core_str_from_cstr("{\"success\":true}")));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, 0);
    CHECK(test, facebook_bench_start(2));
    CHECK(test, bench_step_answered(&answered, core_str_from_cstr("{\"success\":true}")));
    CHECK_EQ_U64(test, bench_out_count(), 0);
}

static void t_facebook_module_answer_without_url_emits_no_address(ctest_t *test) {
    static const char ok_body[] = "{\"id\":\"100000000001_200000000002\"}";
    uint64_t go_seq = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    outcall_go send_go = make_go(4, 1, NULL);
    outcall_answered answered;
    CHECK(test, facebook_bench_open());
    load_send_view(FX_PAGE_ID, "Approved show text", 1u);
    CHECK(test, bench_step_go(&send_go, &go_seq));
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.exchanged = 1;
    answered.body_bytes = (uint32_t)(sizeof ok_body - 1u);
    CHECK(test, bench_step_answered(&answered, core_str_from_cstr(ok_body)));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
}

static void t_module_edit_carries_no_picture(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_go edit_go = make_go(4, CHANNELS_OP_EDIT, FX_POST_ID);
    CHECK(test, facebook_bench_open());
    load_send_view(FX_PAGE_ID, "Corrected show text", 1u);
    fb_view.image_count = 1u;
    add_view_image(&fb_view, 0u, "poster", FX_IMAGE_URL);
    bench_set_content(&fb_view);
    CHECK(test, bench_step_go(&edit_go, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, !bench_contains(payload, head.len, "img.example.test"));
}

static void t_module_second_request_has_nothing_of_the_first(ctest_t *test) {
    static const char first_ref[] = "100000000001_111111111111";
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request fixed;
    bench_filled_request filled;
    outcall_go first_photo = make_go(4, CHANNELS_OP_SEND, first_ref);
    outcall_go second_plain = make_go(4, CHANNELS_OP_SEND, NULL);
    CHECK(test, facebook_bench_open());
    load_send_view(FX_PAGE_ID, "First photo text", 1u);
    fb_view.image_count = 1u;
    add_view_image(&fb_view, 0u, "poster", FX_IMAGE_URL);
    bench_set_content(&fb_view);
    CHECK(test, bench_step_go(&first_photo, NULL));
    load_send_view(FX_PAGE_ID, "Second plain text", 1u);
    CHECK(test, bench_step_go(&second_plain, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    memcpy(&fixed, payload, sizeof fixed);
    CHECK(test, bench_fill_event(&fixed, payload + sizeof fixed, head.len - (uint32_t)sizeof fixed, &filled));
    CHECK(test, bench_str_is(filled.path, "/v26.0/100000000001/feed"));
    CHECK(test, bench_str_is(filled.body, "message=Second%20plain%20text"));
    CHECK(test, !bench_contains(payload, head.len, "poster.jpg"));
    CHECK(test, !bench_contains(payload, head.len, "111111111111"));
}

static void t_module_second_delete_has_no_ref_from_first(ctest_t *test) {
    static const char first_ref[] = "100000000001_111111111111";
    static const char second_ref[] = "100000000001_999999999999";
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_go first_del = make_go(4, CHANNELS_OP_DELETE, first_ref);
    outcall_go second_del = make_go(4, CHANNELS_OP_DELETE, second_ref);
    CHECK(test, facebook_bench_open());
    load_send_view(FX_PAGE_ID, "Approved text", 1u);
    CHECK(test, bench_step_go(&first_del, NULL));
    CHECK(test, bench_step_go(&second_del, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_REQUEST);
    CHECK(test, bench_contains(payload, head.len, "999999999999"));
    CHECK(test, !bench_contains(payload, head.len, "111111111111"));
}

static void t_module_refused_request_leaves_no_arg_for_later_request(ctest_t *test) {
    static const char refused_ref[] = "100000000001_333333333333";
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    channels_done_arg done;
    channels_call_arg arg;
    outcall_go refused_del = make_go(4, CHANNELS_OP_DELETE, refused_ref);
    outcall_go later_del = make_go(4, CHANNELS_OP_DELETE, NULL);
    memcpy(&arg, refused_del.arg, sizeof arg);
    arg.step = CHANNELS_STEP_CONTAINER;
    memcpy(refused_del.arg, &arg, sizeof arg);
    CHECK(test, facebook_bench_open());
    load_send_view(FX_PAGE_ID, "Approved text", 1u);
    CHECK(test, bench_step_go(&refused_del, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    CHECK(test, bench_step_go(&later_del, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, done.error_code, CHANNELS_REFUSE_BAD_ROUTE);
}

CTEST_SUITE("facebook_module",
            {"module_builds_check_without_leaking_credentials",
             t_module_builds_check_without_leaking_credentials},
            {"module_leaves_a_message_of_another_place_alone", t_module_leaves_a_message_of_another_place_alone},
            {"module_builds_delete_without_leaking_credentials",
             t_module_builds_delete_without_leaking_credentials},
            {"module_send_uses_posting_content_and_route_page_id",
             t_module_send_uses_posting_content_and_route_page_id},
            {"module_edit_carries_no_picture", t_module_edit_carries_no_picture},
            {"module_refuses_unsupported_ops_and_ignores_other_services",
             t_module_refuses_unsupported_ops_and_ignores_other_services},
            {"module_refusal_emits_refusal_text_before_result",
             t_module_refusal_emits_refusal_text_before_result},
            {"module_send_photo_posts_to_photos_and_parses_photo_answer",
             t_module_send_photo_posts_to_photos_and_parses_photo_answer},
            {"module_send_multiple_images_is_refused",
             t_module_send_multiple_images_is_refused},
            {"module_parses_delete_answer_and_ignores_after_restart",
             t_module_parses_delete_answer_and_ignores_after_restart},
            {"module_answer_without_url_emits_no_address",
             t_facebook_module_answer_without_url_emits_no_address},
            {"module_second_request_has_nothing_of_the_first",
             t_module_second_request_has_nothing_of_the_first},
            {"module_second_delete_has_no_ref_from_first",
             t_module_second_delete_has_no_ref_from_first},
            {"module_refused_request_leaves_no_arg_for_later_request",
             t_module_refused_request_leaves_no_arg_for_later_request})
