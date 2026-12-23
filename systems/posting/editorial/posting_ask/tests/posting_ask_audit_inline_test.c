#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "posting_ask_audit_kit.h"

static const char INLINE_EDIT_ID[] = "10000000000000000000000000000001";
static char inline_edit_args[16384];
static char inline_edit_text[8196];

static void inline_edit_setup(ctest_t *test) {
    posting_ask_bench_post_spec spec = {.num = 1u, .channel = 1u, .start_utc = POSTING_ASK_BENCH_START_UTC + 100,
                                        .text = "Original text"};
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    CHECK(test, posting_ask_bench_seed_post(&spec, NULL));
    posting_ask_audit_snapshot();
}

static posting_ask_audit_call inline_edit_call(const char *value) {
    (void)snprintf(inline_edit_args, sizeof inline_edit_args, "{\"post_id\":\"%s\",\"text\":%s}",
                   INLINE_EDIT_ID, value);
    return (posting_ask_audit_call){.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u,
                                    .args = inline_edit_args};
}

static const char *inline_edit_letters(uint32_t length) {
    memset(inline_edit_text, 'a', sizeof inline_edit_text);
    inline_edit_text[0] = '"';
    inline_edit_text[length + 1u] = '"';
    inline_edit_text[length + 2u] = '\0';
    return inline_edit_text;
}

static const unsigned char *inline_edit_output(uint16_t kind, uint32_t *length) {
    const posting_ask_bench *bench = posting_ask_audit_bench_ref();
    for (uint32_t idx = 0; idx < evtest_output_count(&bench->kit.bench); idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&bench->kit.bench, idx, &head, &payload) && head.kind == kind) {
            *length = head.len;
            return payload;
        }
    }
    *length = 0;
    return NULL;
}

static void inline_edit_expect_wanted(ctest_t *test, const char *text, uint32_t bytes) {
    uint32_t length = 0;
    const unsigned char *wanted = inline_edit_output(EDITORIAL_EDIT_WANTED, &length);
    uint8_t digest[SHA256_BYTES];
    char digest_hex[65];
    CHECK_EQ_U64(test, evtest_output_count(&posting_ask_audit_bench_ref()->kit.bench), 3u);
    CHECK_EQ_U64(test, length, EDITORIAL_DRAFT_WANTED_BYTES + bytes);
    if (wanted == NULL || length != EDITORIAL_DRAFT_WANTED_BYTES + bytes) return;
    CHECK(test, memcmp(wanted + EDITORIAL_DRAFT_WANTED_BYTES, text, bytes) == 0);
    CHECK(test, sha256_of(text, bytes, digest));
    posting_ask_audit_hash_hex(digest, digest_hex);
    wanted = inline_edit_output(EDITORIAL_POSTING_ANSWERED, &length);
    CHECK_EQ_U64(test, length, EDITORIAL_POSTING_ANSWERED_BYTES + 64u);
    if (wanted == NULL || length != EDITORIAL_POSTING_ANSWERED_BYTES + 64u) return;
    CHECK(test, memcmp(wanted + EDITORIAL_POSTING_ANSWERED_BYTES, digest_hex, 64u) == 0);
}

static void inline_edit_accept(ctest_t *test, const char *value, const char *text, uint32_t bytes) {
    posting_ask_audit_call call = inline_edit_call(value);
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, bytes);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 2u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->has_blob, 1u);
    inline_edit_expect_wanted(test, text, bytes);
}

static void inline_edit_refuse(ctest_t *test, const char *value, uint8_t outcome, uint8_t reason) {
    posting_ask_audit_call call = inline_edit_call(value);
    posting_ask_audit_refused(test, &call, outcome, reason);
}

static void t_inline_edit_refuses_a_text_that_says_nothing(ctest_t *test) {
    static const char *const values[] = {"\"\"", "\"   \"", "\"\\n\\r\\n\\t\"", "\"\\u00a0\\u2003\\u3000\"",
                                         "\"\\u200b\\u200e\\u2060\\ufeff\""};
    inline_edit_setup(test);
    for (uint32_t idx = 0; idx < sizeof values / sizeof values[0]; idx++) {
        inline_edit_refuse(test, values[idx], POSTING_OUTCOME_REFUSED, POSTING_REASON_NO_TEXT);
    }
}

