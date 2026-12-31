#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/posting/channels/facebook/tests/facebook_bench.h"

static posting_content_view module_refusal_view;
static unsigned char module_refusal_output[256];
static uint32_t module_refusal_output_len;
static uint16_t module_refusal_output_kind;

static outcall_go facebook_module_audit_make_go(uint16_t service, uint16_t operation, uint8_t step) {
    outcall_go event;
    channels_call_arg arg;
    memset(&event, 0, sizeof event);
    memset(&arg, 0, sizeof arg);
    arg.pub_id[0] = 0xAAu;
    arg.revision = 1u;
    arg.channel = FACEBOOK_CHANNEL_SLOT;
    arg.step = step;
    event.starts = 1;
    event.call = 12;
    event.service = service;
    event.operation = operation;
    event.budget_ms = 10000;
    event.attempt = 1;
    memcpy(event.arg, &arg, sizeof arg);
    return event;
}

static void facebook_module_audit_load_view(const char *page_id, const char *message, uint8_t approved) {
    memset(&module_refusal_view, 0, sizeof module_refusal_view);
    module_refusal_view.pub_id[0] = 0xAAu;
    module_refusal_view.revision = 1u;
    module_refusal_view.channel = FACEBOOK_CHANNEL_SLOT;
    module_refusal_view.approved = approved;
    module_refusal_view.text = core_str_from_cstr(message);
    if (page_id != NULL) {
        size_t raw = strlen(page_id);
        uint8_t plen = 0;
        memcpy(&plen, &raw, sizeof plen);
        module_refusal_view.route_ids.present = 1u;
        module_refusal_view.route_ids.count = 1u;
        module_refusal_view.route_ids.channel = FACEBOOK_CHANNEL_SLOT;
        module_refusal_view.route_ids.items[0].kind = EDITORIAL_ROUTE_ID_PAGE;
        module_refusal_view.route_ids.items[0].len = plen;
        memcpy(module_refusal_view.route_ids.items[0].value, page_id, plen);
    }
    bench_set_content(&module_refusal_view);
}

static void facebook_module_audit_expect_refusal(ctest_t *test, const outcall_go *event, uint32_t code) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    channels_done_arg done;
    CHECK(test, bench_step_go(event, NULL));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, result.http_status, 0);
    CHECK_EQ_U64(test, done.error_code, code);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
}

static outcall_answered facebook_module_audit_answer(uint64_t go_seq, const char *body) {
    outcall_answered answered;
    size_t body_len = strlen(body);
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.exchanged = 1;
    memcpy(&answered.body_bytes, &body_len, sizeof answered.body_bytes);
    return answered;
}

static unsigned char *facebook_module_audit_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    (void)out;
    if (len > sizeof module_refusal_output) return NULL;
    module_refusal_output_kind = kind;
    module_refusal_output_len = len;
    memset(module_refusal_output, 0, len);
    return module_refusal_output;
}

static void facebook_module_audit_commit(ev_out *out) {
    (void)out;
}

static void *facebook_module_audit_no_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    if (bytes != NULL) *bytes = 0;
    return NULL;
}

static void facebook_module_refusal_t_non_single_step_is_unsupported(ctest_t *test) {
    outcall_go container = facebook_module_audit_make_go(4, 1, CHANNELS_STEP_CONTAINER);
    outcall_go publish = facebook_module_audit_make_go(4, 1, CHANNELS_STEP_PUBLISH);
    CHECK(test, facebook_bench_open());
    facebook_module_audit_expect_refusal(test, &container, CHANNELS_REFUSE_UNSUPPORTED_OP);
    facebook_module_audit_expect_refusal(test, &publish, CHANNELS_REFUSE_UNSUPPORTED_OP);
}

static void facebook_module_refusal_t_missing_send_content_is_refused(ctest_t *test) {
    outcall_go send_go = facebook_module_audit_make_go(4, 1, CHANNELS_STEP_SINGLE);
    CHECK(test, facebook_bench_open());
    facebook_module_audit_expect_refusal(test, &send_go, CHANNELS_REFUSE_CONTENT_MISSING);
}

