#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"
#include "lib/fmt/jw/jw.h"
#include "lib/fmt/pct/pct.h"

enum { HRB_MAX_REQ = HTTPS_REQUEST_MAX, HRB_STREAM_BASE = 500, HRB_EVENT_BUF = 65536 };

typedef struct hrb_call {
    outcall_request_blobs fixed;
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t type;
    core_str_t auth;
    core_str_t capture;
    core_str_t body;
} hrb_call;

static unsigned char hrb_payload[HRB_MAX_REQ];
static unsigned char hrb_large[HTTPS_BODY_MAX];
static unsigned char hrb_events[HRB_EVENT_BUF];
static unsigned char hrb_scratch[256];
static char hrb_jw_buf[1024];
static char hrb_pct_buf[1024];
static hrb_call hrb_req;
static uint64_t hrb_next_stream = HRB_STREAM_BASE;

static bool hrb_start(void) {
    https_config config;
    if (!fx_start_with("ALPHA_TOKEN=alpha-secret-token-777\nALPHA_TOKEN_HOSTS=alpha.example\n"
                       "CLIENT_KEY=client-key-value-888\nCLIENT_KEY_HOSTS=alpha.example\n")) {
        return false;
    }
    https_fx_kinds[0].blob_request_kind = FIRST_BLOB_REQUEST;
    https_fx_kinds[0].blob_answered_kind = FIRST_BLOB_ANSWERED;
    config = https_fx_config();
    return https_init(&fx_driver, &config);
}

static bool hrb_put_blob(const unsigned char *bytes, size_t len, uint8_t *hash) {
    blobs_put_request put = {.system = DESK, .kind = FIRST_STORED, .source = IO_SOURCE_PARTS,
                             .stream = hrb_next_stream++, .bytes = bytes, .len = len};
    return blobs_put(&https_fx_store, &put, hash) && https_fx_run();
}

static void hrb_set_ref(uint8_t index, uint8_t encoding, uint32_t bytes, uint32_t place) {
    hrb_req.fixed.blob_encoding[index] = encoding;
    hrb_req.fixed.blob_bytes[index] = bytes;
    hrb_req.fixed.blob_place[index] = place;
}

static void hrb_set_hash(uint8_t index, const uint8_t *hash) {
    memcpy(hrb_req.fixed.blob_hash + (size_t)index * OUTCALL_HASH_BYTES, hash, OUTCALL_HASH_BYTES);
}

static uint32_t hrb_append(uint32_t offset, core_str_t part) {
    if (part.len > 0) memcpy(hrb_payload + offset, part.ptr, part.len);
    return offset + (uint32_t)part.len;
}

static uint32_t hrb_encode_req(void) {
    uint32_t offset = OUTCALL_REQUEST_BLOBS_BYTES;
    hrb_req.fixed.starts = https_fx_starts();
    hrb_req.fixed.method_bytes = (uint16_t)hrb_req.method.len;
    hrb_req.fixed.host_bytes = (uint16_t)hrb_req.host.len;
    hrb_req.fixed.path_bytes = (uint16_t)hrb_req.path.len;
    hrb_req.fixed.type_bytes = (uint16_t)hrb_req.type.len;
    hrb_req.fixed.auth_bytes = (uint16_t)hrb_req.auth.len;
    hrb_req.fixed.capture_bytes = (uint16_t)hrb_req.capture.len;
    hrb_req.fixed.body_bytes = (uint32_t)hrb_req.body.len;
    memcpy(hrb_payload, &hrb_req.fixed, sizeof hrb_req.fixed);
    offset = hrb_append(offset, hrb_req.method);
    offset = hrb_append(offset, hrb_req.host);
    offset = hrb_append(offset, hrb_req.path);
    offset = hrb_append(offset, hrb_req.type);
    offset = hrb_append(offset, hrb_req.auth);
    offset = hrb_append(offset, hrb_req.capture);
    return hrb_append(offset, hrb_req.body);
}

static void hrb_post(uint64_t go_seq) {
    static fx_template path;
    memset(&hrb_req, 0, sizeof hrb_req);
    hrb_req.fixed.go_seq = go_seq;
    hrb_req.method = https_fx_text("POST");
    hrb_req.host = https_fx_text("alpha.example");
    hrb_req.path = fx_literal(&path, "/v1/send");
    hrb_req.type = https_fx_text("application/json");
}

