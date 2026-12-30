#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posting_compose/tests/posting_compose_bench.h"

static const char COMPOSE_ARGS[] =
    "{\"key\":\"week-40\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":1800000000,\"text\":\"Hello week\"}";

static char compose_reply_text[POSTING_COMPOSE_BENCH_REPLY_BYTES];
static char compose_sent_args[65536];
static char compose_sent_text[16384];
static char compose_expected[256];
static posting_compose_bench_draft compose_draft;

static void posting_compose_test_refused(ctest_t *test, uint8_t outcome, uint8_t reason, const char *words) {
    editorial_posting_audited audit;
    uint8_t is_error = 0;
    CHECK_EQ_U64(test, posting_compose_bench_total(), 2);
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_POSTING_AUDITED), 1);
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_CALL_REPLY), 1);
    CHECK(test, posting_compose_bench_audit(&audit));
    CHECK_EQ_U64(test, audit.action, 2);
    CHECK_EQ_U64(test, audit.outcome, outcome);
    CHECK_EQ_U64(test, audit.reason, reason);
    CHECK(test, posting_compose_bench_reply(compose_reply_text, &is_error));
    CHECK_EQ_U64(test, is_error, 1);
    CHECK_EQ_STR(test, compose_reply_text, words);
}

static void posting_compose_test_send_text(ctest_t *test, const char *key) {
    int length = snprintf(compose_sent_args, sizeof compose_sent_args,
                          "{\"key\":\"%s\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":1800000000,\"text\":\"%s\"}",
                          key, compose_sent_text);
    CHECK(test, length > 0);
    CHECK_EQ_I64(test, posting_compose_bench_ask(compose_sent_args), EVTEST_OK);
}

static void posting_compose_test_repeat(const char *unit, uint32_t count) {
    size_t width = strlen(unit);
    for (uint32_t index = 0; index < count; index++) memcpy(compose_sent_text + index * width, unit, width);
    compose_sent_text[count * width] = '\0';
}

static void posting_compose_test_shown_id(const uint8_t *post_id, char out[33]) {
    for (size_t index = 0; index < 16; index++) (void)snprintf(out + index * 2u, 3u, "%02x", post_id[index]);
}

static void t_posting_compose_event_id_is_the_labelled_hash(ctest_t *test) {
    static const uint8_t named[] = {'C', 'O', 'M', 'P', 'O', 'S', 'E', 1, 2, 'w', 'e', 'e', 'k', '-', '4', '0'};
    uint8_t digest[SHA256_BYTES];
    uint8_t event_id[16];
    CHECK(test, sha256_of(named, sizeof named, digest));
    CHECK(test, posting_compose_event_id(2, core_str_from_cstr("week-40"), event_id));
    CHECK_EQ_MEM(test, event_id, 8, "NOEVNT\0", 8);
    CHECK_EQ_MEM(test, event_id + 8, 8, digest + 8, 8);
    CHECK(test, posting_compose_event_id(3, core_str_from_cstr("week-40"), event_id));
    CHECK_EQ_MEM(test, event_id, 8, "NOEVNT\0", 8);
    CHECK(test, memcmp(event_id + 8, digest + 8, 8) != 0);
    CHECK(test, !posting_compose_event_id(2, core_str_from_cstr(""), event_id));
    CHECK(test, !posting_compose_event_id(2, core_str_from_cstr("week-40"), NULL));
}

static void posting_compose_test_text_and_ids(ctest_t *test) {
    uint8_t digest[SHA256_BYTES];
    uint8_t event_id[16];
    uint8_t post_id[16];
    CHECK(test, posting_compose_event_id(2, core_str_from_cstr("week-40"), event_id));
    CHECK(test, drafting_post_id(event_id, 1, "en", post_id));
    CHECK(test, sha256_of("Hello week", 10, digest));
    CHECK(test, memcmp(compose_draft.wanted.event_id, event_id, 16) == 0);
    CHECK(test, memcmp(compose_draft.wanted.post_id, post_id, 16) == 0);
    CHECK(test, memcmp(compose_draft.wanted.source_hash, digest, 32) == 0);
    CHECK(test, core_str_eq(compose_draft.text, core_str_from_cstr("Hello week")));
}

