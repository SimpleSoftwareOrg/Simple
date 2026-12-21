#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

enum {
    HPB_MAX_REQ = HTTPS_REQUEST_MAX,
    HPB_EVENT_BUF = 131072,
    HPB_STREAM_BASE = 900,
    HPB_PATH_ROOM = CRED_PATH_MAX + 4
};

typedef struct https_path_call {
    outcall_request_blobs fixed;
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t type;
    core_str_t auth;
    core_str_t capture;
    core_str_t body;
} https_path_call;

static unsigned char https_path_payload[HPB_MAX_REQ];
static unsigned char https_path_events[HPB_EVENT_BUF];
static https_path_call https_path_request;
static fx_template https_path_template;
static fx_template https_path_body_template;
static uint64_t https_path_next_stream = HPB_STREAM_BASE;
static char https_path_prefix[HPB_PATH_ROOM];
static char https_path_suffix[HPB_PATH_ROOM];

static bool https_path_start(void) {
    https_config config;
    if (!fx_start_with("ALPHA_TOKEN=alpha-token-with-some-words\nALPHA_TOKEN_HOSTS=alpha.example\n"
                       "CLIENT_KEY=client-key-value-888\nCLIENT_KEY_HOSTS=alpha.example\n")) return false;
    https_fx_kinds[0].blob_request_kind = FIRST_BLOB_REQUEST;
    https_fx_kinds[0].blob_answered_kind = FIRST_BLOB_ANSWERED;
    config = https_fx_config();
    return https_init(&fx_driver, &config);
}

static bool https_path_put_blob(const unsigned char *bytes, size_t len, uint8_t *hash) {
    blobs_put_request put = {.system = DESK, .kind = FIRST_STORED, .source = IO_SOURCE_PARTS,
                             .stream = https_path_next_stream++, .bytes = bytes, .len = len};
    return blobs_put(&https_fx_store, &put, hash) && https_fx_run();
}

static void https_path_post(uint64_t go_seq) {
    memset(&https_path_request, 0, sizeof https_path_request);
    https_path_request.fixed.go_seq = go_seq;
    https_path_request.fixed.budget_ms = 10000;
    https_path_request.method = https_fx_text("PUT");
    https_path_request.host = https_fx_text("alpha.example");
    https_path_request.type = https_fx_text("application/json");
}

static void https_path_ref(uint8_t index, uint8_t encoding, uint32_t bytes, uint32_t place) {
    https_path_request.fixed.blob_encoding[index] = encoding;
    https_path_request.fixed.blob_bytes[index] = bytes;
    https_path_request.fixed.blob_place[index] = place;
}

static void https_path_hash(uint8_t index, const uint8_t *hash) {
    memcpy(https_path_request.fixed.blob_hash + (size_t)index * OUTCALL_HASH_BYTES, hash, OUTCALL_HASH_BYTES);
}

static core_str_t https_path_template_parts(core_str_t prefix, core_str_t suffix, uint32_t *place) {
    fx_template_begin(&https_path_template);
    if (prefix.len > 0) cred_put_literal(&https_path_template.writer, prefix);
    *place = (uint32_t)core_buf_len(&https_path_template.buf);
    if (suffix.len > 0) cred_put_literal(&https_path_template.writer, suffix);
    return fx_template_end(&https_path_template);
}

static uint32_t https_path_append(uint32_t offset, core_str_t part) {
    if (part.len > 0) memcpy(https_path_payload + offset, part.ptr, part.len);
    return offset + (uint32_t)part.len;
}

static uint32_t https_path_encode(void) {
    uint32_t offset = OUTCALL_REQUEST_BLOBS_BYTES;
    https_path_request.fixed.starts = https_fx_starts();
    https_path_request.fixed.method_bytes = (uint16_t)https_path_request.method.len;
    https_path_request.fixed.host_bytes = (uint16_t)https_path_request.host.len;
    https_path_request.fixed.path_bytes = (uint16_t)https_path_request.path.len;
    https_path_request.fixed.type_bytes = (uint16_t)https_path_request.type.len;
    https_path_request.fixed.auth_bytes = (uint16_t)https_path_request.auth.len;
    https_path_request.fixed.capture_bytes = (uint16_t)https_path_request.capture.len;
    https_path_request.fixed.body_bytes = (uint32_t)https_path_request.body.len;
    memcpy(https_path_payload, &https_path_request.fixed, sizeof https_path_request.fixed);
    offset = https_path_append(offset, https_path_request.method);
    offset = https_path_append(offset, https_path_request.host);
    offset = https_path_append(offset, https_path_request.path);
    offset = https_path_append(offset, https_path_request.type);
    offset = https_path_append(offset, https_path_request.auth);
    offset = https_path_append(offset, https_path_request.capture);
    return https_path_append(offset, https_path_request.body);
}

