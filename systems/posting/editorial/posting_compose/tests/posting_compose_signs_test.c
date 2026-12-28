#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/editorial/posting_compose/tests/posting_compose_bench.h"

enum { SIGNS_ARGS_BYTES = 65536, SIGNS_REASON = 62 };

static char signs_args[SIGNS_ARGS_BYTES];
static char signs_reply[POSTING_COMPOSE_BENCH_REPLY_BYTES];
static char signs_long[EDITORIAL_TEXT_MAX * 2 + 1];
static posting_compose_bench_draft signs_draft;

static evtest_rc signs_ask(const char *key, const char *text) {
    (void)snprintf(signs_args, sizeof signs_args,
                   "{\"key\":\"%s\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":1800000000,\"text\":\"%s\"}", key, text);
    return posting_compose_bench_ask(signs_args);
}

static void signs_stored(ctest_t *test, const char *text) {
    uint8_t digest[SHA256_BYTES];
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_DRAFT_WANTED), 1u);
    CHECK(test, posting_compose_bench_wanted(&signs_draft));
    CHECK(test, core_str_eq(signs_draft.text, core_str_from_cstr(text)));
    CHECK_EQ_U64(test, signs_draft.wanted.text_bytes, strlen(text));
    CHECK(test, sha256_of(text, strlen(text), digest));
    CHECK(test, memcmp(signs_draft.wanted.source_hash, digest, sizeof digest) == 0);
}

static void signs_refused(ctest_t *test, uint8_t reason, const char *lead) {
    const uint8_t outcome = reason == POSTING_REASON_BAD_ARGS ? POSTING_AUDIT_INVALID : POSTING_AUDIT_REFUSED;
    editorial_posting_audited audit;
    uint8_t is_error = 0;
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_DRAFT_WANTED), 0u);
    CHECK_EQ_U64(test, posting_compose_bench_total(), 2u);
    CHECK(test, posting_compose_bench_audit(&audit));
    CHECK_EQ_U64(test, audit.outcome, outcome);
    CHECK_EQ_U64(test, audit.reason, reason);
    CHECK(test, posting_compose_bench_reply(signs_reply, &is_error));
    CHECK_EQ_U64(test, is_error, 1u);
    if (strncmp(signs_reply, lead, strlen(lead)) != 0) CHECK_EQ_STR(test, signs_reply, lead);
}

static void t_signs_compose_stores_the_cleaned_text_and_shows_it(ctest_t *test) {
    static const char ENDING[] = "\nrevision: 1\nnext: show the post, then approve it with the content hash shown\n"
                                 "followed: a change to an event of 2027-01-15 to 2027-01-21 holds this post until it is approved again,"
                                 " and is listed in alerts\n"
                                 "The text as stored:\nDoors 22:00\nDress code black\n";
    static const char LEAD[] = "changed: 2 tabs became spaces, 2 line ends CR LF became line breaks.\npost: ";
    uint8_t is_error = 1;
    size_t length;
    CHECK(test, posting_compose_bench_open());
    CHECK_EQ_I64(test, signs_ask("week-1", "Doors\\t22:00\\r\\nDress code\\tblack\\r\\n"), EVTEST_OK);
    signs_stored(test, "Doors 22:00\nDress code black\n");
    CHECK(test, posting_compose_bench_reply(signs_reply, &is_error));
    CHECK_EQ_U64(test, is_error, 0u);
    CHECK(test, strncmp(signs_reply, LEAD, sizeof LEAD - 1u) == 0);
    length = strlen(signs_reply);
    CHECK(test, length > sizeof ENDING);
    if (length > sizeof ENDING) CHECK_EQ_STR(test, signs_reply + length + 1u - sizeof ENDING, ENDING);
}

