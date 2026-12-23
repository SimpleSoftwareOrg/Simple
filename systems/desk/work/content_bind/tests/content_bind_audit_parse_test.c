#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/content_bind/content_bind.h"

static unsigned char content_bind_audit_parse_scratch[CBIND_JPULL_SCRATCH];
static cbind_text_parsed content_bind_audit_parse_parsed;

static void content_bind_audit_parse_text_reject(ctest_t *test, const char *text, size_t text_len) {
    CHECK(test, !cbind_parse_text_blob((core_str_t){text, text_len}, content_bind_audit_parse_scratch,
                                       sizeof content_bind_audit_parse_scratch, &content_bind_audit_parse_parsed));
}

static void t_content_bind_audit_parse_ascii_key_table(ctest_t *test) {
    uint16_t key_code = 0u;
    bool shift = false;
    uint32_t accepted = 0u;
    for (uint32_t code = 0u; code <= 0x7Fu; code++) {
        bool valid = cbind_ascii_key(code, &key_code, &shift);
        if (valid) accepted += 1u;
    }
    CHECK_EQ_U64(test, accepted, 95u);
    CHECK(test, !cbind_ascii_key((uint32_t)'\n', &key_code, &shift));
    CHECK(test, !cbind_ascii_key((uint32_t)'\t', &key_code, &shift));
    accepted = 0u;
    for (uint32_t code = 0x80u; code <= 0x10FFFFu; code += 0x3FFFu) {
        if (cbind_ascii_key(code, &key_code, &shift)) accepted += 1u;
    }
    CHECK_EQ_U64(test, accepted, 0u);
    CHECK(test, !cbind_ascii_key((uint32_t)'a', NULL, &shift));
    CHECK(test, !cbind_ascii_key((uint32_t)'a', &key_code, NULL));
}

static void t_content_bind_audit_parse_check_text_refusals(ctest_t *test) {
    uint32_t events = 0u;
    uint32_t bad = 0u;
    CHECK(test, !cbind_check_text(core_str_from_cstr("a"), NULL, &bad));
    CHECK(test, !cbind_check_text(core_str_from_cstr("a"), &events, NULL));
    CHECK(test, !cbind_check_text((core_str_t){NULL, 1u}, &events, &bad));
    CHECK(test, !cbind_check_text(core_str_from_cstr("\r"), &events, &bad));
    CHECK(test, !cbind_check_text(core_str_from_cstr("\xC3\xA9"), &events, &bad));
    CHECK_EQ_U64(test, bad, 1u);
}

static void t_content_bind_audit_parse_text_blob_arguments(ctest_t *test) {
    static cbind_text_parsed parsed;
    const char *text = "{}";
    CHECK(test, !cbind_parse_text_blob(core_str_from_cstr(text), content_bind_audit_parse_scratch,
                                       sizeof content_bind_audit_parse_scratch, NULL));
    CHECK(test, !cbind_parse_text_blob(core_str_from_cstr(text), NULL,
                                       sizeof content_bind_audit_parse_scratch, &parsed));
    CHECK(test, !cbind_parse_text_blob(core_str_from_cstr(text), content_bind_audit_parse_scratch,
                                       WORK_CONTENT_TEXT_MAX - 1u, &parsed));
    CHECK(test, !cbind_parse_text_blob((core_str_t){NULL, 0u}, content_bind_audit_parse_scratch,
                                       sizeof content_bind_audit_parse_scratch, &parsed));
    content_bind_audit_parse_text_reject(test, "", 0u);
    content_bind_audit_parse_text_reject(test, text, WORK_CONTENT_TEXT_MAX + 1u);
}

static void t_content_bind_audit_parse_text_blob_shapes(ctest_t *test) {
    static const char *const bad_shapes[] = {
        "{", "[]", "\"x\"", "7", "null", "{} trailing", "{\"title\":7}", "{\"title\":null}",
        "{\"title\":{}}", "{\"title\":[]}", "{\"other\":\"x\"}", "{\"title\":\"a\",\"title\":\"b\"}",
        "{\"title\":\"a\",\"other\":\"b\"}"
    };
    for (size_t index = 0u; index < sizeof bad_shapes / sizeof bad_shapes[0]; index++) {
        content_bind_audit_parse_text_reject(test, bad_shapes[index], strlen(bad_shapes[index]));
    }
}

static void t_content_bind_audit_parse_text_blob_all_fields_accepted(ctest_t *test) {
    static const char body[] =
        "{\"title\":\"a\",\"short_text\":\"b\",\"body_text\":\"c\",\"event_date\":\"d\",\"event_time\":\"e\","
        "\"lineup\":\"f\",\"dress_code\":\"g\",\"ticket_note\":\"h\",\"event_url\":\"i\"}";
    CHECK(test, cbind_parse_text_blob((core_str_t){body, sizeof body - 1u}, content_bind_audit_parse_scratch,
                                      sizeof content_bind_audit_parse_scratch, &content_bind_audit_parse_parsed));
    CHECK_EQ_U64(test, content_bind_audit_parse_parsed.field_count, 9u);
    CHECK_EQ_U64(test, content_bind_audit_parse_parsed.untypeable_count, 0u);
}

