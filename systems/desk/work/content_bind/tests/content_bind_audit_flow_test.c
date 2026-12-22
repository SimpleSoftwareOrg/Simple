#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/desk/work/content_bind/content_bind.h"

void content_bind_audit_open(ctest_t *test);
void content_bind_audit_prime(ctest_t *test);
void content_bind_audit_start(ctest_t *test);
void content_bind_audit_open_text(ctest_t *test, const char *job_text, uint32_t job_len);
void content_bind_audit_open_image_staged(ctest_t *test);
void content_bind_audit_seed_job(work_club_job_content *job, uint32_t text_len);
evtest_rc content_bind_audit_try_job(const work_club_job_content *job, const work_club_image_ref *image);
void content_bind_audit_step_job(ctest_t *test, const work_club_job_content *job, const work_club_image_ref *image);
void content_bind_audit_step_go(ctest_t *test, uint16_t service, uint16_t operation, uint32_t call);
void content_bind_audit_wait(ctest_t *test);
void content_bind_audit_snapshot(void);
void content_bind_audit_state_same(ctest_t *test);
void content_bind_audit_load_result(ctest_t *test);
const outcall_result *content_bind_audit_result(void);
const content_bind_state *content_bind_audit_state(void);
evtest_kit *content_bind_audit_kit(void);
bool content_bind_audit_find_kind(uint16_t kind, ev_head *out_head, const unsigned char **out_payload);
void content_bind_audit_expect_count(ctest_t *test, uint16_t kind, uint64_t expected);
void content_bind_audit_check_job_fail(ctest_t *test, uint8_t expected_code, uint8_t expected_slot);
void content_bind_audit_check_fail_detail(ctest_t *test, uint8_t expected_code, uint8_t expected_slot);
void content_bind_audit_check_idle(ctest_t *test);
bool content_bind_audit_contains_argument(const unsigned char *body, uint32_t body_len, const char *name, const char *value);

typedef struct content_bind_audit_flow_config {
    const char *host;
    uint32_t host_len;
    const char *path;
    uint32_t path_len;
    const char *secret;
    uint32_t secret_len;
} content_bind_audit_flow_config;

static void content_bind_audit_flow_fold_config(ctest_t *test, const content_bind_audit_flow_config *spec) {
    static unsigned char buffer[sizeof(work_club_config_set) + WORK_CLUB_CONFIG_TAIL_MAX];
    work_club_config_set header = {.host_bytes = (uint16_t)spec->host_len, .path_bytes = (uint16_t)spec->path_len,
                                   .secret_name_bytes = (uint16_t)spec->secret_len, .budget_ms = 5000u};
    uint32_t total = (uint32_t)(sizeof header + spec->host_len + spec->path_len + spec->secret_len);
    memcpy(buffer, &header, sizeof header);
    memcpy(buffer + sizeof header, spec->host, spec->host_len);
    memcpy(buffer + sizeof header + spec->host_len, spec->path, spec->path_len);
    memcpy(buffer + sizeof header + spec->host_len + spec->path_len, spec->secret, spec->secret_len);
    CHECK_EQ_I64(test, evtest_kit_fold(content_bind_audit_kit(),
        &(evtest_event){WORK_CLUB_CONFIG_SET, total, buffer, 1000000, true}), EVTEST_OK);
}

static void content_bind_audit_flow_hex(const uint8_t *bytes, size_t count, char *text);
static void content_bind_audit_flow_text_hex(const char *text, size_t count, char *out) {
    uint8_t digest[32];
    if (!sha256_of(text, count, digest)) {
        out[0] = '\0';
        return;
    }
    content_bind_audit_flow_hex(digest, 32u, out);
}

static void content_bind_audit_flow_hex(const uint8_t *bytes, size_t count, char *text) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0u; index < count; index++) {
        text[index * 2u] = digits[(bytes[index] >> 4u) & 0x0Fu];
        text[index * 2u + 1u] = digits[bytes[index] & 0x0Fu];
    }
    text[count * 2u] = '\0';
}

