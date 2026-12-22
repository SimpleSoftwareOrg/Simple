#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/desk/work/content_bind/content_bind.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

void content_bind_audit_fuzz_event(const uint8_t *data, size_t size, uint8_t control);

static unsigned char content_bind_audit_fuzz_scratch[CBIND_JPULL_SCRATCH];
static unsigned char content_bind_audit_fuzz_reply_work[CBIND_REPLY_WORK_BYTES];
static unsigned char content_bind_audit_fuzz_image_work[CBIND_REPLY_IMAGE_WORK_BYTES];
static cbind_text_parsed content_bind_audit_fuzz_parsed;
static cbind_reply_parsed content_bind_audit_fuzz_reply;
static core_str_t content_bind_audit_fuzz_decoded;
static content_bind_state content_bind_audit_fuzz_state;

static core_str_t content_bind_audit_fuzz_view(const uint8_t *data, size_t size, size_t cap) {
    const void *bytes = data;
    size_t length = size > cap ? cap : size;
    return (core_str_t){.ptr = bytes, .len = length};
}

static uint32_t content_bind_audit_fuzz_size32(size_t value) {
    if (value > UINT32_MAX) return 0u;
    return (uint32_t)value;
}

static void content_bind_audit_fuzz_text(const uint8_t *data, size_t size, uint8_t control) {
    core_str_t input = content_bind_audit_fuzz_view(data, size, WORK_CONTENT_TEXT_MAX);
    const void *bytes = data;
    core_str_t oversized = {.ptr = bytes, .len = WORK_CONTENT_TEXT_MAX + 1u};
    core_str_t null_len = {.ptr = NULL, .len = (control & 1u) != 0u ? 1u : 0u};
    uint32_t events = 0u;
    uint32_t bad = 0u;
    (void)cbind_check_text(input, &events, &bad);
    (void)cbind_check_text(null_len, &events, &bad);
    (void)cbind_check_text(input, NULL, &bad);
    (void)cbind_check_text(input, &events, NULL);
    (void)cbind_parse_text_blob(input, content_bind_audit_fuzz_scratch,
                                sizeof content_bind_audit_fuzz_scratch, &content_bind_audit_fuzz_parsed);
    (void)cbind_parse_text_blob(oversized, content_bind_audit_fuzz_scratch,
                                sizeof content_bind_audit_fuzz_scratch, &content_bind_audit_fuzz_parsed);
    (void)cbind_parse_text_blob(input, NULL, sizeof content_bind_audit_fuzz_scratch,
                                &content_bind_audit_fuzz_parsed);
    (void)cbind_parse_text_blob(input, content_bind_audit_fuzz_scratch, WORK_CONTENT_TEXT_MAX - 1u,
                                &content_bind_audit_fuzz_parsed);
    (void)cbind_parse_text_blob(input, content_bind_audit_fuzz_scratch,
                                sizeof content_bind_audit_fuzz_scratch, NULL);
}

static void content_bind_audit_fuzz_parse_reply(const uint8_t *data, size_t size) {
    core_str_t body = content_bind_audit_fuzz_view(data, size, CBIND_REPLY_BODY_MAX);
    const void *bytes = data;
    core_str_t over_text = {.ptr = bytes, .len = CBIND_REPLY_BODY_MAX + 1u};
    core_str_t over_image = {.ptr = bytes, .len = CBIND_REPLY_IMAGE_BODY_MAX + 1u};
    (void)cbind_parse_reply(body, content_bind_audit_fuzz_reply_work,
                            sizeof content_bind_audit_fuzz_reply_work, &content_bind_audit_fuzz_reply);
    (void)cbind_parse_reply(over_text, content_bind_audit_fuzz_reply_work,
                            sizeof content_bind_audit_fuzz_reply_work, &content_bind_audit_fuzz_reply);
    (void)cbind_parse_reply(body, content_bind_audit_fuzz_image_work,
                            sizeof content_bind_audit_fuzz_image_work, &content_bind_audit_fuzz_reply);
    (void)cbind_parse_reply(over_image, content_bind_audit_fuzz_image_work,
                            sizeof content_bind_audit_fuzz_image_work, &content_bind_audit_fuzz_reply);
    (void)cbind_parse_reply(body, NULL, sizeof content_bind_audit_fuzz_reply_work, &content_bind_audit_fuzz_reply);
    (void)cbind_parse_reply(body, content_bind_audit_fuzz_reply_work,
                            (size_t)WORK_CONTENT_BLOB_BYTES_MAX * 2u + 2u, &content_bind_audit_fuzz_reply);
    (void)cbind_parse_reply(body, content_bind_audit_fuzz_reply_work,
                            sizeof content_bind_audit_fuzz_reply_work, NULL);
}

static void content_bind_audit_fuzz_decode(const uint8_t *data, size_t size) {
    core_str_t body = content_bind_audit_fuzz_view(data, size, CBIND_REPLY_BODY_MAX);
    const void *bytes = data;
    core_str_t over_text = {.ptr = bytes, .len = CBIND_REPLY_BODY_MAX + 1u};
    core_str_t empty = {.ptr = bytes, .len = 0u};
    (void)cbind_decode_json_string(body, content_bind_audit_fuzz_reply_work,
                                   sizeof content_bind_audit_fuzz_reply_work, &content_bind_audit_fuzz_decoded);
    (void)cbind_decode_json_string(empty, content_bind_audit_fuzz_reply_work,
                                   sizeof content_bind_audit_fuzz_reply_work, &content_bind_audit_fuzz_decoded);
    (void)cbind_decode_json_string(over_text, content_bind_audit_fuzz_reply_work,
                                   sizeof content_bind_audit_fuzz_reply_work, &content_bind_audit_fuzz_decoded);
    (void)cbind_decode_json_string(body, NULL, sizeof content_bind_audit_fuzz_reply_work,
                                   &content_bind_audit_fuzz_decoded);
    (void)cbind_decode_json_string(body, content_bind_audit_fuzz_reply_work, 1u,
                                   &content_bind_audit_fuzz_decoded);
    (void)cbind_decode_json_string(body, content_bind_audit_fuzz_reply_work,
                                   sizeof content_bind_audit_fuzz_reply_work, NULL);
}