static bool hrb_serve(const fx_script *script) {
    uint32_t len = hrb_encode_req();
    fx_next = *script;
    if (!fx_take_bytes(FIRST_BLOB_REQUEST, hrb_payload, len, false)) return false;
    while (fx_driver.gap_turns > 0 && !fx_driver.indoors && !drv_inlet_holding(&fx_driver.inlet)) https_fx_turn();
    https_fx_turn();
    return https_fx_run();
}

static bool hrb_answer_zero(void) {
    for (size_t index = 0; index < HTTPS_BODY_MAX; index++) {
        if (fx_driver.answer[index] != 0) return false;
    }
    return true;
}

static bool hrb_refused_blob(void) {
    return fx_wire.exchanges == 0 && fx_answer_is(FIRST, HTTPS_BAD_BLOB, 0) &&
           fx_books[FIRST].last.len == OUTCALL_ANSWERED_BLOBS_BYTES && fx_work_zero() && fx_index_zero() &&
           hrb_answer_zero();
}

static bool hrb_event_file_holds(core_str_t needle) {
    ports_kfs_t files = simfs_port(&https_fx_event_fs);
    size_t got = 0;
    if (files.ops->read_all(files.ctx, https_fx_text("events"), (ports_room_t){hrb_events, sizeof hrb_events}, &got) != PORTS_KFS_OK) {
        return true;
    }
    return fx_holds_run(hrb_events, got, needle);
}

static bool hrb_contains(core_str_t haystack, const char *needle) {
    return fx_holds_run((const unsigned char *)haystack.ptr, haystack.len, (core_str_t){needle, strlen(needle)});
}

static bool hrb_corrupt_blob(const uint8_t *hash, const unsigned char *data, size_t len) {
    static const char digits[] = "0123456789abcdef";
    char name[64];
    unsigned char changed[64];
    ports_kfs_t files = simfs_port(&https_fx_blob_fs);
    if (len == 0 || len > sizeof changed) return false;
    for (size_t index = 0; index < OUTCALL_HASH_BYTES; index++) {
        name[2u * index] = digits[hash[index] >> 4];
        name[2u * index + 1u] = digits[hash[index] & 15u];
    }
    memcpy(changed, data, len);
    changed[0] = (unsigned char)(changed[0] ^ 1u);
    return files.ops->replace(files.ctx, (core_str_t){name, sizeof name}, (ports_bytes_t){changed, len}, 0600) == PORTS_KFS_OK;
}

static core_str_t hrb_body_put(fx_template *built, core_str_t prefix, core_str_t suffix, uint32_t *place) {
    fx_template_begin(built);
    cred_put_literal(&built->writer, prefix);
    *place = (uint32_t)core_buf_len(&built->buf);
    cred_put_literal(&built->writer, suffix);
    return fx_template_end(built);
}

static void hrb_attach_one(uint8_t encoding, const uint8_t *hash, uint32_t bytes, uint32_t place) {
    hrb_req.fixed.blob_count = 1;
    hrb_set_ref(0, encoding, bytes, place);
    hrb_set_hash(0, hash);
}

static bool hrb_matches_jw(core_str_t raw, core_str_t sent) {
    core_buf_t jw_out;
    json_writer_t writer;
    if (!core_buf_init(&jw_out, hrb_jw_buf, sizeof hrb_jw_buf) || !json_w_init(&writer, &jw_out)) return false;
    json_w_begin_object(&writer);
    json_w_key(&writer, https_fx_text("text"));
    json_w_string(&writer, raw);
    json_w_end_object(&writer);
    return json_w_done(&writer) && core_str_eq(sent, core_buf_str(&jw_out));
}