static void facebook_module_refusal_t_send_content_mismatch_is_refused(ctest_t *test) {
    outcall_go send_go = facebook_module_audit_make_go(4, 1, CHANNELS_STEP_SINGLE);
    CHECK(test, facebook_bench_open());
    facebook_module_audit_load_view(FX_PAGE_ID, "Approved show text", 1u);
    module_refusal_view.revision = 2u;
    bench_set_content(&module_refusal_view);
    facebook_module_audit_expect_refusal(test, &send_go, CHANNELS_REFUSE_CONTENT_MISSING);
    facebook_module_audit_load_view(FX_PAGE_ID, "Approved show text", 1u);
    module_refusal_view.channel = 3u;
    bench_set_content(&module_refusal_view);
    facebook_module_audit_expect_refusal(test, &send_go, CHANNELS_REFUSE_CONTENT_MISSING);
    facebook_module_audit_load_view(FX_PAGE_ID, "Approved show text", 1u);
    module_refusal_view.pub_id[0] = 0xABu;
    bench_set_content(&module_refusal_view);
    facebook_module_audit_expect_refusal(test, &send_go, CHANNELS_REFUSE_CONTENT_MISSING);
}

static void facebook_module_refusal_t_send_photo_without_url_is_refused(ctest_t *test) {
    outcall_go send_go = facebook_module_audit_make_go(4, 1, CHANNELS_STEP_SINGLE);
    CHECK(test, facebook_bench_open());
    facebook_module_audit_load_view(FX_PAGE_ID, "Approved show text", 1u);
    module_refusal_view.image_count = 1u;
    bench_set_content(&module_refusal_view);
    facebook_module_audit_expect_refusal(test, &send_go, CHANNELS_REFUSE_CONTENT_MISSING);
    facebook_module_audit_load_view(FX_PAGE_ID, "Approved show text", 1u);
    module_refusal_view.image_count = 1u;
    module_refusal_view.images[0].has_url = 1u;
    bench_set_content(&module_refusal_view);
    facebook_module_audit_expect_refusal(test, &send_go, CHANNELS_REFUSE_CONTENT_MISSING);
}

static void facebook_module_refusal_t_edit_without_content_is_refused(ctest_t *test) {
    outcall_go edit_go = facebook_module_audit_make_go(4, 2, CHANNELS_STEP_SINGLE);
    CHECK(test, facebook_bench_open());
    facebook_module_audit_expect_refusal(test, &edit_go, CHANNELS_REFUSE_CONTENT_MISSING);
    facebook_module_audit_load_view(FX_PAGE_ID, "Draft only", 0u);
    facebook_module_audit_expect_refusal(test, &edit_go, CHANNELS_REFUSE_CONTENT_MISSING);
    facebook_module_audit_load_view(FX_PAGE_ID, "Approved show text", 1u);
    module_refusal_view.revision = 2u;
    bench_set_content(&module_refusal_view);
    facebook_module_audit_expect_refusal(test, &edit_go, CHANNELS_REFUSE_CONTENT_MISSING);
}

static void facebook_module_refusal_t_delete_without_post_id_is_refused(ctest_t *test) {
    outcall_go delete_go = facebook_module_audit_make_go(4, 3, CHANNELS_STEP_SINGLE);
    CHECK(test, facebook_bench_open());
    facebook_module_audit_expect_refusal(test, &delete_go, CHANNELS_REFUSE_BAD_ROUTE);
}

static void facebook_module_refusal_t_empty_refusal_message_omits_text(ctest_t *test) {
    static const char err_body[] = "{\"error\":{\"message\":\"\",\"code\":100}}";
    uint64_t go_seq = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    channels_done_arg done;
    outcall_go send_go = facebook_module_audit_make_go(4, 1, CHANNELS_STEP_SINGLE);
    outcall_answered answered;
    CHECK(test, facebook_bench_open());
    facebook_module_audit_load_view(FX_PAGE_ID, "Approved show text", 1u);
    CHECK(test, bench_step_go(&send_go, &go_seq));
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 400;
    answered.exchanged = 1;
    answered.body_bytes = (uint32_t)(sizeof err_body - 1u);
    CHECK(test, bench_step_answered(&answered, core_str_from_cstr(err_body)));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, done.error_code, 100);
}

