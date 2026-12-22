#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/base/core/buf.h"
#include "systems/desk/work/verify_client/tests/verify_client_bench.h"
#include "systems/desk/work/verify_client/verify_client.h"

typedef struct verify_client_test_piece {
    const char *ptr;
    size_t bytes;
} verify_client_test_piece;

typedef struct verify_client_test_piece_list {
    const verify_client_test_piece *items;
    uint32_t count;
} verify_client_test_piece_list;

static verify_client_bench test_bench;
static uint8_t test_frame_hash[WORK_HASH_BYTES];
static uint8_t test_field_hash[WORK_HASH_BYTES];
static char test_field_text[] = "Show 1";
static unsigned char test_frame_data[] = {0x89u, 0x50u, 0x4Eu, 0x47u, 0x0Du, 0x0Au, 0x1Au, 0x0Au, 0x11u, 0x22u};
static unsigned char test_expected[16384];
static unsigned char test_rooms[8192];
static uint32_t test_path_len;
static uint32_t test_auth_len;
static uint32_t test_body_len;
static uint32_t test_tail_len;

static const char test_expected_step_question[] =
    "{\"question\":\"screen_matches\",\"region\":[0,0,1280,800],\"answers\":[\"yes\",\"no\"],"
    "\"rule\":\"Answer the screen_matches question with one JSON object {\\\"answer\\\":\\\"yes\\\"} "
    "or {\\\"answer\\\":\\\"no\\\"} and nothing else.\"}";

static const char test_expected_preview_prefix[] =
    "{\"question\":\"preview_matches\",\"region\":[0,0,1280,800],\"answers\":[\"yes\",\"no\"],"
    "\"field\":\"title\",\"text\":\"";

static const char test_expected_preview_suffix[] =
    "\",\"rule\":\"Answer the preview_matches question with one JSON object {\\\"answer\\\":\\\"yes\\\"} "
    "or {\\\"answer\\\":\\\"no\\\"} and nothing else.\"}";

static bool verify_client_test_setup(const verify_client_codec *codec) {
    if (!verify_client_bench_open(&test_bench, codec)) return false;
    verify_client_bench_add_blob(&test_bench, test_frame_data, sizeof test_frame_data, test_frame_hash);
    verify_client_bench_add_blob(&test_bench, test_field_text, (uint32_t)strlen(test_field_text), test_field_hash);
    return true;
}

static bool verify_client_test_ask(uint32_t run_id, uint16_t step_index, uint8_t question_code) {
    verify_client_bench_ask_spec spec = {.run_id = run_id, .step_index = step_index,
                                         .question_code = question_code, .field_code = WORK_FIELD_NONE};
    memcpy(spec.frame_hash, test_frame_hash, WORK_HASH_BYTES);
    return verify_client_bench_ask(&test_bench, &spec);
}

static bool verify_client_test_preview(uint32_t run_id, uint16_t step_index, uint8_t field_code) {
    verify_client_bench_ask_spec spec = {.run_id = run_id, .step_index = step_index,
                                         .question_code = WORK_QID_PREVIEW_MATCHES, .field_code = field_code,
                                         .preview = 1u};
    memcpy(spec.frame_hash, test_frame_hash, WORK_HASH_BYTES);
    memcpy(spec.field_hash, test_field_hash, WORK_HASH_BYTES);
    return verify_client_bench_preview(&test_bench, &spec);
}

static bool verify_client_test_answer(uint64_t go_seq, const char *body, bool in_blob) {
    verify_client_bench_answer_spec spec = {.go_seq = go_seq, .body = body,
                                            .body_len = (uint32_t)strlen(body), .status = 200u,
                                            .outcome = 0u, .exchanged = 1u, .in_blob = in_blob ? 1u : 0u};
    return verify_client_bench_answered(&test_bench, &spec);
}