static void t_posting_compose_accepts_one_draft(ctest_t *test) {
    CHECK(test, posting_compose_bench_open());
    CHECK_EQ_I64(test, posting_compose_bench_ask(COMPOSE_ARGS), EVTEST_OK);
    CHECK_EQ_U64(test, posting_compose_bench_total(), 3);
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_DRAFT_WANTED), 1);
    CHECK(test, posting_compose_bench_wanted(&compose_draft));
    posting_compose_test_text_and_ids(test);
    CHECK_EQ_U64(test, compose_draft.wanted.text_bytes, 10);
    CHECK_EQ_I64(test, compose_draft.wanted.event_start_utc, 1800000000);
    CHECK_EQ_U64(test, compose_draft.wanted.revision, 1);
    CHECK_EQ_U64(test, compose_draft.wanted.editor, 5);
    CHECK_EQ_U64(test, compose_draft.wanted.channel, 1);
    CHECK_EQ_U64(test, compose_draft.wanted.brand, 2);
    CHECK_EQ_U64(test, compose_draft.wanted.kind, 0);
    CHECK_EQ_U64(test, compose_draft.wanted.image_count, 0);
    CHECK_EQ_U64(test, compose_draft.wanted.origin, 2);
    CHECK_EQ_U64(test, compose_draft.wanted.actor, 2);
    CHECK(test, memcmp(compose_draft.wanted.lang, "en", 2) == 0);
}

static void t_posting_compose_answers_with_the_post_and_next_action(ctest_t *test) {
    editorial_posting_audited audit;
    char shown[33];
    uint8_t is_error = 1;
    CHECK(test, posting_compose_bench_open());
    CHECK_EQ_I64(test, posting_compose_bench_ask(COMPOSE_ARGS), EVTEST_OK);
    CHECK(test, posting_compose_bench_wanted(&compose_draft));
    CHECK(test, posting_compose_bench_audit(&audit));
    CHECK(test, memcmp(audit.post_id, compose_draft.wanted.post_id, 16) == 0);
    CHECK_EQ_U64(test, audit.call_conn, 9);
    CHECK_EQ_U64(test, audit.person, 5);
    CHECK_EQ_U64(test, audit.action, 2);
    CHECK_EQ_U64(test, audit.caller, 1);
    CHECK_EQ_U64(test, audit.outcome, 1);
    CHECK_EQ_U64(test, audit.reason, 0);
    posting_compose_test_shown_id(compose_draft.wanted.post_id, shown);
    (void)snprintf(compose_expected, sizeof compose_expected,
                   "post: %s\nrevision: 1\nnext: show the post, then approve it with the content hash shown\n"
                   "followed: a change to an event of 2027-01-15 to 2027-01-21 holds this post until it is approved again,"
                   " and is listed in alerts\n", shown);
    CHECK(test, posting_compose_bench_reply(compose_reply_text, &is_error));
    CHECK_EQ_U64(test, is_error, 0);
    CHECK_EQ_STR(test, compose_reply_text, compose_expected);
}

static void t_posting_compose_same_key_is_refused(ctest_t *test) {
    editorial_posting_audited audit;
    char shown[33];
    CHECK(test, posting_compose_bench_open());
    CHECK_EQ_I64(test, posting_compose_bench_ask(COMPOSE_ARGS), EVTEST_OK);
    CHECK(test, posting_compose_bench_wanted(&compose_draft));
    CHECK(test, posting_compose_bench_keep());
    posting_compose_test_shown_id(compose_draft.wanted.post_id, shown);
    (void)snprintf(compose_expected, sizeof compose_expected,
                   "Refused: a post with this key exists; edit it instead.\npost: %s\n", shown);
    memcpy(compose_sent_text, "Another text", sizeof "Another text");
    posting_compose_test_send_text(test, "week-40");
    posting_compose_test_refused(test, 2, 6, compose_expected);
    CHECK(test, posting_compose_bench_audit(&audit));
    CHECK(test, memcmp(audit.post_id, compose_draft.wanted.post_id, 16) == 0);
    posting_compose_test_send_text(test, "week-41");
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_DRAFT_WANTED), 1);
}

static void t_posting_compose_key_holds_per_channel_brand_and_lang(ctest_t *test) {
    static const char *const others[] = {
        "{\"key\":\"week-40\",\"channel\":2,\"lang\":\"en\",\"brand\":2,\"start_utc\":1,\"text\":\"a\"}",
        "{\"key\":\"week-40\",\"channel\":1,\"lang\":\"bg\",\"brand\":2,\"start_utc\":1,\"text\":\"a\"}",
        "{\"key\":\"week-40\",\"channel\":1,\"lang\":\"en\",\"brand\":3,\"start_utc\":1,\"text\":\"a\"}"};
    CHECK(test, posting_compose_bench_open());
    posting_compose_bench_channel(2, 0, 1);
    CHECK_EQ_I64(test, posting_compose_bench_ask(COMPOSE_ARGS), EVTEST_OK);
    CHECK(test, posting_compose_bench_keep());
    for (size_t index = 0; index < 3; index++) {
        CHECK_EQ_I64(test, posting_compose_bench_ask(others[index]), EVTEST_OK);
        CHECK(test, posting_compose_bench_keep());
        CHECK_EQ_I64(test, posting_compose_bench_ask(others[index]), EVTEST_OK);
        CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_DRAFT_WANTED), 0);
    }
    CHECK_EQ_U64(test, posting_compose_bench_posts()->count, 4);
}