static void facebook_module_refusal_t_unknown_or_duplicate_answer_is_ignored(ctest_t *test) {
    uint64_t go_seq = 0;
    ev_head head;
    const unsigned char *payload = NULL;
    static outcall_result result;
    outcall_go send_go = facebook_module_audit_make_go(4, 1, CHANNELS_STEP_SINGLE);
    outcall_answered unknown = facebook_module_audit_answer(999, "{\"success\":true}");
    outcall_answered first;
    static outcall_answered duplicate;
    CHECK(test, facebook_bench_open());
    CHECK(test, bench_step_answered(&unknown, core_str_from_cstr("{\"success\":true}")));
    CHECK_EQ_U64(test, bench_out_count(), 0);
    facebook_module_audit_load_view(FX_PAGE_ID, "Approved show text", 1u);
    CHECK(test, bench_step_go(&send_go, &go_seq));
    first = facebook_module_audit_answer(go_seq, "{\"id\":\"100000000001_200\"}");
    duplicate = first;
    CHECK(test, bench_step_answered(&first, core_str_from_cstr("{\"id\":\"100000000001_200\"}")));
    CHECK_EQ_U64(test, bench_out_count(), 1);
    CHECK(test, bench_out_at(0, &head, &payload));
    memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, bench_step_answered(&duplicate, core_str_from_cstr("{\"id\":\"100000000001_200\"}")));
    CHECK_EQ_U64(test, bench_out_count(), 0);
}

static const ev_out_ops facebook_module_audit_out_ops = {
    .reserve = facebook_module_audit_reserve,
    .commit = facebook_module_audit_commit,
    .scratch = facebook_module_audit_no_scratch,
};

static void facebook_module_refusal_t_null_scratch_refuses_over_limit(ctest_t *test) {
    outcall_go go_event = facebook_module_audit_make_go(4, 1, CHANNELS_STEP_SINGLE);
    unsigned char payload[sizeof(outcall_go)];
    ev_view view;
    ev_head head;
    ev_out out;
    outcall_result result;
    channels_done_arg done;
    CHECK_EQ_U64(test, facebook_module.handlers[0].kind, CHANNELS_OUTCALL_GO);
    memset(&view, 0, sizeof view);
    memset(&head, 0, sizeof head);
    head.kind = CHANNELS_OUTCALL_GO;
    head.len = sizeof(outcall_go);
    head.seq = 55;
    memcpy(payload, &go_event, sizeof go_event);
    out = (ev_out){.ops = &facebook_module_audit_out_ops};
    facebook_module.handlers[0].handle(&view, &head, payload, &out);
    CHECK_EQ_U64(test, module_refusal_output_kind, CHANNELS_OUTCALL_RESULT);
    CHECK_EQ_U64(test, module_refusal_output_len, sizeof(outcall_result));
    memcpy(&result, module_refusal_output, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, result.go_seq, 55);
    CHECK_EQ_U64(test, done.error_code, CHANNELS_REFUSE_OVER_LIMIT);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
}

CTEST_SUITE("facebook_module_refusal",
            {"non_single_step_is_unsupported", facebook_module_refusal_t_non_single_step_is_unsupported},
            {"missing_send_content_is_refused", facebook_module_refusal_t_missing_send_content_is_refused},
            {"send_content_mismatch_is_refused", facebook_module_refusal_t_send_content_mismatch_is_refused},
            {"send_photo_without_url_is_refused",
             facebook_module_refusal_t_send_photo_without_url_is_refused},
            {"edit_without_content_is_refused", facebook_module_refusal_t_edit_without_content_is_refused},
            {"delete_without_post_id_is_refused", facebook_module_refusal_t_delete_without_post_id_is_refused},
            {"empty_refusal_message_omits_text",
             facebook_module_refusal_t_empty_refusal_message_omits_text},
            {"unknown_or_duplicate_answer_is_ignored",
             facebook_module_refusal_t_unknown_or_duplicate_answer_is_ignored},
            {"null_scratch_refuses_over_limit", facebook_module_refusal_t_null_scratch_refuses_over_limit})
