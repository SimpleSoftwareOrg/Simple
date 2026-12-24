#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/shared/key_plan/key_plan.h"
#include "systems/desk/work/content_bind/content_bind.h"

static unsigned char content_bind_audit_parse_scratch[CBIND_JPULL_SCRATCH];
static cbind_text_parsed content_bind_audit_parse_parsed;

static void content_bind_audit_parse_text_reject(ctest_t *test, const char *text, size_t text_len) {
    CHECK(test, !cbind_parse_text_blob((core_str_t){text, text_len}, content_bind_audit_parse_scratch,
                                       sizeof content_bind_audit_parse_scratch, &content_bind_audit_parse_parsed));
}

typedef struct audit_parse_example {
    const char *text;
    uint8_t taken;
} audit_parse_example;

static const audit_parse_example audit_parse_examples[40] = {
    {"\x61", 1}, {"\x5A", 1}, {"\x30", 1}, {"\x20", 1}, {"\x0A", 0}, {"\x09", 0}, {"\x22", 1}, {"\x5C", 1},
    {"\x7E", 1}, {"\xC3\xA9", 0}, {"\xD1\x9D", 0}, {"\xD0\x96", 1}, {"\xD1\x8F", 1}, {"\xD1\x89", 1},
    {"\xD1\x8E", 1}, {"\xE2\x80\x9E", 1}, {"\xE2\x80\x9C", 1}, {"\xE2\x80\x93", 1}, {"\xE2\x82\xAC", 1},
    {"\xE2\x84\x96", 1}, {"\xE2\x80\xA6", 1}, {"\xF0\x9F\x8E\x89", 0}, {"\xE4\xB8\xAD", 0}, {"\xE2\x80\x8B", 0},
    {"\xE2\x81\xA0", 0}, {"\xC2\xA0", 0}, {"\xF4\x8F\xBF\xBD", 0}, {"\xE2\x80\xA9", 0}, {"\xE2\x80\xAF", 0},
    {"\xE2\x81\xA5", 0}, {"\xE2\x81\xAA", 0}, {"\x0D", 0}, {"\x01", 0}, {"\x7F", 0}, {"\xC2\x85", 0},
    {"\xC2\x9F", 0}, {"\xE2\x80\xAA", 0}, {"\xE2\x80\xAE", 0}, {"\xE2\x81\xA6", 0}, {"\xE2\x81\xA9", 0},
};

static void t_content_bind_audit_parse_the_40_examples(ctest_t *test) {
    for (size_t index = 0u; index < 40u; index++) {
        uint32_t events = 0u;
        uint32_t bad = 0u;
        bool taken = cbind_check_text(core_str_from_cstr(audit_parse_examples[index].text), &events, &bad);
        CHECK_EQ_U64(test, taken ? 1u : 0u, audit_parse_examples[index].taken);
        CHECK_EQ_U64(test, bad, audit_parse_examples[index].taken == 0u ? 1u : 0u);
        CHECK(test, (events > 0u) == (audit_parse_examples[index].taken != 0u));
    }
}

static char audit_parse_blob[WORK_CONTENT_TEXT_MAX + 2u];

static uint32_t audit_parse_make_blob(const char *unit, uint32_t copies) {
    uint32_t used = 1u;
    size_t length = strlen(unit);
    audit_parse_blob[0] = '"';
    for (uint32_t copy = 0u; copy < copies; copy++) {
        memcpy(audit_parse_blob + used, unit, length);
        used += (uint32_t)length;
    }
    audit_parse_blob[used] = '"';
    return used + 1u;
}

static bool audit_parse_key(uint32_t blob_len, uint32_t key_index, key_plan_step *step) {
    cbind_key_query query = {(const unsigned char *)audit_parse_blob, blob_len, key_index,
                             content_bind_audit_parse_scratch, sizeof content_bind_audit_parse_scratch};
    return cbind_blob_key_at(&query, &step->key_code, &step->pressed);
}

static void audit_parse_check_long(ctest_t *test, const char *unit, uint32_t copies) {
    uint32_t events = 0u;
    uint32_t bad = 0u;
    uint32_t blob_len = audit_parse_make_blob(unit, copies);
    key_plan_step step = {0};
    CHECK(test, cbind_check_text((core_str_t){audit_parse_blob + 1u, blob_len - 2u}, &events, &bad));
    CHECK(test, events >= copies * 2u);
    CHECK(test, events <= (blob_len - 2u) * 4u);
    CHECK(test, audit_parse_key(blob_len, 0u, &step) && step.pressed == 1u);
    CHECK(test, audit_parse_key(blob_len, events - 1u, &step) && step.pressed == 0u);
    CHECK(test, !audit_parse_key(blob_len, events, &step));
}