static void content_bind_audit_fuzz_reply_calls(const uint8_t *data, size_t size) {
    content_bind_audit_fuzz_parse_reply(data, size);
    content_bind_audit_fuzz_decode(data, size);
}

static void content_bind_audit_fuzz_lookup_media(const uint8_t *data, size_t size, uint8_t control) {
    core_str_t input = content_bind_audit_fuzz_view(data, size, WORK_CONTENT_TEXT_MAX);
    core_str_t over_path = {.ptr = input.ptr, .len = WORK_MEDIA_DIR_MAX + 1u};
    uint16_t key_code = 0u;
    bool shift = false;
    uint32_t events = 0u;
    uint32_t bad = 0u;
    (void)cbind_field_code_of(input);
    (void)cbind_media_slot_of(input);
    (void)cbind_ascii_key(control, &key_code, &shift);
    (void)cbind_ascii_key(control, NULL, &shift);
    (void)cbind_ascii_key(0x110000u, &key_code, NULL);
    (void)cbind_fail_reason_text(control);
    (void)cbind_fail_reason_text((uint8_t)(control + WORK_FAIL_MAX));
    (void)cbind_media_dir_ok(input);
    (void)cbind_media_dir_ok(over_path);
    (void)cbind_media_dir_ok((core_str_t){NULL, 0u});
    (void)cbind_media_dir_ok((core_str_t){.ptr = input.ptr, .len = 0u});
    (void)cbind_check_text(input, &events, &bad);
}

static void content_bind_audit_fuzz_lookup_query(const uint8_t *data, size_t size, uint8_t control) {
    core_str_t input = content_bind_audit_fuzz_view(data, size, WORK_CONTENT_TEXT_MAX);
    const void *bytes = data;
    uint16_t key_code = 0u;
    uint8_t pressed = 0u;
    cbind_key_query query = {.slice = bytes, .slice_len = content_bind_audit_fuzz_size32(input.len),
                             .key_index = control, .scratch = content_bind_audit_fuzz_scratch,
                             .scratch_cap = sizeof content_bind_audit_fuzz_scratch};
    (void)cbind_blob_key_at(&query, &key_code, &pressed);
    query.slice_len = 1u;
    (void)cbind_blob_key_at(&query, &key_code, &pressed);
    query.slice_len = WORK_CONTENT_TEXT_MAX + 1u;
    (void)cbind_blob_key_at(&query, &key_code, &pressed);
    query.slice = NULL;
    (void)cbind_blob_key_at(&query, &key_code, &pressed);
    query.slice = bytes;
    query.scratch = NULL;
    (void)cbind_blob_key_at(&query, &key_code, &pressed);
    (void)cbind_blob_key_at(NULL, &key_code, &pressed);
    (void)cbind_blob_key_at(&query, NULL, &pressed);
    (void)cbind_blob_key_at(&query, &key_code, NULL);
}

static void content_bind_audit_fuzz_lookup(const uint8_t *data, size_t size, uint8_t control) {
    content_bind_audit_fuzz_lookup_media(data, size, control);
    content_bind_audit_fuzz_lookup_query(data, size, control);
}

static void content_bind_audit_fuzz_stored(uint8_t control) {
    uint8_t target[32] = {0};
    uint8_t out[32] = {0};
    content_bind_audit_fuzz_state.stored_text_valid = control & 1u;
    content_bind_audit_fuzz_state.stored_image_mask = control & 0x0Fu;
    (void)cbind_stored_text_envelope(&content_bind_audit_fuzz_state, target, out);
    (void)cbind_stored_text_envelope(NULL, target, out);
    (void)cbind_stored_text_envelope(&content_bind_audit_fuzz_state, NULL, out);
    (void)cbind_stored_text_envelope(&content_bind_audit_fuzz_state, target, NULL);
    (void)cbind_stored_image_envelope(&content_bind_audit_fuzz_state, control & 0x07u, target, out);
    (void)cbind_stored_image_envelope(NULL, 0u, target, out);
    (void)cbind_stored_image_envelope(&content_bind_audit_fuzz_state, 0u, NULL, out);
    (void)cbind_stored_image_envelope(&content_bind_audit_fuzz_state, 0u, target, NULL);
    (void)cbind_stored_image_envelope(&content_bind_audit_fuzz_state, WORK_CONTENT_IMAGES_MAX, target, out);
    (void)cbind_phase(NULL);
    (void)cbind_has_job(NULL);
    (void)cbind_fetch_slot(NULL);
    (void)cbind_phase(&content_bind_audit_fuzz_state);
    (void)cbind_has_job(&content_bind_audit_fuzz_state);
    (void)cbind_fetch_slot(&content_bind_audit_fuzz_state);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t control = 0u;
    if (data == NULL) return 0;
    if (size > 0u) control = data[0];
    content_bind_audit_fuzz_text(data, size, control);
    content_bind_audit_fuzz_reply_calls(data, size);
    content_bind_audit_fuzz_lookup(data, size, control);
    content_bind_audit_fuzz_stored(control);
    content_bind_audit_fuzz_event(data, size, control);
    return 0;
}