static bool https_path_serve(const fx_script *script) {
    uint32_t len = https_path_encode();
    fx_next = *script;
    if (!fx_take_bytes(FIRST_BLOB_REQUEST, https_path_payload, len, false)) return false;
    https_fx_turn();
    return https_fx_run();
}

static bool https_path_refused(void) {
    return fx_wire.exchanges == 0 && fx_answer_is(FIRST, HTTPS_BAD_BLOB, 0) &&
           fx_books[FIRST].last.len == OUTCALL_ANSWERED_BLOBS_BYTES && fx_work_zero() && fx_index_zero();
}

static bool https_path_event_holds(core_str_t needle) {
    ports_kfs_t files = simfs_port(&https_fx_event_fs);
    size_t got = 0;
    if (needle.len == 0) return false;
    if (files.ops->read_all(files.ctx, https_fx_text("events"), https_path_events,
                            sizeof https_path_events, &got) != PORTS_KFS_OK) return true;
    return fx_holds_run(https_path_events, got, needle);
}

static bool https_path_driver_holds(core_str_t needle) {
    return fx_holds_run((const unsigned char *)&fx_driver, sizeof fx_driver, needle);
}

static bool https_path_line_holds(const char *lines, const unsigned char *bytes, uint32_t len) {
    if (lines == NULL || len == 0) return false;
    return fx_holds_run((const unsigned char *)lines, strlen(lines), (core_str_t){(const char *)bytes, len});
}

static void https_path_refuses_bytes(ctest_t *test, const unsigned char *bytes, uint32_t len) {
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    core_str_t segment = {(const char *)bytes, len};
    fx_script script = fx_ok(200, "{}");
    const char *lines;
    https_path_post(1);
    CHECK(test, https_path_start());
    https_path_request.path = https_path_template_parts(https_fx_text("/v4/items/"), https_fx_text("/reply"), &place);
    CHECK(test, https_path_put_blob(bytes, len, hash));
    https_path_request.fixed.blob_count = 1;
    https_path_ref(0, OUTCALL_BLOB_ENC_PATH_SEGMENT, len, place);
    https_path_hash(0, hash);
    fx_lines_begin();
    CHECK(test, https_path_serve(&script));
    lines = fx_lines_end();
    CHECK(test, https_path_refused());
    CHECK(test, strstr(lines, "request refused") != NULL);
    if (len >= 3u) {
        CHECK(test, !https_path_line_holds(lines, bytes, len));
        CHECK(test, !https_path_event_holds(segment));
        CHECK(test, !https_path_driver_holds(segment));
    }
}

static void t_https_path_segment_refuses_slash(ctest_t *test) {
    static const unsigned char value[] = "item/7";
    https_path_refuses_bytes(test, value, sizeof value - 1u);
}

static void t_https_path_segment_refuses_percent(ctest_t *test) {
    static const unsigned char value[] = "item%2F7";
    https_path_refuses_bytes(test, value, sizeof value - 1u);
}

static void t_https_path_segment_refuses_question(ctest_t *test) {
    static const unsigned char value[] = "item?7";
    https_path_refuses_bytes(test, value, sizeof value - 1u);
}

static void t_https_path_segment_refuses_hash(ctest_t *test) {
    static const unsigned char value[] = "item#7";
    https_path_refuses_bytes(test, value, sizeof value - 1u);
}

static void t_https_path_segment_refuses_space(ctest_t *test) {
    static const unsigned char value[] = "item 7";
    https_path_refuses_bytes(test, value, sizeof value - 1u);
}

static void t_https_path_segment_refuses_byte_over_7e(ctest_t *test) {
    static const unsigned char value[] = {'i', 't', 'e', 'm', 0x7F, '7'};
    https_path_refuses_bytes(test, value, sizeof value);
}

static void t_https_path_segment_refuses_empty_blob(ctest_t *test) {
    static const unsigned char value[] = "";
    https_path_refuses_bytes(test, value, 0);
}

static void t_https_path_segment_refuses_too_long_blob(ctest_t *test) {
    static unsigned char value[OUTCALL_PATH_SEGMENT_MAX + 1u];
    memset(value, 'a', sizeof value);
    https_path_refuses_bytes(test, value, (uint32_t)sizeof value);
}