static void t_signs_compose_refuses_a_sign_nobody_sees(ctest_t *test) {
    static const char *const ROWS[][2] = {
        {"Doors 22:00\\u2028Entry", "Refused: the text has a sign that nobody can see, in line 1 after \"Doors 22:00\" (U+2028, a line break"},
        {"a\\nb\\rc", "Refused: the text has a sign that nobody can see, in line 2 after \"b\" (U+000D, a line break of an old kind)."},
        {"ban\\u00adned", "Refused: the text has a sign that nobody can see, in line 1 after \"ban\" (U+00AD, a soft hyphen)."},
        {"\\ufeffHello", "Refused: the text has a sign that nobody can see, at the start of line 1 (U+FEFF, it shows as nothing)."},
        {"a\\u0000b\\u0085", "Refused: the text has a sign that nobody can see, in line 1 after \"a\" (U+0000, a control character), and 1 more"}};
    for (size_t row = 0; row < sizeof ROWS / sizeof ROWS[0]; row++) {
        CHECK(test, posting_compose_bench_open());
        CHECK_EQ_I64(test, signs_ask("week-1", ROWS[row][0]), EVTEST_OK);
        signs_refused(test, SIGNS_REASON, ROWS[row][1]);
        CHECK(test, strlen(signs_reply) > 9u && strcmp(signs_reply + strlen(signs_reply) - 9u, "missing.\n") == 0);
    }
}

static void t_signs_compose_names_the_only_change(ctest_t *test) {
    static const char *const ROWS[][3] = {
        {"a\\tb", "a b", "changed: 1 tab became a space.\npost: "},
        {"a\\r\\nb", "a\nb", "changed: 1 line end CR LF became a line break.\npost: "}};
    uint8_t is_error = 1;
    for (size_t row = 0; row < sizeof ROWS / sizeof ROWS[0]; row++) {
        CHECK(test, posting_compose_bench_open());
        CHECK_EQ_I64(test, signs_ask("week-1", ROWS[row][0]), EVTEST_OK);
        signs_stored(test, ROWS[row][1]);
        CHECK(test, posting_compose_bench_reply(signs_reply, &is_error));
        CHECK(test, is_error == 0u && strncmp(signs_reply, ROWS[row][2], strlen(ROWS[row][2])) == 0);
    }
}

static void t_signs_compose_finds_a_term_split_by_a_tab(ctest_t *test) {
    static const uint8_t TERM[] = "free drinks";
    CHECK(test, posting_compose_bench_open());
    CHECK_EQ_U64(test, rules_apply_term_add(posting_compose_bench_rules(), TERM, sizeof TERM - 1u), RULES_OK);
    CHECK_EQ_I64(test, signs_ask("week-1", "Two free\\tdrinks"), EVTEST_OK);
    signs_refused(
        test, POSTING_REASON_RESTRICTED_TERM,
        "Refused: the text contains \"free drinks\", a word from the club's list. Change it, or remove the word with "
        "posting_rule_set with kind term_remove.\n");
    CHECK_EQ_I64(test, signs_ask("week-1", "Two free\\u200bdrinks"), EVTEST_OK);
    signs_refused(test, SIGNS_REASON, "Refused: the text has a sign that nobody can see, in line 1 after \"Two free\"");
    CHECK_EQ_I64(test, signs_ask("week-1", "Two fr\\tee drinks"), EVTEST_OK);
    signs_stored(test, "Two fr ee drinks");
}

static void t_signs_compose_measures_the_text_as_sent_first(ctest_t *test) {
    CHECK(test, posting_compose_bench_open());
    for (size_t index = 0; index < EDITORIAL_TEXT_MAX; index++) memcpy(signs_long + index * 2u, index == 0u ? "aa" : "\\t", 2u);
    CHECK_EQ_I64(test, signs_ask("week-1", signs_long), EVTEST_OK);
    signs_refused(test, POSTING_REASON_TOO_LONG, "Refused: text must be 1..8192 bytes of UTF-8.\n");
    CHECK_EQ_I64(test, signs_ask("week-1", "\\t\\r\\n\\u200b"), EVTEST_OK);
    signs_refused(test, POSTING_REASON_BAD_ARGS, "Refused: the text is missing or empty.");
}

static void t_signs_compose_counts_the_cleaned_text_for_the_channel(ctest_t *test) {
    CHECK(test, posting_compose_bench_open());
    posting_compose_bench_channel(1, 4, 1);
    CHECK_EQ_I64(test, signs_ask("week-1", "ab\\r\\nc"), EVTEST_OK);
    signs_stored(test, "ab\nc");
}