static void t_json_string_escapes_every_byte_like_jw_without_quotes(ctest_t *test) {
    static fx_template body;
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    fx_script script = fx_ok(200, "{}");
    hrb_post(1);
    CHECK(test, hrb_start());
    for (uint32_t byte = 0; byte < 128; byte++) hrb_scratch[byte] = (unsigned char)byte;
    CHECK(test, hrb_put_blob(hrb_scratch, 128, hash));
    hrb_req.body = hrb_body_put(&body, https_fx_text("{\"text\":\""), https_fx_text("\"}"), &place);
    hrb_attach_one(OUTCALL_BLOB_ENC_JSON_STRING, hash, 128, place);
    CHECK(test, hrb_serve(&script) && fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK(test, hrb_matches_jw((core_str_t){(const char *)hrb_scratch, 128}, fx_wire.body));
    CHECK(test, hrb_answer_zero() && fx_work_zero() && fx_index_zero());
}

static void t_json_string_keeps_valid_multibyte_utf8(ctest_t *test) {
    static const unsigned char valid_utf8[] = {0xC3, 0xA9, 0xE2, 0x82, 0xAC, 0xF0, 0x9F, 0x98, 0x80};
    static fx_template body;
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    fx_script script = fx_ok(200, "{}");
    hrb_post(2);
    CHECK(test, hrb_start() && hrb_put_blob(valid_utf8, sizeof valid_utf8, hash));
    hrb_req.body = hrb_body_put(&body, https_fx_text("\""), https_fx_text("\""), &place);
    hrb_attach_one(1, hash, (uint32_t)sizeof valid_utf8, place);
    CHECK(test, hrb_serve(&script) && fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, fx_wire.body.len, sizeof valid_utf8 + 2);
    CHECK_EQ_MEM(test, fx_wire.body.ptr + 1, sizeof valid_utf8, valid_utf8, sizeof valid_utf8);
}

static void t_json_string_refuses_invalid_utf8(ctest_t *test) {
    static const unsigned char bad_lone[] = {0x80};
    static const unsigned char bad_cut[] = {0xE2, 0x82};
    static const unsigned char bad_overlong[] = {0xC0, 0xAF};
    static const unsigned char bad_surrogate[] = {0xED, 0xA0, 0x80};
    static const unsigned char bad_high[] = {0xF4, 0x90, 0x80, 0x80};
    const unsigned char *const bad_list[] = {bad_lone, bad_cut, bad_overlong, bad_surrogate, bad_high};
    const size_t bad_lens[] = {1, 2, 2, 3, 4};
    static fx_template body;
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    fx_script script = fx_ok(200, "{}");
    for (size_t index = 0; index < 5; index++) {
        hrb_post(10 + index);
        CHECK(test, hrb_start() && hrb_put_blob(bad_list[index], bad_lens[index], hash));
        hrb_req.body = hrb_body_put(&body, https_fx_text("\""), https_fx_text("\""), &place);
        hrb_attach_one(1, hash, (uint32_t)bad_lens[index], place);
        CHECK(test, hrb_serve(&script) && hrb_refused_blob());
    }
}

static void t_base64_encodes_rfc_vectors_without_line_breaks(ctest_t *test) {
    static const char *const inputs[] = {"", "f", "fo", "foo", "foob", "fooba", "foobar"};
    static const char *const outputs[] = {"", "Zg==", "Zm8=", "Zm9v", "Zm9vYg==", "Zm9vYmE=", "Zm9vYmFy"};
    static fx_template body;
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    fx_script script = fx_ok(200, "{}");
    for (size_t index = 0; index < 7; index++) {
        size_t len = strlen(inputs[index]);
        hrb_post(20 + index);
        CHECK(test, hrb_start() && hrb_put_blob((const unsigned char *)inputs[index], len, hash));
        hrb_req.body = hrb_body_put(&body, https_fx_text(""), https_fx_text(""), &place);
        hrb_attach_one(2, hash, (uint32_t)len, place);
        CHECK(test, hrb_serve(&script) && fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
        CHECK(test, core_str_eq(fx_wire.body, https_fx_text(outputs[index])));
    }
}

static void t_urlencoded_matches_url_pct_encode_for_all_bytes(ctest_t *test) {
    static fx_template body;
    core_buf_t expected;
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    fx_script script = fx_ok(200, "{}");
    hrb_post(30);
    CHECK(test, hrb_start());
    for (uint32_t byte = 0; byte < 256; byte++) hrb_scratch[byte] = (unsigned char)byte;
    CHECK(test, hrb_put_blob(hrb_scratch, 256, hash));
    hrb_req.type = https_fx_text("application/x-www-form-urlencoded");
    hrb_req.body = hrb_body_put(&body, https_fx_text("msg="), https_fx_text("&end=1"), &place);
    hrb_attach_one(3, hash, 256, place);
    CHECK(test, hrb_serve(&script) && fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK(test, core_buf_init(&expected, hrb_pct_buf, sizeof hrb_pct_buf));
    core_buf_put_str(&expected, https_fx_text("msg="));
    CHECK_EQ_I64(test, url_pct_encode(&expected, (core_str_t){(const char *)hrb_scratch, 256}), URL_OK);
    core_buf_put_str(&expected, https_fx_text("&end=1"));
    CHECK(test, core_str_eq(fx_wire.body, core_buf_str(&expected)));
}

static void t_hostile_blob_cannot_break_json_add_headers_or_expand_secrets(ctest_t *test) {
    static fx_template body;
    static fx_template marker;
    static fx_template auth;
    static const char hostile[] = "a\"b\\c\r\nX-Injected: evil\r\n\r\n{{ALPHA_TOKEN}}";
    size_t marker_len;
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    fx_script script = fx_ok(200, "echo alpha-secret-token-777");
    hrb_post(40);
    CHECK(test, hrb_start());
    fx_template_begin(&marker);
    cred_put_name(&marker.writer, CRED_SECRET, https_fx_text("ALPHA_TOKEN"));
    marker_len = fx_template_end(&marker).len;
    memcpy(hrb_scratch, hostile, sizeof hostile - 1u);
    memcpy(hrb_scratch + sizeof hostile - 1u, marker.bytes, marker_len);
    CHECK(test, hrb_put_blob(hrb_scratch, sizeof hostile - 1u + marker_len, hash));
    fx_template_begin(&auth);
    cred_put_literal(&auth.writer, https_fx_text("Bearer "));
    cred_put_name(&auth.writer, CRED_SECRET, https_fx_text("ALPHA_TOKEN"));
    hrb_req.auth = fx_template_end(&auth);
    hrb_req.body = hrb_body_put(&body, https_fx_text("{\"r\":\""), https_fx_text("\"}"), &place);
    hrb_attach_one(1, hash, (uint32_t)(sizeof hostile - 1u + marker_len), place);
    CHECK(test, hrb_serve(&script) && fx_answer_is(FIRST, HTTPS_BAD_ANSWER, 1));
    CHECK(test, !hrb_contains(fx_wire.body, "alpha-secret-token-777"));
    CHECK(test, hrb_contains(fx_wire.body, "a\\\"b\\\\c\\u000d\\u000aX-Injected: evil\\u000d\\u000a\\u000d\\u000a"));
    CHECK(test, hrb_contains(fx_wire.body, "{{ALPHA_TOKEN}}"));
    CHECK(test, !hrb_event_file_holds(https_fx_text("alpha-secret-token-777")));
    CHECK(test, !hrb_event_file_holds(https_fx_text("X-Injected")));
}

static core_str_t hrb_three_blob_body(fx_template *body, uint32_t *place_one, uint32_t *place_two) {
    fx_template_begin(body);
    cred_put_literal(&body->writer, https_fx_text("{\"k\":\""));
    cred_put_name(&body->writer, CRED_SECRET, https_fx_text("CLIENT_KEY"));
    cred_put_literal(&body->writer, https_fx_text("\",\"i\":\""));
    *place_one = (uint32_t)core_buf_len(&body->buf);
    cred_put_literal(&body->writer, https_fx_text("\",\"m\":\""));
    *place_two = (uint32_t)core_buf_len(&body->buf);
    cred_put_literal(&body->writer, https_fx_text("\",\"t\":\""));
    cred_put_name(&body->writer, CRED_SECRET, https_fx_text("ALPHA_TOKEN"));
    cred_put_literal(&body->writer, https_fx_text("\"}"));
    return fx_template_end(body);
}

static void t_secret_before_and_after_multiple_blobs_expands_only_templates(ctest_t *test) {
    static fx_template body;
    static const unsigned char img[] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A};
    static const unsigned char msg[] = "safe \"reply\"";
    uint8_t hash_img[OUTCALL_HASH_BYTES];
    uint8_t hash_msg[OUTCALL_HASH_BYTES];
    uint8_t hash_empty[OUTCALL_HASH_BYTES];
    uint32_t place_one = 0;
    uint32_t place_two = 0;
    fx_script script = fx_ok(200, "{}");
    hrb_post(50);
    CHECK(test, hrb_start());
    CHECK(test, hrb_put_blob(img, sizeof img, hash_img) && hrb_put_blob(msg, sizeof msg - 1u, hash_msg));
    CHECK(test, hrb_put_blob((const unsigned char *)"", 0, hash_empty));
    hrb_req.body = hrb_three_blob_body(&body, &place_one, &place_two);
    hrb_req.fixed.blob_count = 3;
    hrb_set_ref(0, 2, (uint32_t)sizeof img, place_one);
    hrb_set_ref(1, 1, (uint32_t)(sizeof msg - 1u), place_two);
    hrb_set_ref(2, 3, 0, place_two);
    hrb_set_hash(0, hash_img);
    hrb_set_hash(1, hash_msg);
    hrb_set_hash(2, hash_empty);
    CHECK(test, hrb_serve(&script) && fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK(test, core_str_eq(fx_wire.body,
                            https_fx_text("{\"k\":\"client-key-value-888\",\"i\":\"iVBORw0K\",\"m\":\"safe \\\"reply\\\"\","
                                          "\"t\":\"alpha-secret-token-777\"}")));
    CHECK(test, !hrb_event_file_holds(https_fx_text("client-key-value-888")));
    CHECK(test, !hrb_event_file_holds(https_fx_text("safe \"reply\"")));
}

static bool hrb_run_max_case(uint8_t encoding, uint32_t raw_len, bool expect_ok) {
    static fx_template body;
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    fx_script script = fx_ok(200, "ok");
    if (!hrb_start() || !hrb_put_blob(hrb_large, raw_len, hash)) return false;
    hrb_req.body = hrb_body_put(&body, https_fx_text(""), https_fx_text(""), &place);
    hrb_attach_one(encoding, hash, raw_len, place);
    if (!hrb_serve(&script)) return false;
    return expect_ok ? (fx_answer_is(FIRST, HTTPS_ANSWERED, 1) && fx_wire.body.len == 1048576 && hrb_answer_zero())
                     : hrb_refused_blob();
}

static void t_max_size_blobs_send_and_one_byte_over_refuses(ctest_t *test) {
    hrb_post(60);
    memset(hrb_large, 'A', sizeof hrb_large);
    CHECK(test, hrb_run_max_case(2, 786432, true));
    CHECK(test, hrb_run_max_case(2, 786433, false));
    hrb_large[0] = '"';
    CHECK(test, hrb_run_max_case(1, 1048576, false));
}

static void t_corrupt_blob_hash_mismatch_refuses_before_send(ctest_t *test) {
    static fx_template body;
    static const unsigned char secret_blob[] = "private-hash-check-bytes-123";
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    fx_script script = fx_ok(200, "ok");
    hrb_post(75);
    CHECK(test, hrb_start() && hrb_put_blob(secret_blob, sizeof secret_blob - 1u, hash));
    CHECK(test, hrb_corrupt_blob(hash, secret_blob, sizeof secret_blob - 1u));
    hrb_req.body = hrb_body_put(&body, https_fx_text(""), https_fx_text(""), &place);
    hrb_attach_one(1, hash, (uint32_t)(sizeof secret_blob - 1u), place);
    CHECK(test, hrb_serve(&script) && hrb_refused_blob());
    CHECK(test, !hrb_event_file_holds(https_fx_text("private-hash-check-bytes-123")));
}

static bool hrb_refuse_length_and_unused(const uint8_t *hash, uint32_t real_len, uint32_t place) {
    fx_script script = fx_ok(200, "ok");
    hrb_attach_one(1, hash, real_len + 1u, place);
    if (!hrb_serve(&script) || !hrb_refused_blob()) return false;
    hrb_attach_one(1, hash, real_len, place);
    hrb_req.fixed.blob_encoding[1] = 1;
    return hrb_serve(&script) && hrb_refused_blob();
}

static void t_missing_corrupt_length_mismatch_and_bad_refs_refuse_privately(ctest_t *test) {
    static fx_template body;
    static const unsigned char secret_blob[] = "private-guest-reply-bytes-999";
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint8_t wrong_hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    const char *lines;
    fx_script script = fx_ok(200, "ok");
    hrb_post(70);
    memset(wrong_hash, 0xAB, sizeof wrong_hash);
    CHECK(test, hrb_start());
    hrb_req.body = hrb_body_put(&body, https_fx_text(""), https_fx_text(""), &place);
    hrb_attach_one(1, wrong_hash, (uint32_t)(sizeof secret_blob - 1u), place);
    fx_lines_begin();
    CHECK(test, hrb_serve(&script));
    lines = fx_lines_end();
    CHECK(test, hrb_refused_blob() && strstr(lines, "missing or corrupt") != NULL);
    CHECK(test, hrb_put_blob(secret_blob, sizeof secret_blob - 1u, hash));
    CHECK(test, hrb_refuse_length_and_unused(hash, (uint32_t)(sizeof secret_blob - 1u), place));
    CHECK(test, !hrb_event_file_holds(https_fx_text("private-guest-reply-bytes-999")));
    CHECK(test, !fx_holds_run((const unsigned char *)lines, strlen(lines), https_fx_text("private-guest-reply-bytes-999")));
}

static bool hrb_bad_kinds_refused(void) {
    https_config config;
    https_fx_kinds[0].blob_answered_kind = FIRST_ANSWERED;
    config = https_fx_config();
    if (https_init(&fx_driver, &config)) return false;
    https_fx_kinds[0].blob_answered_kind = 0;
    if (https_init(&fx_driver, &config)) return false;
    https_fx_kinds[0].blob_answered_kind = FIRST_BLOB_ANSWERED;
    https_fx_kinds[0].blob_reserved = 1;
    return !https_init(&fx_driver, &config);
}

static void t_blob_zero_count_again_and_kinds_validation(ctest_t *test) {
    static fx_template body;
    fx_script script = fx_ok(200, "ok");
    hrb_post(80);
    CHECK(test, hrb_start());
    fx_template_begin(&body);
    cred_put_literal(&body.writer, https_fx_text("plain"));
    hrb_req.body = fx_template_end(&body);
    CHECK(test, hrb_serve(&script) && fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK(test, core_str_eq(fx_wire.body, https_fx_text("plain")));
    CHECK(test, fx_take_bytes(FIRST_BLOB_REQUEST, hrb_payload, hrb_encode_req(), true));
    CHECK(test, https_fx_run() && fx_answer_is(FIRST, HTTPS_AGAIN, 1));
    CHECK(test, hrb_bad_kinds_refused());
}

static void t_encoded_body_of_exact_max_with_json_and_url_sends(ctest_t *test) {
    static fx_template body;
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    fx_script script = fx_ok(200, "ok");
    hrb_post(90);
    memset(hrb_large, 'z', sizeof hrb_large);
    CHECK(test, hrb_start() && hrb_put_blob(hrb_large, 1048576, hash));
    hrb_req.body = hrb_body_put(&body, https_fx_text(""), https_fx_text(""), &place);
    hrb_attach_one(1, hash, 1048576, place);
    CHECK(test, hrb_serve(&script) && fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, fx_wire.body.len, 1048576);
    hrb_attach_one(3, hash, 1048576, place);
    CHECK(test, hrb_serve(&script) && fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, fx_wire.body.len, 1048576);
    fx_wire.exchanges = 0;
    hrb_req.body = hrb_body_put(&body, https_fx_text("a"), https_fx_text(""), &place);
    hrb_attach_one(3, hash, 1048576, place);
    CHECK(test, hrb_serve(&script) && hrb_refused_blob());
}

CTEST_SUITE("https_req_blobs",
            {"json_string_escapes_every_byte_like_jw_without_quotes",
             t_json_string_escapes_every_byte_like_jw_without_quotes},
            {"json_string_keeps_valid_multibyte_utf8", t_json_string_keeps_valid_multibyte_utf8},
            {"json_string_refuses_invalid_utf8", t_json_string_refuses_invalid_utf8},
            {"base64_encodes_rfc_vectors_without_line_breaks", t_base64_encodes_rfc_vectors_without_line_breaks},
            {"urlencoded_matches_url_pct_encode_for_all_bytes", t_urlencoded_matches_url_pct_encode_for_all_bytes},
            {"hostile_blob_cannot_break_json_add_headers_or_expand_secrets",
             t_hostile_blob_cannot_break_json_add_headers_or_expand_secrets},
            {"secret_before_and_after_multiple_blobs_expands_only_templates",
             t_secret_before_and_after_multiple_blobs_expands_only_templates},
            {"max_size_blobs_send_and_one_byte_over_refuses", t_max_size_blobs_send_and_one_byte_over_refuses},
            {"corrupt_blob_hash_mismatch_refuses_before_send", t_corrupt_blob_hash_mismatch_refuses_before_send},
            {"missing_corrupt_length_mismatch_and_bad_refs_refuse_privately",
             t_missing_corrupt_length_mismatch_and_bad_refs_refuse_privately},
            {"blob_zero_count_again_and_kinds_validation", t_blob_zero_count_again_and_kinds_validation},
            {"encoded_body_of_exact_max_with_json_and_url_sends",
             t_encoded_body_of_exact_max_with_json_and_url_sends})