static void posting_compose_test_as(ctest_t *test, uint32_t person, uint8_t caller) {
    posting_compose_bench_call call = {.args = core_str_from_cstr(COMPOSE_ARGS), .person = person, .tool = 22,
                                       .caller = caller};
    CHECK_EQ_I64(test, posting_compose_bench_submit(&call), EVTEST_OK);
}

static void t_posting_compose_needs_a_person_who_edits(ctest_t *test) {
    static const char caller_words[] = "Refused: only an active person may use the posting tool.\n";
    static const char role_words[] = "Refused: you do not have permission for this posting action.\n";
    CHECK(test, posting_compose_bench_open());
    posting_compose_test_as(test, 5, 2);
    posting_compose_test_refused(test, 2, 30, caller_words);
    posting_compose_test_as(test, 5, 3);
    posting_compose_test_refused(test, 2, 30, caller_words);
    posting_compose_test_as(test, 0, 1);
    posting_compose_test_refused(test, 2, 30, caller_words);
    posting_compose_test_as(test, 6, 1);
    posting_compose_test_refused(test, 2, 31, role_words);
    posting_compose_test_as(test, 77, 1);
    posting_compose_test_refused(test, 2, 31, role_words);
}

static void t_posting_compose_ignores_other_tools(ctest_t *test) {
    posting_compose_bench_call call = {.args = core_str_from_cstr(COMPOSE_ARGS), .person = 5, .caller = 1};
    CHECK(test, posting_compose_bench_open());
    for (uint16_t tool = 0; tool < 32; tool++) {
        call.tool = tool;
        CHECK_EQ_I64(test, posting_compose_bench_submit(&call), EVTEST_OK);
        CHECK_EQ_U64(test, posting_compose_bench_total(), tool == 22 ? 3 : 0);
    }
}

static void t_posting_compose_channel_must_be_set_and_enabled(ctest_t *test) {
    static const char words[] = "Refused: the channel is not set up or is disabled.\n";
    CHECK(test, posting_compose_bench_open());
    posting_compose_bench_channel(1, 0, 0);
    CHECK_EQ_I64(test, posting_compose_bench_ask(COMPOSE_ARGS), EVTEST_OK);
    posting_compose_test_refused(test, 2, 2, words);
    posting_compose_bench_channel(1, 0, 1);
    posting_compose_bench_content()->channels[0].has_desc = 0;
    CHECK_EQ_I64(test, posting_compose_bench_ask(COMPOSE_ARGS), EVTEST_OK);
    posting_compose_test_refused(test, 2, 2, words);
    posting_compose_bench_content()->channels[0].has_set = 0;
    CHECK_EQ_I64(test, posting_compose_bench_ask(COMPOSE_ARGS), EVTEST_OK);
    posting_compose_test_refused(test, 2, 2, words);
}

static void t_posting_compose_checks_the_channel_rules(ctest_t *test) {
    static const uint8_t term[] = "lantern";
    rules_cadence_set cadence = {.max_per_day = 1, .channel = 1, .forbid_prices = 1};
    CHECK(test, posting_compose_bench_open());
    CHECK_EQ_U64(test, rules_apply_term_add(posting_compose_bench_rules(), term, sizeof term - 1u), RULES_OK);
    memcpy(compose_sent_text, "A lantern walk", sizeof "A lantern walk");
    posting_compose_test_send_text(test, "terms");
    posting_compose_test_refused(
        test, 2, 45,
        "Refused: the text contains \"lantern\", a word from the club's list. Change it, or remove the word with "
        "posting_rule_set with kind term_remove.\n");
    memcpy(compose_sent_text, "Entry 15 EUR", sizeof "Entry 15 EUR");
    CHECK_EQ_U64(test, rules_apply_cadence(posting_compose_bench_rules(), &cadence), RULES_OK);
    posting_compose_test_send_text(test, "price");
    posting_compose_test_refused(
        test, 2, 46, "Refused: the text contains \"15 EUR\", and this channel takes no prices. Change it.\n");
    CHECK_EQ_U64(test, posting_compose_bench_posts()->count, 0);
}