static bool verify_client_test_encode(unsigned char *room, uint32_t capacity, uint32_t *out_len,
                                      const verify_client_test_piece_list *list) {
    core_buf_t buffer;
    cred_writer writer = {0};
    if (!core_buf_init(&buffer, (char *)room, capacity)) return false;
    writer.out = &buffer;
    for (uint32_t index = 0u; index < list->count; index++) {
        const verify_client_test_piece *piece = &list->items[index];
        if (piece->bytes == 0u) continue;
        cred_put_literal(&writer, (core_str_t){piece->ptr, piece->bytes});
    }
    if (core_buf_overflow(&buffer) || writer.depth != 0u) return false;
    *out_len = (uint32_t)core_buf_len(&buffer);
    return true;
}

static bool verify_client_test_build_path(void) {
    verify_client_test_piece piece = {"/v1/question", 12u};
    verify_client_test_piece_list list = {.items = &piece, .count = 1u};
    return verify_client_test_encode(test_rooms, 256u, &test_path_len, &list);
}

static bool verify_client_test_build_auth(void) {
    core_buf_t buffer;
    cred_writer writer = {0};
    unsigned char *room = test_rooms + 256u;
    if (!core_buf_init(&buffer, (char *)room, 256u)) return false;
    writer.out = &buffer;
    cred_open(&writer, CRED_GROUP, 0u);
    cred_put_literal(&writer, core_str_from_cstr("Bearer "));
    cred_put_name(&writer, CRED_SECRET, core_str_from_cstr("DESK_VERIFIER_KEY"));
    cred_close(&writer);
    if (core_buf_overflow(&buffer) || writer.depth != 0u) return false;
    test_auth_len = (uint32_t)core_buf_len(&buffer);
    return true;
}

static bool verify_client_test_encode_body_piece(unsigned char *body, uint32_t *body_len,
                                                 const verify_client_test_piece *pieces, uint32_t count) {
    verify_client_test_piece_list list = {.items = pieces, .count = count};
    uint32_t chunk = 0u;
    if (!verify_client_test_encode(body + *body_len, 4096u - *body_len, &chunk, &list)) return false;
    *body_len += chunk;
    return true;
}

static bool verify_client_test_build_step_body(uint32_t *body_len, uint32_t *place) {
    unsigned char *body = test_rooms + 512u;
    verify_client_test_piece first[1] = {{"{\"frame\":\"", 10u}};
    verify_client_test_piece rest[3] = {
        {"\",\"question\":", 13u},
        {test_expected_step_question, sizeof test_expected_step_question - 1u},
        {"}", 1u}};
    *body_len = 0u;
    if (!verify_client_test_encode_body_piece(body, body_len, first, 1u)) return false;
    *place = *body_len;
    return verify_client_test_encode_body_piece(body, body_len, rest, 3u);
}

static bool verify_client_test_build_preview_body(uint32_t *body_len, uint32_t *places) {
    unsigned char *body = test_rooms + 512u;
    verify_client_test_piece first[1] = {{"{\"frame\":\"", 10u}};
    verify_client_test_piece middle[2] = {
        {"\",\"question\":", 13u},
        {test_expected_preview_prefix, sizeof test_expected_preview_prefix - 1u}};
    verify_client_test_piece ending[2] = {
        {test_expected_preview_suffix, sizeof test_expected_preview_suffix - 1u},
        {"}", 1u}};
    *body_len = 0u;
    if (!verify_client_test_encode_body_piece(body, body_len, first, 1u)) return false;
    places[0] = *body_len;
    if (!verify_client_test_encode_body_piece(body, body_len, middle, 2u)) return false;
    places[1] = *body_len;
    return verify_client_test_encode_body_piece(body, body_len, ending, 2u);
}

static uint32_t verify_client_test_copy_piece(unsigned char *tail, uint32_t offset,
                                              const void *source, uint32_t bytes) {
    if (bytes > 0u) memcpy(tail + offset, source, bytes);
    return offset + bytes;
}