static void t_inline_edit_refuses_a_blob_that_says_nothing(ctest_t *test) {
    static const char *const texts[] = {"", " \n "};
    uint8_t hash[EDITORIAL_HASH_BYTES];
    char hex[65];
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = inline_edit_args};
    inline_edit_setup(test);
    for (uint32_t idx = 0; idx < sizeof texts / sizeof texts[0]; idx++) {
        uint32_t length = (uint32_t)strlen(texts[idx]);
        CHECK(test, sha256_of(texts[idx], length, hash));
        if (length > 0u) posting_ask_audit_put_blob(texts[idx], length, hash);
        posting_ask_audit_hash_hex(hash, hex);
        (void)snprintf(inline_edit_args, sizeof inline_edit_args,
                       "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":%u}}", INLINE_EDIT_ID, hex, length);
        posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, POSTING_REASON_NO_TEXT);
    }
}

static void t_inline_edit_approve_refuses_a_draft_without_a_text(ctest_t *test) {
    static const char *const texts[] = {"", " \n\xE2\x80\x8B"};
    static char words[1024];
    for (uint32_t idx = 0; idx < sizeof texts / sizeof texts[0]; idx++) {
        posting_ask_bench_post_spec spec = {.num = 1u, .channel = 1u, .start_utc = POSTING_ASK_BENCH_START_UTC + 100,
                                            .text = texts[idx]};
        uint8_t hash[EDITORIAL_HASH_BYTES];
        char hex[65];
        posting_ask_audit_call call = {.tool = POSTING_TOOL_APPROVE, .caller = CALL_CALLER_PERSON, .person = 5u,
                                       .args = inline_edit_args};
        posting_ask_audit_open(test);
        posting_ask_audit_grant_approver(test, 5u, 1u);
        CHECK(test, posting_ask_bench_seed_post(&spec, hash));
        posting_ask_audit_hash_hex(hash, hex);
        (void)snprintf(inline_edit_args, sizeof inline_edit_args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}",
                       INLINE_EDIT_ID, hex);
        posting_ask_audit_snapshot();
        posting_ask_audit_run(test, &call);
        CHECK_EQ_U64(test, posting_ask_audit_answer()->outcome, POSTING_OUTCOME_REFUSED);
        CHECK_EQ_U64(test, posting_ask_audit_answer()->reason, POSTING_REASON_APPROVAL_REFUSED);
        CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_APPROVE_WANTED), 0u);
        CHECK(test, posting_ask_bench_words(posting_ask_audit_bench_ref(), words, sizeof words));
        CHECK(test, strstr(words, "the text of this post is empty. Call edit with text set to the whole text") != NULL);
    }
}

static void t_inline_edit_accepts_one_byte(ctest_t *test) {
    inline_edit_setup(test);
    inline_edit_accept(test, "\"z\"", "z", 1u);
}

static void t_inline_edit_accepts_8192_bytes(ctest_t *test) {
    static char expected[8192];
    memset(expected, 'a', sizeof expected);
    inline_edit_setup(test);
    inline_edit_accept(test, inline_edit_letters(8192u), expected, 8192u);
}

static void t_inline_edit_refuses_8193_bytes(ctest_t *test) {
    inline_edit_setup(test);
    inline_edit_refuse(test, inline_edit_letters(8193u), POSTING_OUTCOME_REFUSED, 3u);
}

static void t_inline_edit_keeps_cyrillic_and_line_feeds(ctest_t *test) {
    static const char expected[] = "\xD0\x9D\xD0\xBE\xD1\x89\n\xD0\xB6\n";
    inline_edit_setup(test);
    inline_edit_accept(test, "\"\xD0\x9D\xD0\xBE\xD1\x89\\n\\u0436\\n\"", expected, 10u);
}

static void t_inline_edit_refuses_text_and_blob_together(ctest_t *test) {
    inline_edit_setup(test);
    inline_edit_refuse(test, "\"x\",\"text_blob\":{\"hash\":\"aa\",\"bytes\":0}", POSTING_OUTCOME_INVALID, 35u);
    inline_edit_refuse(test, "\"x\",\"text_blob\":null", POSTING_OUTCOME_INVALID, 35u);
}

static void t_inline_edit_refuses_neither_text_nor_blob(ctest_t *test) {
    posting_ask_audit_call call = {.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u,
                                   .args = "{\"post_id\":\"10000000000000000000000000000001\"}"};
    inline_edit_setup(test);
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, 39u);
}

