#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "posting_ask_audit_kit.h"

enum { ASK_SIGNS_REASON = 62, ASK_SIGNS_ARGS = 65536 };

static const char ASK_SIGNS_ID[] = "10000000000000000000000000000001";
static const char ASK_SIGNS_LEAD[] = "Refused: the text has a sign that nobody can see, ";
static char ask_signs_args[ASK_SIGNS_ARGS];
static char ask_signs_words[EDITORIAL_POSTING_TAIL_MAX + 1];
static char ask_signs_long[EDITORIAL_TEXT_MAX + 1];

static void ask_signs_open(ctest_t *test) {
    posting_ask_bench_post_spec spec = {.num = 1u, .channel = 1u, .start_utc = POSTING_ASK_BENCH_START_UTC + 100, .text = "Original text"};
    posting_ask_audit_open(test);
    posting_ask_audit_grant_editor(test, 5u, 2u);
    CHECK(test, posting_ask_bench_seed_post(&spec, NULL));
    posting_ask_audit_snapshot();
}

static posting_ask_audit_call ask_signs_call(void) {
    return (posting_ask_audit_call){.tool = POSTING_TOOL_EDIT, .caller = CALL_CALLER_PERSON, .person = 5u, .args = ask_signs_args};
}

static void ask_signs_inline(const char *text) {
    (void)snprintf(ask_signs_args, sizeof ask_signs_args, "{\"post_id\":\"%s\",\"text\":\"%s\"}", ASK_SIGNS_ID, text);
}

static void ask_signs_blob(const char *text) {
    uint8_t hash[EDITORIAL_HASH_BYTES];
    char hex[65];
    posting_ask_audit_put_blob(text, (uint32_t)strlen(text), hash);
    posting_ask_audit_hash_hex(hash, hex);
    (void)snprintf(ask_signs_args, sizeof ask_signs_args, "{\"post_id\":\"%s\",\"text_blob\":{\"hash\":\"%s\",\"bytes\":%u}}", ASK_SIGNS_ID, hex,
                   (unsigned)strlen(text));
}

static void ask_signs_stored(ctest_t *test, const char *text) {
    static unsigned char wanted[EDITORIAL_DRAFT_WANTED_BYTES + EDITORIAL_TEXT_MAX];
    const posting_ask_bench *bench = posting_ask_audit_bench_ref();
    const size_t bytes = strlen(text);
    CHECK_EQ_U64(test, posting_ask_bench_count(bench, EDITORIAL_EDIT_WANTED), 1u);
    memset(wanted, 0, sizeof wanted);
    CHECK(test, posting_ask_bench_copy(bench, EDITORIAL_EDIT_WANTED, wanted, sizeof wanted));
    CHECK(test, memcmp(wanted + EDITORIAL_DRAFT_WANTED_BYTES, text, bytes) == 0 && wanted[EDITORIAL_DRAFT_WANTED_BYTES + bytes] == 0u);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->count, bytes);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->revision, 2u);
}

static void ask_signs_says(ctest_t *test, const char *words) {
    memset(ask_signs_words, 0, sizeof ask_signs_words);
    CHECK(test, posting_ask_bench_words(posting_ask_audit_bench_ref(), ask_signs_words, sizeof ask_signs_words));
    CHECK_EQ_STR(test, ask_signs_words, words);
}

static void ask_signs_edits(ctest_t *test, const char *stored, const char *words) {
    const posting_ask_audit_call call = ask_signs_call();
    posting_ask_audit_ok(test, &call);
    ask_signs_stored(test, stored);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->has_blob, 0u);
    ask_signs_says(test, words);
}

static void ask_signs_refuses(ctest_t *test, const char *place) {
    const posting_ask_audit_call call = ask_signs_call();
    posting_ask_audit_refused(test, &call, POSTING_OUTCOME_REFUSED, ASK_SIGNS_REASON);
    memset(ask_signs_words, 0, sizeof ask_signs_words);
    CHECK(test, posting_ask_bench_words(posting_ask_audit_bench_ref(), ask_signs_words, sizeof ask_signs_words));
    CHECK(test, strncmp(ask_signs_words, ASK_SIGNS_LEAD, sizeof ASK_SIGNS_LEAD - 1u) == 0);
    ask_signs_words[sizeof ASK_SIGNS_LEAD - 1u + strlen(place)] = '\0';
    CHECK_EQ_STR(test, ask_signs_words + sizeof ASK_SIGNS_LEAD - 1u, place);
}

static void t_ask_signs_an_edit_is_cleaned_and_shown(ctest_t *test) {
    static const char WORDS[] = "changed: 1 tab became a space, 1 line end CR LF became a line break.\nThe text as stored:\nDoors 22:00\nEntry 10";
    ask_signs_open(test);
    ask_signs_inline("Doors\\t22:00\\r\\nEntry 10");
    ask_signs_edits(test, "Doors 22:00\nEntry 10", WORDS);
    ask_signs_open(test);
    ask_signs_blob("Doors\t22:00\r\nEntry 10");
    ask_signs_edits(test, "Doors 22:00\nEntry 10", WORDS);
}

