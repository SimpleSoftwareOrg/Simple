#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"

static bool take_result(outcall_result *result) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (tg_bench_outputs() != 1 || !tg_bench_output(0, &head, &payload)) return false;
    if (head.kind != CHANNELS_OUTCALL_RESULT || head.len != sizeof *result) return false;
    memcpy(result, payload, sizeof *result);
    return true;
}

static posting_content_view mod_content;
static char mod_text[EDITORIAL_TEXT_MAX];

static void t_module_send_photo_go_and_answer_round_trip(ctest_t *test) {
    outcall_go go_ev = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    ev_head req_head;
    const unsigned char *req_payload = NULL;
    outcall_answered ans;
    outcall_result result;
    channels_done_arg done;
    tg_bench_default_content(&mod_content, mod_text);
    tg_bench_set_photo(&mod_content, tg_fx_photo_url);
    CHECK(test, tg_bench_open());
    tg_bench_set_content(&mod_content);
    CHECK(test, tg_bench_send_go(&go_ev));
    CHECK_EQ_U64(test, tg_bench_outputs(), 1);
    CHECK(test, tg_bench_output(0, &req_head, &req_payload));
    CHECK_EQ_U64(test, req_head.kind, CHANNELS_OUTCALL_REQUEST);
    ans = tg_bench_make_answered(req_head.cause, 200u, 0u, 1u);
    ans.body_bytes = strlen(tg_fx_send_photo_ok) & UINT32_MAX;
    CHECK(test, tg_bench_send_answered(&ans, core_str_from_cstr(tg_fx_send_photo_ok)));
    CHECK(test, take_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK(test, tg_bench_str_is((core_str_t){done.remote_id, done.remote_id_bytes}, "-1009998887776:43"));
}

static void t_module_edit_not_modified_preserves_ref_from_go_table(ctest_t *test) {
    outcall_go go_ev = tg_bench_make_go(CHANNELS_OP_EDIT, "-1009998887776:42");
    ev_head req_head;
    const unsigned char *req_payload = NULL;
    outcall_answered ans;
    outcall_result result;
    channels_done_arg done;
    CHECK(test, tg_bench_open());
    CHECK(test, tg_bench_send_go(&go_ev));
    CHECK(test, tg_bench_output(0, &req_head, &req_payload));
    ans = tg_bench_make_answered(req_head.cause, 400u, 0u, 1u);
    ans.body_bytes = (uint32_t)strlen(tg_fx_err_400_not_mod);
    CHECK(test, tg_bench_send_answered(&ans, core_str_from_cstr(tg_fx_err_400_not_mod)));
    CHECK(test, take_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK(test, tg_bench_str_is((core_str_t){done.remote_id, done.remote_id_bytes}, "-1009998887776:42"));
}

static void t_module_delete_ok_preserves_ref_from_go_table(ctest_t *test) {
    outcall_go go_ev = tg_bench_make_go(CHANNELS_OP_DELETE, "-1009998887776:42");
    ev_head req_head;
    const unsigned char *req_payload = NULL;
    outcall_answered ans;
    outcall_result result;
    channels_done_arg done;
    CHECK(test, tg_bench_open());
    CHECK(test, tg_bench_send_go(&go_ev));
    CHECK(test, tg_bench_output(0, &req_head, &req_payload));
    ans = tg_bench_make_answered(req_head.cause, 200u, 0u, 1u);
    ans.body_bytes = (uint32_t)strlen(tg_fx_delete_ok);
    CHECK(test, tg_bench_send_answered(&ans, core_str_from_cstr(tg_fx_delete_ok)));
    CHECK(test, take_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK(test, tg_bench_str_is((core_str_t){done.remote_id, done.remote_id_bytes}, "-1009998887776:42"));
}

static void t_module_check_go_emits_not_supported_refusal(ctest_t *test) {
    outcall_go go_ev = tg_bench_make_go(CHANNELS_OP_CHECK, "42");
    outcall_result result;
    channels_done_arg done;
    CHECK(test, tg_bench_open());
    CHECK(test, tg_bench_send_go(&go_ev));
    CHECK(test, take_result(&result));
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, result.exchanged, 0);
    memcpy(&done, result.done_arg, sizeof done);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_NOT_SENT);
    CHECK_EQ_U64(test, done.error_code, 1);
}

static void t_module_refusal_emits_refusal_text_before_result(ctest_t *test) {
    outcall_go go_ev = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_answered ans;
    channels_refusal_text ref;
    outcall_result result;
    CHECK(test, tg_bench_open());
    CHECK(test, tg_bench_send_go(&go_ev));
    CHECK(test, tg_bench_output(0, &head, &payload));
    ans = tg_bench_make_answered(head.cause, 400u, 0u, 1u);
    ans.body_bytes = (uint32_t)strlen(tg_fx_err_400_entities);
    CHECK(test, tg_bench_send_answered(&ans, core_str_from_cstr(tg_fx_err_400_entities)));
    CHECK_EQ_U64(test, tg_bench_outputs(), 2);
    CHECK(test, tg_bench_output(0, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_REFUSAL_TEXT);
    memcpy(&ref, payload, sizeof ref);
    CHECK_EQ_U64(test, ref.http_status, 400);
    CHECK_EQ_U64(test, ref.channel, CHANNELS_SLOT_BOT);
    CHECK(test, tg_bench_str_is((core_str_t){(const char *)(payload + sizeof ref), ref.text_bytes},
                                "Bad Request: message text is invalid"));
    CHECK(test, tg_bench_output(1, &head, &payload));
    CHECK_EQ_U64(test, head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_REFUSED);
}

static void t_module_ignores_other_service_go(ctest_t *test) {
    outcall_go go_ev = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    go_ev.service = CHANNELS_SERVICE_BROADCAST;
    CHECK(test, tg_bench_open());
    CHECK(test, tg_bench_send_go(&go_ev));
    CHECK_EQ_U64(test, tg_bench_outputs(), 0);
}

static void t_module_unknown_go_seq_and_duplicate_ignored(ctest_t *test) {
    outcall_go go_ev = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    ev_head req_head;
    const unsigned char *req_payload = NULL;
    outcall_answered ans;
    outcall_answered stray = tg_bench_make_answered(999u, 200u, 0u, 1u);
    CHECK(test, tg_bench_open());
    stray.body_bytes = (uint32_t)strlen(tg_fx_send_msg_ok);
    CHECK(test, tg_bench_send_answered(&stray, core_str_from_cstr(tg_fx_send_msg_ok)));
    CHECK_EQ_U64(test, tg_bench_outputs(), 0);
    CHECK(test, tg_bench_send_go(&go_ev));
    CHECK(test, tg_bench_output(0, &req_head, &req_payload));
    ans = tg_bench_make_answered(req_head.cause, 200u, 0u, 1u);
    ans.body_bytes = (uint32_t)strlen(tg_fx_send_msg_ok);
    CHECK(test, tg_bench_send_answered(&ans, core_str_from_cstr(tg_fx_send_msg_ok)));
    CHECK_EQ_U64(test, tg_bench_outputs(), 1);
    CHECK(test, tg_bench_send_answered(&ans, core_str_from_cstr(tg_fx_send_msg_ok)));
    CHECK_EQ_U64(test, tg_bench_outputs(), 0);
}

static void t_module_restart_clears_go_table(ctest_t *test) {
    outcall_go go_ev = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    ev_head req_head;
    const unsigned char *req_payload = NULL;
    outcall_answered ans;
    CHECK(test, tg_bench_open());
    CHECK(test, tg_bench_send_go(&go_ev));
    CHECK(test, tg_bench_output(0, &req_head, &req_payload));
    CHECK(test, tg_bench_start(2u));
    ans = tg_bench_make_answered(req_head.cause, 200u, 0u, 1u);
    ans.body_bytes = (uint32_t)strlen(tg_fx_send_msg_ok);
    CHECK(test, tg_bench_send_answered(&ans, core_str_from_cstr(tg_fx_send_msg_ok)));
    CHECK_EQ_U64(test, tg_bench_outputs(), 0);
}

static void t_telegram_module_answer_without_url_emits_no_address(ctest_t *test) {
    outcall_go go_ev = tg_bench_make_go(CHANNELS_OP_SEND, NULL);
    ev_head req_head;
    const unsigned char *req_payload = NULL;
    ev_head answer_head;
    const unsigned char *answer_payload = NULL;
    outcall_answered ans;
    outcall_result result;
    CHECK(test, tg_bench_open());
    CHECK(test, tg_bench_send_go(&go_ev));
    CHECK(test, tg_bench_output(0, &req_head, &req_payload));
    ans = tg_bench_make_answered(req_head.cause, 200u, 0u, 1u);
    ans.body_bytes = (uint32_t)strlen(tg_fx_send_msg_ok);
    CHECK(test, tg_bench_send_answered(&ans, core_str_from_cstr(tg_fx_send_msg_ok)));
    CHECK_EQ_U64(test, tg_bench_outputs(), 1);
    CHECK(test, tg_bench_output(0, &answer_head, &answer_payload));
    CHECK_EQ_U64(test, answer_head.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, answer_payload, sizeof result);
    CHECK_EQ_U64(test, result.outcome, OUTCALL_OUTCOME_OK);
}

CTEST_SUITE("telegram_module",
            {"module_send_photo_go_and_answer_round_trip", t_module_send_photo_go_and_answer_round_trip},
            {"module_edit_not_modified_preserves_ref_from_go_table",
             t_module_edit_not_modified_preserves_ref_from_go_table},
            {"module_delete_ok_preserves_ref_from_go_table", t_module_delete_ok_preserves_ref_from_go_table},
            {"module_check_go_emits_not_supported_refusal", t_module_check_go_emits_not_supported_refusal},
            {"module_refusal_emits_refusal_text_before_result", t_module_refusal_emits_refusal_text_before_result},
            {"module_ignores_other_service_go", t_module_ignores_other_service_go},
            {"module_unknown_go_seq_and_duplicate_ignored", t_module_unknown_go_seq_and_duplicate_ignored},
            {"module_restart_clears_go_table", t_module_restart_clears_go_table},
            {"module_answer_without_url_emits_no_address", t_telegram_module_answer_without_url_emits_no_address})