static void t_posting_compose_quotes_embedded_marks_and_updates_finding(ctest_t *test) {
    static const uint8_t term[] = "say \"hi\"";
    rules_cadence_set cadence = {.max_per_day = 1, .channel = 1, .forbid_prices = 1};
    CHECK(test, posting_compose_bench_open());
    CHECK_EQ_U64(test, rules_apply_term_add(posting_compose_bench_rules(), term, sizeof term - 1u), RULES_OK);
    CHECK_EQ_U64(test, rules_apply_cadence(posting_compose_bench_rules(), &cadence), RULES_OK);
    memcpy(compose_sent_text, "we say \\\"hi\\\" now", sizeof "we say \\\"hi\\\" now");
    posting_compose_test_send_text(test, "quoted-term");
    posting_compose_test_refused(
        test, 2, 45,
        "Refused: the text contains \"say \\\"hi\\\"\", a word from the club's list. Change it, or remove the word with "
        "posting_rule_set with kind term_remove.\n");
    memcpy(compose_sent_text, "cost \xE2\x82\xAC" "20pp", sizeof "cost \xE2\x82\xAC" "20pp");
    posting_compose_test_send_text(test, "price-two");
    posting_compose_test_refused(
        test, 2, 46, "Refused: the text contains \"\xE2\x82\xAC" "20\", and this channel takes no prices. Change it.\n");
}

static void t_posting_compose_counts_utf16_units(ctest_t *test) {
    CHECK(test, posting_compose_bench_open());
    posting_compose_bench_channel(1, 10, 1);
    posting_compose_test_repeat("\xD0\x96", 10);
    posting_compose_test_send_text(test, "ten-letters");
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_DRAFT_WANTED), 1);
    posting_compose_test_repeat("\xD0\x96", 11);
    posting_compose_test_send_text(test, "eleven-letters");
    posting_compose_test_refused(test, 2, 3, "Refused: the text has 11 characters; the channel allows 10.\n");
    posting_compose_test_repeat("\xF0\x9F\x8E\x89", 5);
    posting_compose_test_send_text(test, "five-emoji");
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_DRAFT_WANTED), 1);
    posting_compose_test_repeat("\xF0\x9F\x8E\x89", 6);
    posting_compose_test_send_text(test, "six-emoji");
    posting_compose_test_refused(test, 2, 3, "Refused: the text has 12 characters; the channel allows 10.\n");
}

static void t_posting_compose_refuses_a_full_list(ctest_t *test) {
    CHECK(test, posting_compose_bench_open());
    posting_compose_bench_posts()->count = 2048;
    CHECK_EQ_I64(test, posting_compose_bench_ask(COMPOSE_ARGS), EVTEST_OK);
    posting_compose_test_refused(test, 2, 1, "Refused: the list of posts is full.\n");
    CHECK(test, posting_compose_bench_open());
}

static void t_posting_compose_ignores_a_worker(ctest_t *test) {
    CHECK(test, posting_compose_bench_open());
    for (uint8_t caller = 4; caller <= 5; caller++) {
        posting_compose_test_as(test, POSTING_COMPOSE_BENCH_EDITOR, caller);
        CHECK_EQ_U64(test, posting_compose_bench_total(), 0);
    }
}

CTEST_SUITE("posting_compose",
            {"event_id_is_the_labelled_hash", t_posting_compose_event_id_is_the_labelled_hash},
            {"accepts_one_draft", t_posting_compose_accepts_one_draft},
            {"answers_with_the_post_and_next_action", t_posting_compose_answers_with_the_post_and_next_action},
            {"same_key_is_refused", t_posting_compose_same_key_is_refused},
            {"key_holds_per_channel_brand_and_lang", t_posting_compose_key_holds_per_channel_brand_and_lang},
            {"needs_a_person_who_edits", t_posting_compose_needs_a_person_who_edits},
            {"ignores_other_tools", t_posting_compose_ignores_other_tools},
            {"channel_must_be_set_and_enabled", t_posting_compose_channel_must_be_set_and_enabled},
            {"checks_the_channel_rules", t_posting_compose_checks_the_channel_rules},
            {"quotes_embedded_marks_and_updates_finding", t_posting_compose_quotes_embedded_marks_and_updates_finding},
            {"counts_utf16_units", t_posting_compose_counts_utf16_units},
            {"refuses_a_full_list", t_posting_compose_refuses_a_full_list},
            {"ignores_a_worker", t_posting_compose_ignores_a_worker})