static void t_https_path_segment_refuses_dot(ctest_t *test) {
    static const unsigned char value[] = ".";
    https_path_refuses_bytes(test, value, sizeof value - 1u);
}

static void t_https_path_segment_refuses_dot_dot(ctest_t *test) {
    static const unsigned char value[] = "..";
    https_path_refuses_bytes(test, value, sizeof value - 1u);
}

static void t_https_path_segment_refuses_other_punctuation(ctest_t *test) {
    static const unsigned char value[] = "item:7";
    https_path_refuses_bytes(test, value, sizeof value - 1u);
}

static void t_https_path_segment_missing_blob_is_refused(ctest_t *test) {
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    fx_script script = fx_ok(200, "{}");
    memset(hash, 0, sizeof hash);
    https_path_post(2);
    CHECK(test, https_path_start());
    https_path_request.path = https_path_template_parts(https_fx_text("/v4/items/"), https_fx_text("/reply"), &place);
    https_path_request.fixed.blob_count = 1;
    https_path_ref(0, OUTCALL_BLOB_ENC_PATH_SEGMENT, 1u, place);
    https_path_hash(0, hash);
    CHECK(test, https_path_serve(&script));
    CHECK(test, https_path_refused());
}

static void https_path_body_template_parts(uint32_t *place) {
    fx_template_begin(&https_path_body_template);
    cred_put_literal(&https_path_body_template.writer, https_fx_text("{\"id\":\""));
    *place = (uint32_t)core_buf_len(&https_path_body_template.buf);
    cred_put_literal(&https_path_body_template.writer, https_fx_text("\"}"));
}

static void https_path_check_two_parts(ctest_t *test) {
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1) && fx_wire.exchanges == 1);
    CHECK(test, core_str_eq(fx_wire.path, https_fx_text("/v4/shop/reviews/guest-7fA/reply")));
    CHECK(test, core_str_eq(fx_wire.body, https_fx_text("{\"id\":\"body-seg-9Qz\"}")));
    CHECK(test, fx_work_zero() && fx_index_zero());
}

static void https_path_check_two_parts_private(ctest_t *test, core_str_t segment, core_str_t raw_body) {
    CHECK(test, !https_path_event_holds(segment) && !https_path_event_holds(raw_body));
    CHECK(test, !https_path_driver_holds(segment));
}

static void t_https_path_segment_and_body_blob_arrive_at_their_places(ctest_t *test) {
    static const unsigned char item_id[] = "guest-7fA";
    static const unsigned char body_raw[] = "body-seg-9Qz";
    uint8_t item_hash[OUTCALL_HASH_BYTES], body_hash[OUTCALL_HASH_BYTES];
    uint32_t path_place = 0, body_place = 0;
    fx_script script = fx_ok(200, "{}");
    core_str_t segment = {(const char *)item_id, sizeof item_id - 1u};
    core_str_t raw_body = {(const char *)body_raw, sizeof body_raw - 1u};
    https_path_post(3);
    CHECK(test, https_path_start());
    CHECK(test, https_path_put_blob(item_id, segment.len, item_hash));
    CHECK(test, https_path_put_blob(body_raw, raw_body.len, body_hash));
    https_path_request.path = https_path_template_parts(https_fx_text("/v4/shop/reviews/"),
                                                        https_fx_text("/reply"), &path_place);
    https_path_body_template_parts(&body_place);
    https_path_request.body = fx_template_end(&https_path_body_template);
    https_path_request.fixed.blob_count = 2;
    https_path_ref(0, OUTCALL_BLOB_ENC_PATH_SEGMENT, (uint32_t)segment.len, path_place);
    https_path_hash(0, item_hash);
    https_path_ref(1, OUTCALL_BLOB_ENC_JSON_STRING, (uint32_t)raw_body.len, body_place);
    https_path_hash(1, body_hash);
    CHECK(test, https_path_serve(&script));
    https_path_check_two_parts(test);
    https_path_check_two_parts_private(test, segment, raw_body);
}