static void t_inline_edit_refuses_text_that_is_not_a_string(ctest_t *test) {
    static const char *const values[] = {"7", "true", "null", "[]", "{}"};
    inline_edit_setup(test);
    for (uint32_t idx = 0; idx < sizeof values / sizeof values[0]; idx++) {
        inline_edit_refuse(test, values[idx], POSTING_OUTCOME_INVALID, 35u);
    }
}

static void t_inline_edit_refuses_invalid_utf8_text(ctest_t *test) {
    static const char *const values[] = {"\"bad \xFF byte\"", "\"a \\\" b \xC3\"", "\"\\ud800\""};
    inline_edit_setup(test);
    for (uint32_t idx = 0; idx < sizeof values / sizeof values[0]; idx++) {
        inline_edit_refuse(test, values[idx], POSTING_OUTCOME_REFUSED, 47u);
    }
}

static void t_inline_edit_invalid_utf8_outside_text_is_bad_arguments(ctest_t *test) {
    inline_edit_setup(test);
    inline_edit_refuse(test, "\"x\",\"images\":[\"\xFF\"]", POSTING_OUTCOME_INVALID, 35u);
}

static void t_inline_edit_refuses_approved_post(ctest_t *test) {
    inline_edit_setup(test);
    posting_ask_bench_posts()->entries[0].state = EDITORIAL_POST_APPROVED_STATE;
    posting_ask_audit_snapshot();
    inline_edit_refuse(test, "\"x\"", POSTING_OUTCOME_REFUSED, 6u);
}

static void t_inline_edit_refuses_revision_at_maximum(ctest_t *test) {
    inline_edit_setup(test);
    posting_ask_bench_posts()->entries[0].revision = UINT32_MAX;
    posting_ask_audit_snapshot();
    inline_edit_refuse(test, "\"x\"", POSTING_OUTCOME_REFUSED, 7u);
}

static void t_inline_edit_audit_record_holds_no_text(ctest_t *test) {
    uint32_t length = 0;
    const unsigned char *audit;
    inline_edit_setup(test);
    inline_edit_accept(test, "\"qqqqqqqq\"", "qqqqqqqq", 8u);
    audit = inline_edit_output(EDITORIAL_POSTING_AUDITED, &length);
    CHECK_EQ_U64(test, length, 32u);
    for (uint32_t idx = 0; audit != NULL && idx < length; idx++) CHECK(test, audit[idx] != 'q');
}

CTEST_SUITE("posting_ask_audit_inline",
            {"inline_edit_refuses_a_text_that_says_nothing", t_inline_edit_refuses_a_text_that_says_nothing},
            {"inline_edit_refuses_a_blob_that_says_nothing", t_inline_edit_refuses_a_blob_that_says_nothing},
            {"inline_edit_approve_refuses_a_draft_without_a_text", t_inline_edit_approve_refuses_a_draft_without_a_text},
            {"inline_edit_accepts_one_byte", t_inline_edit_accepts_one_byte},
            {"inline_edit_accepts_8192_bytes", t_inline_edit_accepts_8192_bytes},
            {"inline_edit_refuses_8193_bytes", t_inline_edit_refuses_8193_bytes},
            {"inline_edit_keeps_cyrillic_and_line_feeds", t_inline_edit_keeps_cyrillic_and_line_feeds},
            {"inline_edit_refuses_text_and_blob_together", t_inline_edit_refuses_text_and_blob_together},
            {"inline_edit_refuses_neither_text_nor_blob", t_inline_edit_refuses_neither_text_nor_blob},
            {"inline_edit_refuses_text_that_is_not_a_string", t_inline_edit_refuses_text_that_is_not_a_string},
            {"inline_edit_refuses_invalid_utf8_text", t_inline_edit_refuses_invalid_utf8_text},
            {"inline_edit_invalid_utf8_outside_text_is_bad_arguments",
             t_inline_edit_invalid_utf8_outside_text_is_bad_arguments},
            {"inline_edit_refuses_approved_post", t_inline_edit_refuses_approved_post},
            {"inline_edit_refuses_revision_at_maximum", t_inline_edit_refuses_revision_at_maximum},
            {"inline_edit_audit_record_holds_no_text", t_inline_edit_audit_record_holds_no_text})