static void t_content_bind_audit_flow_precheck_no_blobs_bad_content(ctest_t *test) {
    work_club_job_content job;
    content_bind_audit_seed_job(&job, 0u);
    job.has_text_blob = 0u;
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_snapshot();
    content_bind_audit_step_job(test, &job, NULL);
    content_bind_audit_check_job_fail(test, WORK_FAIL_BAD_CONTENT, 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_precheck_text_missing_hash(ctest_t *test) {
    work_club_job_content job;
    content_bind_audit_seed_job(&job, 8u);
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_snapshot();
    content_bind_audit_step_job(test, &job, NULL);
    content_bind_audit_check_job_fail(test, WORK_FAIL_BAD_CONTENT, 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_precheck_text_missing_length(ctest_t *test) {
    work_club_job_content job;
    content_bind_audit_seed_job(&job, 0u);
    job.text_blob_hash[0] = 7u;
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_snapshot();
    content_bind_audit_step_job(test, &job, NULL);
    content_bind_audit_check_job_fail(test, WORK_FAIL_BAD_CONTENT, 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_precheck_image_missing_hash(ctest_t *test) {
    work_club_job_content job;
    work_club_image_ref image = {.byte_len = 1u};
    content_bind_audit_seed_job(&job, 0u);
    job.has_text_blob = 0u;
    job.image_count = 1u;
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_snapshot();
    content_bind_audit_step_job(test, &job, &image);
    content_bind_audit_check_job_fail(test, WORK_FAIL_BAD_CONTENT, 1u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_precheck_image_zero_length_bad_content(ctest_t *test) {
    work_club_job_content job;
    work_club_image_ref image = {.byte_len = 0u};
    content_bind_audit_seed_job(&job, 0u);
    job.has_text_blob = 0u;
    job.image_count = 1u;
    image.blob_hash[0] = 9u;
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_snapshot();
    content_bind_audit_step_job(test, &job, &image);
    content_bind_audit_check_job_fail(test, WORK_FAIL_BAD_CONTENT, 1u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_precheck_text_over_limit_too_large(ctest_t *test) {
    work_club_job_content job;
    content_bind_audit_seed_job(&job, 8193u);
    job.text_blob_hash[0] = 7u;
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_snapshot();
    content_bind_audit_step_job(test, &job, NULL);
    content_bind_audit_check_job_fail(test, WORK_FAIL_BLOB_TOO_LARGE, 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_image_at_limit_accepted(ctest_t *test) {
    work_club_job_content job;
    work_club_image_ref image = {.byte_len = 1048576u};
    content_bind_audit_seed_job(&job, 0u);
    job.has_text_blob = 0u;
    job.image_count = 1u;
    image.blob_hash[0] = 9u;
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_step_job(test, &job, &image);
    content_bind_audit_expect_count(test, WORK_CLUB_FAIL_DETAIL, 0u);
    CHECK(test, cbind_has_job(content_bind_audit_state()));
    CHECK_EQ_U64(test, cbind_phase(content_bind_audit_state()), CBIND_PHASE_FETCHING);
    CHECK_EQ_U64(test, cbind_fetch_slot(content_bind_audit_state()), 1u);
}

static void t_content_bind_audit_flow_job_commit_zero_ignored(ctest_t *test) {
    work_club_job_content job;
    content_bind_audit_seed_job(&job, 14u);
    job.committed = 0u;
    job.text_blob_hash[0] = 5u;
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_snapshot();
    content_bind_audit_step_job(test, &job, NULL);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_job_zero_job_id_ignored(ctest_t *test) {
    work_club_job_content job;
    content_bind_audit_seed_job(&job, 14u);
    memset(job.job_id, 0, sizeof job.job_id);
    job.text_blob_hash[0] = 5u;
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_snapshot();
    content_bind_audit_step_job(test, &job, NULL);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_job_zero_pub_id_ignored(ctest_t *test) {
    work_club_job_content job;
    content_bind_audit_seed_job(&job, 14u);
    memset(job.pub_id, 0, sizeof job.pub_id);
    job.text_blob_hash[0] = 5u;
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_snapshot();
    content_bind_audit_step_job(test, &job, NULL);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_job_second_while_held_ignored(ctest_t *test) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    work_club_job_content job;
    content_bind_audit_seed_job(&job, 14u);
    job.job_id[0] = 9u;
    job.text_blob_hash[0] = 5u;
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_snapshot();
    content_bind_audit_step_job(test, &job, NULL);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_config_bad_host_ignored(ctest_t *test) {
    content_bind_audit_flow_config spec = {.host = "bad host", .host_len = 8u, .path = "/mcp", .path_len = 4u,
                                           .secret = "TOKEN", .secret_len = 5u};
    content_bind_audit_start(test);
    content_bind_audit_snapshot();
    content_bind_audit_flow_fold_config(test, &spec);
    content_bind_audit_state_same(test);
    CHECK_EQ_U64(test, content_bind_audit_state()->config.configured, 0u);
}

static void t_content_bind_audit_flow_config_path_no_slash_ignored(ctest_t *test) {
    content_bind_audit_flow_config spec = {.host = "club.example", .host_len = 12u, .path = "mcp", .path_len = 3u,
                                           .secret = "TOKEN", .secret_len = 5u};
    content_bind_audit_start(test);
    content_bind_audit_snapshot();
    content_bind_audit_flow_fold_config(test, &spec);
    content_bind_audit_state_same(test);
    CHECK_EQ_U64(test, content_bind_audit_state()->config.configured, 0u);
}

static void t_content_bind_audit_flow_config_bad_secret_ignored(ctest_t *test) {
    content_bind_audit_flow_config spec = {.host = "club.example", .host_len = 12u, .path = "/mcp", .path_len = 4u,
                                           .secret = "bad secret!", .secret_len = 11u};
    content_bind_audit_start(test);
    content_bind_audit_snapshot();
    content_bind_audit_flow_fold_config(test, &spec);
    content_bind_audit_state_same(test);
    CHECK_EQ_U64(test, content_bind_audit_state()->config.configured, 0u);
}

static void t_content_bind_audit_flow_go_not_configured_refused(ctest_t *test) {
    content_bind_audit_open(test);
    content_bind_audit_step_go(test, 2u, 1u, 1u);
    content_bind_audit_expect_count(test, WORK_OUTCALL_REQUEST_HEADERS, 0u);
    content_bind_audit_expect_count(test, WORK_OUTCALL_RESULT, 1u);
    content_bind_audit_load_result(test);
    CHECK_EQ_U64(test, content_bind_audit_result()->outcome, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK_EQ_U64(test, content_bind_audit_result()->exchanged, 0u);
}

static void t_content_bind_audit_flow_go_no_job_refused(ctest_t *test) {
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_step_go(test, 2u, 1u, 1u);
    content_bind_audit_expect_count(test, WORK_OUTCALL_REQUEST_HEADERS, 0u);
    content_bind_audit_expect_count(test, WORK_OUTCALL_RESULT, 1u);
    content_bind_audit_load_result(test);
    CHECK_EQ_U64(test, content_bind_audit_result()->outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, content_bind_audit_result()->exchanged, 0u);
}

static void t_content_bind_audit_flow_go_wrong_service_ignored(ctest_t *test) {
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_snapshot();
    content_bind_audit_step_go(test, 3u, 1u, 1u);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_go_wrong_operation_ignored(ctest_t *test) {
    work_club_job_content job;
    content_bind_audit_seed_job(&job, 14u);
    job.text_blob_hash[0] = 5u;
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_step_job(test, &job, NULL);
    content_bind_audit_snapshot();
    content_bind_audit_step_go(test, 2u, 2u, 1u);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_go_expected_blob_refused(ctest_t *test) {
    static content_bind_state preset;
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    memcpy(&preset, content_bind_audit_state(), sizeof preset);
    preset.has_job = 1u;
    preset.phase = CBIND_PHASE_FETCHING;
    preset.fetch_slot = 2u;
    preset.job.image_count = 1u;
    preset.job.has_text_blob = 0u;
    CHECK_EQ_I64(test, evtest_kit_preset(content_bind_audit_kit(),
        "work.content_bind", &preset, sizeof preset), EVTEST_OK);
    content_bind_audit_step_go(test, 2u, 1u, 1u);
    content_bind_audit_expect_count(test, WORK_OUTCALL_REQUEST_HEADERS, 0u);
    content_bind_audit_expect_count(test, WORK_OUTCALL_RESULT, 1u);
    content_bind_audit_load_result(test);
    CHECK_EQ_U64(test, content_bind_audit_result()->outcome, OUTCALL_OUTCOME_REFUSED);
}

static void t_content_bind_audit_flow_request_arguments_lowercase_hex(ctest_t *test) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    static const uint8_t job_id_bytes[16] = {0x01u, 0x23u, 0x45u, 0x67u, 0x89u, 0xABu, 0xCDu, 0xEFu,
                                             0xFEu, 0xDCu, 0xBAu, 0x98u, 0x76u, 0x54u, 0x32u, 0x10u};
    static const char job_id_hex[] = "0123456789abcdeffedcba9876543210";
    const unsigned char *payload = NULL;
    ev_head head;
    outcall_request_headers request;
    const unsigned char *body_pointer;
    char expected_hash[65];
    work_club_job_content job;
    content_bind_audit_seed_job(&job, (uint32_t)(sizeof ok_text - 1u));
    memcpy(job.job_id, job_id_bytes, sizeof job.job_id);
    CHECK(test, sha256_of(ok_text, sizeof ok_text - 1u, job.text_blob_hash));
    content_bind_audit_open(test);
    content_bind_audit_prime(test);
    content_bind_audit_step_job(test, &job, NULL);
    content_bind_audit_wait(test);
    CHECK(test, content_bind_audit_find_kind(WORK_OUTCALL_REQUEST_HEADERS, &head, &payload));
    if (payload == NULL) return;
    memcpy(&request, payload, sizeof request);
    body_pointer = payload + sizeof request + request.method_bytes + request.host_bytes + request.path_bytes +
                   request.type_bytes + request.auth_bytes + request.capture_bytes;
    content_bind_audit_flow_text_hex(ok_text, sizeof ok_text - 1u, expected_hash);
    CHECK_EQ_U64(test, sizeof job_id_hex - 1u, 32u);
    CHECK_EQ_U64(test, sizeof expected_hash - 1u, 64u);
    CHECK(test, content_bind_audit_contains_argument(body_pointer, request.body_bytes, "job_id", job_id_hex));
    CHECK(test, content_bind_audit_contains_argument(body_pointer, request.body_bytes, "hash", expected_hash));
}

static void t_content_bind_audit_flow_image_staged_failure(ctest_t *test) {
    work_media_staged staged = {.job_id = {3u}, .lease_seq = 9u, .succeeded = 0u, .image_count = 1u, .reason = 1u};
    content_bind_audit_open_image_staged(test);
    CHECK_EQ_U64(test, cbind_phase(content_bind_audit_state()), CBIND_PHASE_STAGING);
    CHECK_EQ_I64(test, evtest_kit_step(content_bind_audit_kit(),
        &(evtest_event){WORK_MEDIA_STAGED, sizeof staged, &staged, 5000000, true}), EVTEST_OK);
    content_bind_audit_expect_count(test, WORK_CLUB_FAIL_DETAIL, 1u);
    content_bind_audit_expect_count(test, WORK_RUN_WANTED, 0u);
    content_bind_audit_check_fail_detail(test, WORK_FAIL_MEDIA_STAGE, 0u);
    content_bind_audit_check_idle(test);
    CHECK_EQ_U64(test, content_bind_audit_state()->stored_image_mask, 0u);
    CHECK(test, content_bind_audit_state()->stored_image_envelope[0][0] == 0u);
}

static void t_content_bind_audit_flow_image_staged_count_mismatch_failure(ctest_t *test) {
    work_media_staged staged = {.job_id = {3u}, .lease_seq = 9u, .succeeded = 1u, .image_count = 0u};
    content_bind_audit_open_image_staged(test);
    CHECK_EQ_I64(test, evtest_kit_step(content_bind_audit_kit(),
        &(evtest_event){WORK_MEDIA_STAGED, sizeof staged, &staged, 5000000, true}), EVTEST_OK);
    content_bind_audit_expect_count(test, WORK_CLUB_FAIL_DETAIL, 1u);
    content_bind_audit_expect_count(test, WORK_RUN_WANTED, 0u);
    content_bind_audit_check_fail_detail(test, WORK_FAIL_MEDIA_STAGE, 0u);
}

static void t_content_bind_audit_flow_image_staged_wrong_lease_ignored(ctest_t *test) {
    work_media_staged staged = {.job_id = {3u}, .lease_seq = 10u, .succeeded = 1u, .image_count = 1u};
    content_bind_audit_open_image_staged(test);
    content_bind_audit_snapshot();
    CHECK_EQ_I64(test, evtest_kit_step(content_bind_audit_kit(),
        &(evtest_event){WORK_MEDIA_STAGED, sizeof staged, &staged, 5000000, true}), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_image_staged_wrong_job_ignored(ctest_t *test) {
    work_media_staged staged = {.job_id = {4u}, .lease_seq = 9u, .succeeded = 1u, .image_count = 1u};
    content_bind_audit_open_image_staged(test);
    content_bind_audit_snapshot();
    CHECK_EQ_I64(test, evtest_kit_step(content_bind_audit_kit(),
        &(evtest_event){WORK_MEDIA_STAGED, sizeof staged, &staged, 5000000, true}), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_image_staged_wrong_phase_ignored(ctest_t *test) {
    static const char ok_text[] = "{\"title\":\"Ok\"}";
    work_media_staged staged = {.job_id = {3u}, .lease_seq = 9u, .succeeded = 1u, .image_count = 1u};
    content_bind_audit_open_text(test, ok_text, (uint32_t)(sizeof ok_text - 1u));
    content_bind_audit_snapshot();
    CHECK_EQ_I64(test, evtest_kit_step(content_bind_audit_kit(),
        &(evtest_event){WORK_MEDIA_STAGED, sizeof staged, &staged, 5000000, true}), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&content_bind_audit_kit()->bench), 0u);
    content_bind_audit_state_same(test);
}

static void t_content_bind_audit_flow_image_staged_success(ctest_t *test) {
    work_media_staged staged = {.job_id = {3u}, .lease_seq = 9u, .succeeded = 1u, .image_count = 1u};
    content_bind_audit_open_image_staged(test);
    CHECK_EQ_I64(test, evtest_kit_step(content_bind_audit_kit(),
        &(evtest_event){WORK_MEDIA_STAGED, sizeof staged, &staged, 5000000, true}), EVTEST_OK);
    content_bind_audit_expect_count(test, WORK_RUN_WANTED, 1u);
    content_bind_audit_expect_count(test, WORK_CONTENT_FAILED, 0u);
    content_bind_audit_check_idle(test);
}

CTEST_SUITE("content_bind_audit_flow",
    {"content_bind_audit_flow_precheck_no_blobs_bad_content", t_content_bind_audit_flow_precheck_no_blobs_bad_content},
    {"content_bind_audit_flow_precheck_text_missing_hash", t_content_bind_audit_flow_precheck_text_missing_hash},
    {"content_bind_audit_flow_precheck_text_missing_length", t_content_bind_audit_flow_precheck_text_missing_length},
    {"content_bind_audit_flow_precheck_image_missing_hash", t_content_bind_audit_flow_precheck_image_missing_hash},
    {"content_bind_audit_flow_precheck_image_zero_length_bad_content", t_content_bind_audit_flow_precheck_image_zero_length_bad_content},
    {"content_bind_audit_flow_precheck_text_over_limit_too_large", t_content_bind_audit_flow_precheck_text_over_limit_too_large},
    {"content_bind_audit_flow_image_at_limit_accepted", t_content_bind_audit_flow_image_at_limit_accepted},
    {"content_bind_audit_flow_job_commit_zero_ignored", t_content_bind_audit_flow_job_commit_zero_ignored},
    {"content_bind_audit_flow_job_zero_job_id_ignored", t_content_bind_audit_flow_job_zero_job_id_ignored},
    {"content_bind_audit_flow_job_zero_pub_id_ignored", t_content_bind_audit_flow_job_zero_pub_id_ignored},
    {"content_bind_audit_flow_job_second_while_held_ignored", t_content_bind_audit_flow_job_second_while_held_ignored},
    {"content_bind_audit_flow_config_bad_host_ignored", t_content_bind_audit_flow_config_bad_host_ignored},
    {"content_bind_audit_flow_config_path_no_slash_ignored", t_content_bind_audit_flow_config_path_no_slash_ignored},
    {"content_bind_audit_flow_config_bad_secret_ignored", t_content_bind_audit_flow_config_bad_secret_ignored},
    {"content_bind_audit_flow_go_not_configured_refused", t_content_bind_audit_flow_go_not_configured_refused},
    {"content_bind_audit_flow_go_no_job_refused", t_content_bind_audit_flow_go_no_job_refused},
    {"content_bind_audit_flow_go_wrong_service_ignored", t_content_bind_audit_flow_go_wrong_service_ignored},
    {"content_bind_audit_flow_go_wrong_operation_ignored", t_content_bind_audit_flow_go_wrong_operation_ignored},
    {"content_bind_audit_flow_go_expected_blob_refused", t_content_bind_audit_flow_go_expected_blob_refused},
    {"content_bind_audit_flow_request_arguments_lowercase_hex", t_content_bind_audit_flow_request_arguments_lowercase_hex},
    {"content_bind_audit_flow_image_staged_failure", t_content_bind_audit_flow_image_staged_failure},
    {"content_bind_audit_flow_image_staged_count_mismatch_failure", t_content_bind_audit_flow_image_staged_count_mismatch_failure},
    {"content_bind_audit_flow_image_staged_wrong_lease_ignored", t_content_bind_audit_flow_image_staged_wrong_lease_ignored},
    {"content_bind_audit_flow_image_staged_wrong_job_ignored", t_content_bind_audit_flow_image_staged_wrong_job_ignored},
    {"content_bind_audit_flow_image_staged_wrong_phase_ignored", t_content_bind_audit_flow_image_staged_wrong_phase_ignored},
    {"content_bind_audit_flow_image_staged_success", t_content_bind_audit_flow_image_staged_success}
)