static void t_ask_signs_an_edit_with_an_unseen_sign_is_refused(ctest_t *test) {
    ask_signs_open(test);
    ask_signs_inline("a\\nDoors 22:00\\u2029b");
    ask_signs_refuses(test, "in line 2 after \"Doors 22:00\" (U+2029, a line break of another kind). Nothing is stored.");
    ask_signs_blob("Two\r\nfree\xe2\x80\x8b\tdrinks\r");
    ask_signs_refuses(test, "in line 2 after \"free\" (U+200B, it shows as nothing), and 1 more after it. Nothing is stored.");
}

static void t_ask_signs_a_long_text_is_not_cut_in_the_answer(ctest_t *test) {
    ask_signs_open(test);
    memset(ask_signs_long, 'a', EDITORIAL_TEXT_MAX);
    ask_signs_long[1] = '\t';
    ask_signs_blob(ask_signs_long);
    ask_signs_long[1] = ' ';
    ask_signs_edits(test, ask_signs_long,
                    "changed: 1 tab became a space.\nThe text as stored is too long for this answer: call show to read it.");
}

static bool ask_signs_rules_allow(const char *text) {
    static rules_text_answer answer;
    const rules_post_text_req req = {.bytes = (const uint8_t *)text, .length = strlen(text), .channel = 1u};
    rules_check_post_text(posting_ask_bench_rules(), &req, &answer);
    return answer.allowed == 1u;
}

static void t_ask_signs_a_term_split_by_a_tab_is_stored_as_the_term(ctest_t *test) {
    const posting_ask_audit_call call = ask_signs_call();
    ask_signs_open(test);
    CHECK_EQ_U64(test, rules_apply_term_add(posting_ask_bench_rules(), (const uint8_t *)"free drinks", 11u), 0u);
    posting_ask_audit_snapshot();
    ask_signs_inline("Two free\\tdrinks");
    posting_ask_audit_ok(test, &call);
    ask_signs_stored(test, "Two free drinks");
    CHECK(test, ask_signs_rules_allow("Two free\tdrinks") && !ask_signs_rules_allow("Two free drinks"));
}

static void t_ask_signs_a_plain_text_is_answered_as_before(ctest_t *test) {
    static const char TEXT[] = "go \xe2\x9d\xa4\xef\xb8\x8f 10\xc2\xa0" "EUR \xf0\x9f\xa5\xb0\xef\xb8\x8f\n";
    const posting_ask_audit_call call = ask_signs_call();
    uint8_t digest[SHA256_BYTES];
    char hex[65];
    ask_signs_open(test);
    ask_signs_blob(TEXT);
    posting_ask_audit_ok(test, &call);
    ask_signs_stored(test, TEXT);
    CHECK(test, sha256_of(TEXT, sizeof TEXT - 1u, digest));
    posting_ask_audit_hash_hex(digest, hex);
    CHECK_EQ_U64(test, posting_ask_audit_answer()->has_blob, 1u);
    ask_signs_says(test, hex);
}

static void t_ask_signs_a_stored_text_with_signs_is_approved_as_it_is(ctest_t *test) {
    static const char STORED[] = "Doors\t22:00\r\nEntry\xe2\x80\xa8" "10\r";
    static const posting_ask_bench_post_spec SPEC = {.num = 2u, .channel = 1u, .start_utc = POSTING_ASK_BENCH_START_UTC + 200, .text = STORED};
    posting_ask_audit_call call = ask_signs_call();
    uint8_t hash[EDITORIAL_HASH_BYTES];
    char hex[65];
    ask_signs_open(test);
    posting_ask_audit_grant_approver(test, 5u, 1u);
    CHECK(test, posting_ask_bench_seed_post(&SPEC, hash) && posting_ask_bench_approval_hash(1u, hash));
    posting_ask_audit_snapshot();
    posting_ask_audit_hash_hex(hash, hex);
    (void)snprintf(ask_signs_args, sizeof ask_signs_args, "{\"post_id\":\"10000000000000000000000000000002\",\"content_hash\":\"%s\"}", hex);
    call.tool = POSTING_TOOL_APPROVE;
    posting_ask_audit_ok(test, &call);
    CHECK_EQ_U64(test, posting_ask_bench_count(posting_ask_audit_bench_ref(), EDITORIAL_APPROVE_WANTED), 1u);
    CHECK(test, strncmp(hex, "1b9e347fed8cc7c3893ba896", 24u) == 0);
}

CTEST_SUITE("posting_ask_signs",
            {"an_edit_is_cleaned_and_shown", t_ask_signs_an_edit_is_cleaned_and_shown},
            {"an_edit_with_an_unseen_sign_is_refused", t_ask_signs_an_edit_with_an_unseen_sign_is_refused},
            {"a_long_text_is_not_cut_in_the_answer", t_ask_signs_a_long_text_is_not_cut_in_the_answer},
            {"a_term_split_by_a_tab_is_stored_as_the_term", t_ask_signs_a_term_split_by_a_tab_is_stored_as_the_term},
            {"a_stored_text_with_signs_is_approved_as_it_is", t_ask_signs_a_stored_text_with_signs_is_approved_as_it_is},
            {"a_plain_text_is_answered_as_before", t_ask_signs_a_plain_text_is_answered_as_before})