static void t_content_bind_audit_parse_blob_key_query_refusals(ctest_t *test) {
    static const unsigned char quoted[] = "\"a\"";
    uint16_t key_code = 0u;
    uint8_t pressed = 0u;
    cbind_key_query query = {.slice = quoted, .slice_len = 3u, .key_index = 0u,
                             .scratch = content_bind_audit_parse_scratch, .scratch_cap = sizeof content_bind_audit_parse_scratch};
    CHECK(test, !cbind_blob_key_at(NULL, &key_code, &pressed));
    CHECK(test, !cbind_blob_key_at(&query, NULL, &pressed));
    CHECK(test, !cbind_blob_key_at(&query, &key_code, NULL));
    query.slice = NULL;
    CHECK(test, !cbind_blob_key_at(&query, &key_code, &pressed));
    query.slice = quoted;
    query.scratch = NULL;
    CHECK(test, !cbind_blob_key_at(&query, &key_code, &pressed));
    query.scratch = content_bind_audit_parse_scratch;
    query.scratch_cap = WORK_CONTENT_TEXT_MAX - 1u;
    CHECK(test, !cbind_blob_key_at(&query, &key_code, &pressed));
    query.scratch_cap = sizeof content_bind_audit_parse_scratch;
    query.slice_len = 1u;
    CHECK(test, !cbind_blob_key_at(&query, &key_code, &pressed));
    query.slice_len = WORK_CONTENT_TEXT_MAX + 1u;
    CHECK(test, !cbind_blob_key_at(&query, &key_code, &pressed));
}

static void t_content_bind_audit_parse_blob_key_content_refusals(ctest_t *test) {
    static const unsigned char slice_plain_a[] = "a";
    static const unsigned char slice_open[] = "\"a";
    static const unsigned char slice_close[] = "a\"";
    static const unsigned char slice_bad_escape[] = "\"bad\\q\"";
    static const unsigned char slice_number[] = "7";
    static const unsigned char slice_trailing[] = "\"a\" x";
    static const unsigned char *const slices[] = {
        slice_plain_a, slice_open, slice_close, slice_bad_escape, slice_number, slice_trailing
    };
    static const uint8_t lengths[] = {1u, 2u, 2u, 7u, 1u, 5u};
    uint16_t key_code = 0u;
    uint8_t pressed = 0u;
    for (size_t index = 0u; index < sizeof slices / sizeof slices[0]; index++) {
        cbind_key_query query = {.slice = slices[index], .slice_len = lengths[index], .key_index = 0u,
                                 .scratch = content_bind_audit_parse_scratch,
                                 .scratch_cap = sizeof content_bind_audit_parse_scratch};
        CHECK(test, !cbind_blob_key_at(&query, &key_code, &pressed));
    }
    static const unsigned char missing_slice[] = "\"a\"";
    cbind_key_query missing = {.slice = missing_slice, .slice_len = 3u, .key_index = 2u,
                               .scratch = content_bind_audit_parse_scratch,
                               .scratch_cap = sizeof content_bind_audit_parse_scratch};
    CHECK(test, !cbind_blob_key_at(&missing, &key_code, &pressed));
}

static void t_content_bind_audit_parse_media_dir_refusals(ctest_t *test) {
    static char overlong[WORK_MEDIA_DIR_MAX + 1u];
    memset(overlong, 'a', sizeof overlong);
    overlong[0] = '/';
    CHECK(test, !cbind_media_dir_ok((core_str_t){NULL, 0u}));
    CHECK(test, !cbind_media_dir_ok(core_str_from_cstr("")));
    CHECK(test, !cbind_media_dir_ok((core_str_t){overlong, sizeof overlong}));
    CHECK(test, !cbind_media_dir_ok(core_str_from_cstr("/a\r")));
    CHECK(test, !cbind_media_dir_ok(core_str_from_cstr("/a\x7F")));
    CHECK(test, !cbind_media_dir_ok(core_str_from_cstr("/a\xC3\xA9")));
    CHECK(test, cbind_media_dir_ok(core_str_from_cstr("/")));
}

static void t_content_bind_audit_parse_fail_reason_text_rows(ctest_t *test) {
    static const char *const reasons[] = {
        "", "blob missing", "blob hash mismatch", "blob length mismatch", "blob too large",
        "blob fetch failed", "text not typeable", "bad content", "media stage failed", "lease lost"
    };
    for (uint8_t code = 0u; code <= WORK_FAIL_MAX; code++) {
        CHECK_EQ_STR(test, cbind_fail_reason_text(code), reasons[code]);
    }
    CHECK_EQ_STR(test, cbind_fail_reason_text(WORK_FAIL_MAX + 1u), "bad content");
}