static void verify_client_test_compose_tail(void) {
    unsigned char *tail = test_expected + sizeof(outcall_request_blobs);
    uint32_t offset = 0u;
    offset = verify_client_test_copy_piece(tail, offset, "POST", 4u);
    offset = verify_client_test_copy_piece(tail, offset, "verifier.test.example", 21u);
    offset = verify_client_test_copy_piece(tail, offset, test_rooms, test_path_len);
    offset = verify_client_test_copy_piece(tail, offset, "application/json", 16u);
    offset = verify_client_test_copy_piece(tail, offset, test_rooms + 256u, test_auth_len);
    offset = verify_client_test_copy_piece(tail, offset, test_rooms + 512u, test_body_len);
    test_tail_len = offset;
}

static bool verify_client_test_expected_tail(const outcall_request_blobs *fixed, bool preview) {
    uint32_t places[2] = {0u, 0u};
    if (!verify_client_test_build_path() || !verify_client_test_build_auth()) return false;
    if (preview) {
        if (!verify_client_test_build_preview_body(&test_body_len, places)) return false;
        if (places[0] != fixed->blob_place[0] || places[1] != fixed->blob_place[1]) return false;
    } else if (!verify_client_test_build_step_body(&test_body_len, &places[0])) {
        return false;
    } else if (places[0] != fixed->blob_place[0]) {
        return false;
    }
    verify_client_test_compose_tail();
    return true;
}

static void t_verify_client_pins_limits_and_state_size(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(verify_client_state), 28712);
    CHECK_EQ_U64(test, sizeof(verify_client_item), 168);
    CHECK_EQ_U64(test, sizeof(verify_client_pending), 128);
    CHECK_EQ_U64(test, sizeof(verify_client_run), 56);
    CHECK_EQ_U64(test, sizeof(verify_client_checks), 12328);
    CHECK_EQ_U64(test, sizeof(verify_client_controls), 14416);
    CHECK_EQ_U64(test, sizeof(verify_client_frame), 40);
    CHECK_EQ_U64(test, sizeof(verify_client_landmark_playbook), 40);
    CHECK_EQ_U64(test, sizeof(verify_client_landmark_request), 40);
    CHECK_EQ_U64(test, sizeof(verify_client_landmark), 368);
    CHECK_EQ_U64(test, sizeof(verify_client_arg), 56);
    CHECK_EQ_U64(test, VERIFY_CLIENT_SERVICE, 3);
    CHECK_EQ_U64(test, VERIFY_CLIENT_OPERATION, 1);
    CHECK_EQ_U64(test, VERIFY_CLIENT_QUEUE, 8);
    CHECK_EQ_U64(test, VERIFY_CLIENT_FRAME_MAX, 1048576);
    CHECK_EQ_U64(test, VERIFY_CLIENT_FIELD_MAX, 8192);
    CHECK_EQ_U64(test, VERIFY_CLIENT_SCRATCH_BYTES, 20736);
}

static void verify_client_test_check_step_fixed(ctest_t *test, const outcall_request_blobs *fixed,
                                                const ev_head *head, const unsigned char *payload) {
    CHECK_EQ_U64(test, fixed->blob_count, 1);
    CHECK_EQ_U64(test, fixed->blob_encoding[0], OUTCALL_BLOB_ENC_BASE64);
    CHECK_EQ_U64(test, fixed->blob_bytes[0], sizeof test_frame_data);
    CHECK_EQ_MEM(test, fixed->blob_hash, WORK_HASH_BYTES, test_frame_hash, WORK_HASH_BYTES);
    CHECK_EQ_U64(test, fixed->answer_max, 1024);
    CHECK(test, verify_client_test_expected_tail(fixed, false));
    CHECK_EQ_U64(test, head->len, sizeof *fixed + test_tail_len);
    CHECK_EQ_MEM(test, payload, head->len, test_expected, head->len);
}

static void verify_client_test_step_request(ctest_t *test, outcall_request_blobs *fixed) {
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, verify_client_bench_find_last(&test_bench, WORK_OUTCALL_REQUEST_BLOBS, &head, &payload));
    if (payload == NULL) return;
    memcpy(fixed, payload, sizeof *fixed);
    memcpy(test_expected, payload, sizeof *fixed);
    verify_client_test_check_step_fixed(test, fixed, &head, payload);
    CHECK(test, !verify_client_bench_outputs_contain(&test_bench, test_frame_data, sizeof test_frame_data));
}