static void t_signs_compose_answers_with_the_longest_text(ctest_t *test) {
    static const char ENDING[] = " aaz";
    uint8_t is_error = 1;
    size_t length;
    CHECK(test, posting_compose_bench_open());
    posting_compose_bench_channel(1, 0, 1);
    memset(signs_long, 'a', EDITORIAL_TEXT_MAX);
    memcpy(signs_long + 5, "\\t", 2u);
    signs_long[EDITORIAL_TEXT_MAX + 1u] = '\0';
    memcpy(signs_long + EDITORIAL_TEXT_MAX - 3u, ENDING, sizeof ENDING - 1u);
    CHECK_EQ_I64(test, signs_ask("week-1", signs_long), EVTEST_OK);
    memmove(signs_long + 6, signs_long + 7, EDITORIAL_TEXT_MAX - 5u);
    signs_long[5] = ' ';
    CHECK_EQ_U64(test, strlen(signs_long), EDITORIAL_TEXT_MAX);
    signs_stored(test, signs_long);
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_CALL_REPLY), 1u);
    CHECK_EQ_U64(test, posting_compose_bench_reply_overflow(), 0u);
    CHECK(test, posting_compose_bench_reply(signs_reply, &is_error) && is_error == 0u);
    length = strlen(signs_reply);
    CHECK(test, length > EDITORIAL_TEXT_MAX);
    if (length <= EDITORIAL_TEXT_MAX) return;
    CHECK(test, strcmp(signs_reply + length - EDITORIAL_TEXT_MAX, signs_long) == 0);
}

static void t_signs_compose_keeps_emoji_and_wide_spaces(ctest_t *test) {
    static const char TEXT[] = "go \xe2\x9d\xa4\xef\xb8\x8f \xf0\x9f\x91\xa9\xe2\x80\x8d\xf0\x9f\x92\xbb 10\xc2\xa0" "EUR";
    uint8_t is_error = 1;
    CHECK(test, posting_compose_bench_open());
    CHECK_EQ_I64(test, signs_ask("week-1", TEXT), EVTEST_OK);
    signs_stored(test, TEXT);
    CHECK(test, posting_compose_bench_reply(signs_reply, &is_error));
    CHECK(test, strncmp(signs_reply, "post: ", 6u) == 0 && strstr(signs_reply, "stored") == NULL);
}

static void t_signs_compose_refuses_the_same_key_as_before(ctest_t *test) {
    static const char LEAD[] = "Refused: a post with this key exists; edit it instead.\npost: ";
    uint8_t is_error = 0;
    CHECK(test, posting_compose_bench_open());
    CHECK_EQ_I64(test, signs_ask("week-1", "a\\tb"), EVTEST_OK);
    CHECK(test, posting_compose_bench_wanted(&signs_draft));
    CHECK(test, posting_compose_bench_keep());
    CHECK_EQ_I64(test, signs_ask("week-1", "a\\tb"), EVTEST_OK);
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_DRAFT_WANTED), 0u);
    CHECK(test, posting_compose_bench_reply(signs_reply, &is_error));
    CHECK_EQ_U64(test, is_error, 1u);
    CHECK(test, strncmp(signs_reply, LEAD, sizeof LEAD - 1u) == 0);
    CHECK(test, strstr(signs_reply, "changed") == NULL);
}

CTEST_SUITE("posting_compose_signs",
            {"stores_the_cleaned_text_and_shows_it", t_signs_compose_stores_the_cleaned_text_and_shows_it},
            {"names_the_only_change", t_signs_compose_names_the_only_change},
            {"refuses_a_sign_nobody_sees", t_signs_compose_refuses_a_sign_nobody_sees},
            {"finds_a_term_split_by_a_tab", t_signs_compose_finds_a_term_split_by_a_tab},
            {"measures_the_text_as_sent_first", t_signs_compose_measures_the_text_as_sent_first},
            {"counts_the_cleaned_text_for_the_channel", t_signs_compose_counts_the_cleaned_text_for_the_channel},
            {"answers_with_the_longest_text", t_signs_compose_answers_with_the_longest_text},
            {"keeps_emoji_and_wide_spaces", t_signs_compose_keeps_emoji_and_wide_spaces},
            {"refuses_the_same_key_as_before", t_signs_compose_refuses_the_same_key_as_before})