static void t_content_bind_audit_parse_stored_text_envelope(ctest_t *test) {
    static content_bind_state state;
    uint8_t target[32];
    uint8_t out[32];
    memset(&state, 0, sizeof state);
    memset(target, 0x11, sizeof target);
    memset(out, 0, sizeof out);
    CHECK(test, !cbind_stored_text_envelope(NULL, target, out));
    CHECK(test, !cbind_stored_text_envelope(&state, NULL, out));
    CHECK(test, !cbind_stored_text_envelope(&state, target, NULL));
    CHECK(test, !cbind_stored_text_envelope(&state, target, out));
    memcpy(state.stored_text_hash, target, 32u);
    memcpy(state.stored_text_envelope, target, 32u);
    state.stored_text_valid = 1u;
    target[0] = 0x22;
    CHECK(test, !cbind_stored_text_envelope(&state, target, out));
    target[0] = 0x11;
    state.stored_text_envelope[0] = 0x33;
    CHECK(test, cbind_stored_text_envelope(&state, target, out));
    CHECK_EQ_U64(test, out[0], 0x33);
}

static void t_content_bind_audit_parse_stored_image_envelope(ctest_t *test) {
    static content_bind_state state;
    uint8_t target[32];
    uint8_t out[32];
    memset(&state, 0, sizeof state);
    memset(target, 0x11, sizeof target);
    memset(out, 0, sizeof out);
    CHECK(test, !cbind_stored_image_envelope(NULL, 0u, target, out));
    CHECK(test, !cbind_stored_image_envelope(&state, 0u, NULL, out));
    CHECK(test, !cbind_stored_image_envelope(&state, 0u, target, NULL));
    CHECK(test, !cbind_stored_image_envelope(&state, WORK_CONTENT_IMAGES_MAX, target, out));
    CHECK(test, !cbind_stored_image_envelope(&state, 0u, target, out));
    memcpy(state.stored_image_hash[0], target, 32u);
    memcpy(state.stored_image_envelope[0], target, 32u);
    state.stored_image_mask = 1u;
    target[0] = 0x22;
    CHECK(test, !cbind_stored_image_envelope(&state, 0u, target, out));
    target[0] = 0x11;
    state.stored_image_envelope[0][0] = 0x33;
    CHECK(test, cbind_stored_image_envelope(&state, 0u, target, out));
    CHECK_EQ_U64(test, out[0], 0x33);
}

static void t_content_bind_audit_parse_state_accessors(ctest_t *test) {
    static content_bind_state state;
    memset(&state, 0, sizeof state);
    state.phase = CBIND_PHASE_STAGING;
    state.has_job = 1u;
    state.fetch_slot = 2u;
    CHECK_EQ_U64(test, cbind_phase(NULL), CBIND_PHASE_IDLE);
    CHECK(test, !cbind_has_job(NULL));
    CHECK_EQ_U64(test, cbind_fetch_slot(NULL), 0u);
    CHECK_EQ_U64(test, cbind_phase(&state), CBIND_PHASE_STAGING);
    CHECK(test, cbind_has_job(&state));
    CHECK_EQ_U64(test, cbind_fetch_slot(&state), 2u);
}

CTEST_SUITE("content_bind_audit_parse",
    {"content_bind_audit_parse_ascii_key_table", t_content_bind_audit_parse_ascii_key_table},
    {"content_bind_audit_parse_check_text_refusals", t_content_bind_audit_parse_check_text_refusals},
    {"content_bind_audit_parse_text_blob_arguments", t_content_bind_audit_parse_text_blob_arguments},
    {"content_bind_audit_parse_text_blob_shapes", t_content_bind_audit_parse_text_blob_shapes},
    {"content_bind_audit_parse_text_blob_all_fields_accepted", t_content_bind_audit_parse_text_blob_all_fields_accepted},
    {"content_bind_audit_parse_blob_key_query_refusals", t_content_bind_audit_parse_blob_key_query_refusals},
    {"content_bind_audit_parse_blob_key_content_refusals", t_content_bind_audit_parse_blob_key_content_refusals},
    {"content_bind_audit_parse_media_dir_refusals", t_content_bind_audit_parse_media_dir_refusals},
    {"content_bind_audit_parse_fail_reason_text_rows", t_content_bind_audit_parse_fail_reason_text_rows},
    {"content_bind_audit_parse_stored_text_envelope", t_content_bind_audit_parse_stored_text_envelope},
    {"content_bind_audit_parse_stored_image_envelope", t_content_bind_audit_parse_stored_image_envelope},
    {"content_bind_audit_parse_state_accessors", t_content_bind_audit_parse_state_accessors}
)