static void verify_client_test_step_replied(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    const work_verify_replied *replied;
    CHECK(test, verify_client_bench_find_last(&test_bench, WORK_VERIFY_REPLIED, &head, &payload));
    if (payload == NULL) return;
    replied = (const work_verify_replied *)payload;
    CHECK_EQ_U64(test, replied->run_id, 7);
    CHECK_EQ_U64(test, replied->step_index, 2);
    CHECK_EQ_U64(test, replied->question_code, WORK_QID_SCREEN_MATCHES);
    CHECK_EQ_U64(test, replied->question_kind, WORK_QKIND_STEP);
    CHECK_EQ_U64(test, replied->answer_code, WORK_VERIFY_YES);
    CHECK_EQ_MEM(test, replied->frame_hash, WORK_HASH_BYTES, test_frame_hash, WORK_HASH_BYTES);
}

static void verify_client_test_step_usage(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    const work_verify_usage *usage;
    CHECK(test, verify_client_bench_find_last(&test_bench, WORK_VERIFY_USAGE, &head, &payload));
    if (payload == NULL) return;
    usage = (const work_verify_usage *)payload;
    CHECK_EQ_U64(test, usage->tokens_in, 12);
    CHECK_EQ_U64(test, usage->tokens_out, 5);
    CHECK_EQ_U64(test, usage->answer_code, WORK_VERIFY_YES);
    CHECK_EQ_U64(test, usage->run_id, 7);
}

static void t_verify_client_step_question_request_and_answer_usage(ctest_t *test) {
    const char *answer_body = "in=12 out=5 refused=0\n{\"answer\":\"yes\"}";
    outcall_request_blobs fixed;
    CHECK(test, verify_client_test_setup(verify_client_bench_scripted_codec()));
    CHECK(test, verify_client_test_ask(7u, 2u, WORK_QID_SCREEN_MATCHES));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&test_bench, WORK_OUTCALL_WANT), 1);
    CHECK(test, verify_client_bench_tick(&test_bench, 0u));
    verify_client_test_step_request(test, &fixed);
    CHECK(test, verify_client_test_answer(fixed.go_seq, answer_body, false));
    verify_client_test_step_replied(test);
    verify_client_test_step_usage(test);
    CHECK(test, !verify_client_bench_outputs_contain(&test_bench, "{\"answer\":\"yes\"}", 16u));
}

static void verify_client_test_check_preview_fixed(ctest_t *test, const outcall_request_blobs *fixed) {
    CHECK_EQ_U64(test, fixed->blob_count, 2);
    CHECK_EQ_U64(test, fixed->blob_encoding[0], OUTCALL_BLOB_ENC_BASE64);
    CHECK_EQ_U64(test, fixed->blob_encoding[1], OUTCALL_BLOB_ENC_JSON_STRING);
    CHECK_EQ_U64(test, fixed->blob_bytes[0], sizeof test_frame_data);
    CHECK_EQ_U64(test, fixed->blob_bytes[1], strlen(test_field_text));
    CHECK_EQ_MEM(test, fixed->blob_hash, WORK_HASH_BYTES, test_frame_hash, WORK_HASH_BYTES);
    CHECK_EQ_MEM(test, fixed->blob_hash + WORK_HASH_BYTES, WORK_HASH_BYTES, test_field_hash, WORK_HASH_BYTES);
    CHECK(test, verify_client_test_expected_tail(fixed, true));
}

static void verify_client_test_preview_reply(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    const work_verify_replied *replied;
    CHECK(test, verify_client_bench_find_last(&test_bench, WORK_VERIFY_REPLIED, &head, &payload));
    if (payload == NULL) return;
    replied = (const work_verify_replied *)payload;
    CHECK_EQ_U64(test, replied->question_kind, WORK_QKIND_PREVIEW);
    CHECK_EQ_U64(test, replied->question_code, WORK_QID_PREVIEW_MATCHES);
    CHECK_EQ_U64(test, replied->answer_code, WORK_VERIFY_YES);
}