static void t_content_bind_audit_parse_long_texts(ctest_t *test) {
    audit_parse_check_long(test, "\xD0\x96", 4000u);
    audit_parse_check_long(test, "\xD0\x96\xD1\x8F ", 1000u);
}

static void t_content_bind_audit_parse_8192_bytes_and_one_more(ctest_t *test) {
    static cbind_text_parsed parsed;
    const char *head = "{\"title\":\"";
    size_t head_len = strlen(head);
    memcpy(audit_parse_blob, head, head_len);
    memset(audit_parse_blob + head_len, 'a', WORK_CONTENT_TEXT_MAX - head_len);
    memcpy(audit_parse_blob + WORK_CONTENT_TEXT_MAX - 2u, "\"}", 2u);
    CHECK(test, cbind_parse_text_blob((core_str_t){audit_parse_blob, WORK_CONTENT_TEXT_MAX},
                                      content_bind_audit_parse_scratch, sizeof content_bind_audit_parse_scratch,
                                      &parsed));
    memcpy(audit_parse_blob + WORK_CONTENT_TEXT_MAX - 2u, "a\"}", 3u);
    CHECK(test, !cbind_parse_text_blob((core_str_t){audit_parse_blob, WORK_CONTENT_TEXT_MAX + 1u},
                                       content_bind_audit_parse_scratch, sizeof content_bind_audit_parse_scratch,
                                       &parsed));
}

static bool audit_parse_has_a_key(const char *escaped) {
    uint32_t blob_len = audit_parse_make_blob(escaped, 1u);
    key_plan_step step = {0};
    return audit_parse_key(blob_len, 0u, &step);
}

static void t_content_bind_audit_parse_no_escape_brings_a_key_in(ctest_t *test) {
    char escaped[8] = {'\\', 'u', '0', '0', '0', '0', '\0', '\0'};
    static const char hex[] = "0123456789abcdef";
    for (uint32_t code = 0u; code <= 0x9Fu; code++) {
        if (code >= 0x20u && code < 0x7Fu) continue;
        escaped[4] = hex[code >> 4u];
        escaped[5] = hex[code & 15u];
        CHECK(test, !audit_parse_has_a_key(escaped));
    }
    CHECK(test, !audit_parse_has_a_key("\\r"));
    CHECK(test, !audit_parse_has_a_key("\\b"));
    CHECK(test, !audit_parse_has_a_key("\\f"));
    CHECK(test, !audit_parse_has_a_key("\\u202e"));
}

static bool audit_parse_keys_are_the_plan(uint32_t code, uint32_t blob_len) {
    key_plan_step plan[KEY_PLAN_STEPS_MAX];
    key_plan_step step = {0};
    uint32_t count = key_plan_code_point(code, plan);
    for (uint32_t index = 0u; index < count; index++) {
        if (!audit_parse_key(blob_len, index, &step)) return false;
        if (step.key_code != plan[index].key_code || step.pressed != plan[index].pressed) return false;
    }
    return !audit_parse_key(blob_len, count, &step);
}

static void t_content_bind_audit_parse_every_key_is_the_key_plans(ctest_t *test) {
    for (size_t index = 0u; index < 40u; index++) {
        uint32_t code = 0u;
        const char *text = audit_parse_examples[index].text;
        if (audit_parse_examples[index].taken == 0u || text[0] < ' ') continue;
        if (text[0] == '"' || text[0] == '\\') continue;
        CHECK(test, key_plan_decode((const uint8_t *)text, strlen(text), &code) > 0u);
        CHECK(test, audit_parse_keys_are_the_plan(code, audit_parse_make_blob(text, 1u)));
    }
}

static void t_content_bind_audit_parse_check_text_refusals(ctest_t *test) {
    uint32_t events = 0u;
    uint32_t bad = 0u;
    CHECK(test, !cbind_check_text(core_str_from_cstr("a"), NULL, &bad));
    CHECK(test, !cbind_check_text(core_str_from_cstr("a"), &events, NULL));
    CHECK(test, !cbind_check_text((core_str_t){NULL, 1u}, &events, &bad));
    CHECK(test, !cbind_check_text(core_str_from_cstr("\r"), &events, &bad));
    CHECK(test, !cbind_check_text(core_str_from_cstr("\xE2\x80\xAE"), &events, &bad));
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
    {"long_texts", t_content_bind_audit_parse_long_texts},
            {"8192_bytes_and_one_more", t_content_bind_audit_parse_8192_bytes_and_one_more},
            {"no_escape_brings_a_key_in", t_content_bind_audit_parse_no_escape_brings_a_key_in},
            {"every_key_is_the_key_plans", t_content_bind_audit_parse_every_key_is_the_key_plans},
            {"the_40_examples", t_content_bind_audit_parse_the_40_examples},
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