static void t_https_path_secret_template_around_segment_expands(ctest_t *test) {
    static const unsigned char item_id[] = "member-9Qz";
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    fx_script script = fx_ok(200, "{}");
    core_str_t expected = https_fx_text("/v4/alpha-token-with-some-words/reviews/member-9Qz/reply");
    https_path_post(4);
    CHECK(test, https_path_start());
    CHECK(test, https_path_put_blob(item_id, sizeof item_id - 1u, hash));
    fx_template_begin(&https_path_template);
    cred_put_literal(&https_path_template.writer, https_fx_text("/v4/"));
    cred_put_name(&https_path_template.writer, CRED_SECRET, https_fx_text("ALPHA_TOKEN"));
    cred_put_literal(&https_path_template.writer, https_fx_text("/reviews/"));
    place = (uint32_t)core_buf_len(&https_path_template.buf);
    cred_put_literal(&https_path_template.writer, https_fx_text("/reply"));
    https_path_request.path = fx_template_end(&https_path_template);
    https_path_request.fixed.blob_count = 1;
    https_path_ref(0, OUTCALL_BLOB_ENC_PATH_SEGMENT, (uint32_t)(sizeof item_id - 1u), place);
    https_path_hash(0, hash);
    CHECK(test, https_path_serve(&script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK(test, core_str_eq(fx_wire.path, expected));
    CHECK(test, fx_work_zero() && fx_index_zero());
    CHECK(test, !https_path_event_holds(https_fx_text("alpha-token-with-some-words")));
    CHECK(test, !https_path_event_holds((core_str_t){(const char *)item_id, sizeof item_id - 1u}));
}

static void https_path_long_serve(ctest_t *test, uint32_t suffix_len) {
    static const unsigned char item_id[] = "id-7";
    uint8_t hash[OUTCALL_HASH_BYTES];
    uint32_t place = 0;
    fx_script script = fx_ok(200, "{}");
    memset(https_path_prefix, 'a', sizeof https_path_prefix);
    memset(https_path_suffix, 'b', sizeof https_path_suffix);
    https_path_prefix[0] = '/';
    https_path_prefix[2000] = '/';
    https_path_post(5);
    CHECK(test, https_path_start());
    CHECK(test, https_path_put_blob(item_id, sizeof item_id - 1u, hash));
    https_path_request.path = https_path_template_parts((core_str_t){https_path_prefix, 2000},
                                                        (core_str_t){https_path_suffix, suffix_len}, &place);
    https_path_request.fixed.blob_count = 1;
    https_path_ref(0, OUTCALL_BLOB_ENC_PATH_SEGMENT, (uint32_t)(sizeof item_id - 1u), place);
    https_path_hash(0, hash);
    CHECK(test, https_path_serve(&script));
}

static void t_https_path_at_the_length_limit_is_sent(ctest_t *test) {
    static const unsigned char item_id[] = "id-7";
    https_path_long_serve(test, 44);
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, fx_wire.path.len, CRED_PATH_MAX);
    CHECK(test, memcmp(fx_wire.path.ptr + 2000, item_id, sizeof item_id - 1u) == 0);
}

static void t_https_path_one_byte_over_the_limit_is_refused(ctest_t *test) {
    https_path_long_serve(test, 45);
    CHECK(test, fx_wire.exchanges == 0);
    CHECK(test, fx_answer_is(FIRST, HTTPS_NO_SECRET, 0));
    CHECK(test, fx_work_zero() && fx_index_zero());
}

CTEST_SUITE("https_path_blob",
            {"path_segment_refuses_slash", t_https_path_segment_refuses_slash},
            {"path_segment_refuses_percent", t_https_path_segment_refuses_percent},
            {"path_segment_refuses_question", t_https_path_segment_refuses_question},
            {"path_segment_refuses_hash", t_https_path_segment_refuses_hash},
            {"path_segment_refuses_space", t_https_path_segment_refuses_space},
            {"path_segment_refuses_byte_over_7e", t_https_path_segment_refuses_byte_over_7e},
            {"path_segment_refuses_empty_blob", t_https_path_segment_refuses_empty_blob},
            {"path_segment_refuses_too_long_blob", t_https_path_segment_refuses_too_long_blob},
            {"path_segment_refuses_dot", t_https_path_segment_refuses_dot},
            {"path_segment_refuses_dot_dot", t_https_path_segment_refuses_dot_dot},
            {"path_segment_refuses_other_punctuation", t_https_path_segment_refuses_other_punctuation},
            {"path_segment_missing_blob_is_refused", t_https_path_segment_missing_blob_is_refused},
            {"path_segment_and_body_blob_arrive_at_their_places",
             t_https_path_segment_and_body_blob_arrive_at_their_places},
            {"path_secret_template_around_segment_expands", t_https_path_secret_template_around_segment_expands},
            {"path_at_the_length_limit_is_sent", t_https_path_at_the_length_limit_is_sent},
            {"path_one_byte_over_the_limit_is_refused", t_https_path_one_byte_over_the_limit_is_refused})