static void t_verify_client_preview_question_uses_field_blob_part(ctest_t *test) {
    const char *answer_body = "in=21 out=3 refused=0\n{\"answer\":\"yes\"}";
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request_blobs fixed;
    CHECK(test, verify_client_test_setup(verify_client_bench_scripted_codec()));
    CHECK(test, verify_client_test_preview(9u, 4u, WORK_FIELD_TITLE));
    CHECK(test, verify_client_bench_tick(&test_bench, 0u));
    CHECK(test, verify_client_bench_find_last(&test_bench, WORK_OUTCALL_REQUEST_BLOBS, &head, &payload));
    memcpy(&fixed, payload, sizeof fixed);
    memcpy(test_expected, payload, sizeof fixed);
    verify_client_test_check_preview_fixed(test, &fixed);
    CHECK_EQ_U64(test, head.len, sizeof fixed + test_tail_len);
    CHECK_EQ_MEM(test, payload, head.len, test_expected, head.len);
    CHECK(test, verify_client_test_answer(fixed.go_seq, answer_body, false));
    verify_client_test_preview_reply(test);
}

static void verify_client_test_readback_reply(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    const work_verify_replied *replied;
    CHECK(test, verify_client_bench_find_last(&test_bench, WORK_VERIFY_REPLIED, &head, &payload));
    if (payload == NULL) return;
    replied = (const work_verify_replied *)payload;
    CHECK_EQ_U64(test, replied->question_kind, WORK_QKIND_READBACK);
    CHECK_EQ_U64(test, replied->question_code, WORK_QID_READBACK_OUTCOME);
    CHECK_EQ_U64(test, replied->answer_code, WORK_VERIFY_PRESENT);
}

static void t_verify_client_readback_question_answers_present(ctest_t *test) {
    const char *answer_body = "in=4 out=2 refused=0\n{\"answer\":\"present\"}";
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_request_blobs fixed;
    CHECK(test, verify_client_test_setup(verify_client_bench_scripted_codec()));
    CHECK(test, verify_client_test_ask(11u, 5u, WORK_QID_READBACK_OUTCOME));
    CHECK(test, verify_client_bench_tick(&test_bench, 0u));
    CHECK(test, verify_client_bench_find_last(&test_bench, WORK_OUTCALL_REQUEST_BLOBS, &head, &payload));
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.blob_count, 1);
    CHECK(test, verify_client_test_answer(fixed.go_seq, answer_body, false));
    verify_client_test_readback_reply(test);
}

static void t_verify_client_no_codec_emits_no_outside_call(ctest_t *test) {
    CHECK(test, verify_client_test_setup(NULL));
    CHECK(test, verify_client_test_ask(3u, 1u, WORK_QID_NO_BLOCKER));
    CHECK_EQ_U64(test, verify_client_bench_output_count(&test_bench), 0);
    CHECK(test, verify_client_bench_tick(&test_bench, 0u));
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&test_bench, WORK_OUTCALL_REQUEST_BLOBS), 0);
    CHECK_EQ_U64(test, verify_client_bench_count_kind(&test_bench, WORK_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, verify_client_bench_state(&test_bench)->items[0].used, 0);
}

CTEST_SUITE("verify_client",
            {"verify_client_pins_limits_and_state_size", t_verify_client_pins_limits_and_state_size},
            {"verify_client_step_question_request_and_answer_usage",
             t_verify_client_step_question_request_and_answer_usage},
            {"verify_client_preview_question_uses_field_blob_part",
             t_verify_client_preview_question_uses_field_blob_part},
            {"verify_client_readback_question_answers_present",
             t_verify_client_readback_question_answers_present},
            {"verify_client_no_codec_emits_no_outside_call", t_verify_client_no_codec_emits_no_outside_call})
