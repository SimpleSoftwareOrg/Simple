#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_compose/tests/posting_compose_bench.h"

typedef struct compose_args_case {
    const char *args;
    const char *words;
} compose_args_case;

static const char ARGS_KEY_WORDS[] = "Refused: key must be 1..64 characters of a-z, 0-9 and -.\n";
static const char ARGS_LANG_WORDS[] = "Refused: lang must be two lowercase letters.\n";
static const char ARGS_TEXT_WORDS[] = "Refused: text must be 1..8192 bytes of UTF-8.\n";
static const char ARGS_NO_TEXT_WORDS[] =
    "Refused: the text is missing or empty. Call compose again with text set to the words of the post.\n";
static const char ARGS_CHANNEL_WORDS[] = "Refused: channel must be 1..16.\n";
static const char ARGS_BRAND_WORDS[] = "Refused: brand must be 1..8.\n";
static const char ARGS_START_WORDS[] = "Refused: start_utc must be UTC seconds after 0 and before 7258032000.\n";
static const char ARGS_JSON_WORDS[] = "Refused: the arguments must be one JSON object in valid UTF-8.\n";
static const char ARGS_UNKNOWN_WORDS[] =
    "Refused: unknown argument; the arguments are key, channel, lang, brand, start_utc, text, image_url, events and week.\n";

static char args_sent[65536];
static char args_filled[8300];
static char args_reply[POSTING_COMPOSE_BENCH_REPLY_BYTES];

static void posting_compose_args_refused(ctest_t *test, uint8_t outcome, uint8_t reason, const char *words) {
    editorial_posting_audited audit;
    uint8_t is_error = 0;
    CHECK_EQ_U64(test, posting_compose_bench_total(), 2);
    CHECK(test, posting_compose_bench_audit(&audit));
    CHECK_EQ_U64(test, audit.action, 2);
    CHECK_EQ_U64(test, audit.outcome, outcome);
    CHECK_EQ_U64(test, audit.reason, reason);
    CHECK(test, posting_compose_bench_reply(args_reply, &is_error));
    CHECK_EQ_U64(test, is_error, 1);
    CHECK_EQ_STR(test, args_reply, words);
}

static void posting_compose_args_cases(ctest_t *test, const compose_args_case *cases, size_t count) {
    CHECK(test, posting_compose_bench_open());
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_I64(test, posting_compose_bench_ask(cases[index].args), EVTEST_OK);
        posting_compose_args_refused(test, 4, 35, cases[index].words);
    }
}

static void t_posting_compose_args_each_is_required(ctest_t *test) {
    static const compose_args_case cases[] = {
        {"{\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_KEY_WORDS},
        {"{\"key\":\"a\",\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_CHANNEL_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_LANG_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"start_utc\":9,\"text\":\"a\"}", ARGS_BRAND_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"text\":\"a\"}", ARGS_START_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9}", ARGS_NO_TEXT_WORDS},
        {"{}", ARGS_KEY_WORDS}};
    posting_compose_args_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_posting_compose_args_outside_the_range(ctest_t *test) {
    static const compose_args_case cases[] = {
        {"{\"key\":\"a\",\"channel\":0,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_CHANNEL_WORDS},
        {"{\"key\":\"a\",\"channel\":17,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_CHANNEL_WORDS},
        {"{\"key\":\"a\",\"channel\":257,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_CHANNEL_WORDS},
        {"{\"key\":\"a\",\"channel\":\"1\",\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_CHANNEL_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":0,\"start_utc\":9,\"text\":\"a\"}", ARGS_BRAND_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":9,\"start_utc\":9,\"text\":\"a\"}", ARGS_BRAND_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":0,\"text\":\"a\"}", ARGS_START_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":-1,\"text\":\"a\"}", ARGS_START_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":7258032000,\"text\":\"a\"}", ARGS_START_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9.5,\"text\":\"a\"}", ARGS_START_WORDS}};
    posting_compose_args_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_posting_compose_args_wrong_words(ctest_t *test) {
    static const compose_args_case cases[] = {
        {"{\"key\":\"\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_KEY_WORDS},
        {"{\"key\":\"Week\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_KEY_WORDS},
        {"{\"key\":\"a_b\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_KEY_WORDS},
        {"{\"key\":7,\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_KEY_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"eng\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_LANG_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"EN\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_LANG_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"e1\",\"brand\":2,\"start_utc\":9,\"text\":\"a\"}", ARGS_LANG_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"\"}", ARGS_NO_TEXT_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\" \\n\\t \"}", ARGS_NO_TEXT_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"\\u200b\\u00a0\"}", ARGS_NO_TEXT_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":null}", ARGS_TEXT_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"a\",\"secretword\":1}",
         ARGS_UNKNOWN_WORDS}};
    posting_compose_args_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void t_posting_compose_args_not_an_object(ctest_t *test) {
    static const compose_args_case cases[] = {
        {"", ARGS_JSON_WORDS},
        {"[]", ARGS_JSON_WORDS},
        {"{\"key\":\"a\",\"key\":\"b\"}", ARGS_JSON_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"a\xFF\"}", ARGS_JSON_WORDS},
        {"{\"key\":\"a\",\"channel\":1,\"lang\":\"en\",\"brand\":2,\"start_utc\":9,\"text\":\"\\ud800\"}", ARGS_JSON_WORDS}};
    posting_compose_args_cases(test, cases, sizeof cases / sizeof cases[0]);
}

static void posting_compose_args_send(ctest_t *test, const char *key, const char *text) {
    int length = snprintf(args_sent, sizeof args_sent,
                          "{\"key\":\"%s\",\"channel\":16,\"lang\":\"zz\",\"brand\":8,\"start_utc\":7258031999,\"text\":\"%s\"}",
                          key, text);
    CHECK(test, length > 0);
    CHECK_EQ_I64(test, posting_compose_bench_ask(args_sent), EVTEST_OK);
}

static void posting_compose_args_fill(uint32_t count) {
    memset(args_filled, 'a', count);
    args_filled[count] = '\0';
}

static void t_posting_compose_args_key_of_64_and_65(ctest_t *test) {
    CHECK(test, posting_compose_bench_open());
    posting_compose_bench_channel(16, 0, 1);
    posting_compose_args_fill(64);
    posting_compose_args_send(test, args_filled, "text");
    CHECK_EQ_U64(test, posting_compose_bench_count(EDITORIAL_DRAFT_WANTED), 1);
    posting_compose_args_fill(65);
    posting_compose_args_send(test, args_filled, "text");
    posting_compose_args_refused(test, 4, 35, ARGS_KEY_WORDS);
}

static void t_posting_compose_args_text_of_8192_and_8193(ctest_t *test) {
    posting_compose_bench_draft draft;
    CHECK(test, posting_compose_bench_open());
    posting_compose_bench_channel(16, 0, 1);
    posting_compose_args_fill(8192);
    posting_compose_args_send(test, "long", args_filled);
    CHECK(test, posting_compose_bench_wanted(&draft));
    CHECK_EQ_U64(test, draft.wanted.text_bytes, 8192);
    CHECK_EQ_U64(test, draft.text.len, 8192);
    CHECK_EQ_I64(test, draft.wanted.event_start_utc, 7258031999);
    posting_compose_args_fill(8193);
    posting_compose_args_send(test, "longer", args_filled);
    posting_compose_args_refused(test, 2, 3, ARGS_TEXT_WORDS);
}

static void t_posting_compose_args_escaped_text_of_8192(ctest_t *test) {
    posting_compose_bench_draft draft;
    size_t used = 0;
    static char escaped[8192 / 2 * 6 + 1];
    CHECK(test, posting_compose_bench_open());
    posting_compose_bench_channel(16, 0, 1);
    for (uint32_t index = 0; index < 4096; index++) {
        memcpy(escaped + used, "\\u0416", 6);
        used += 6;
    }
    escaped[used] = '\0';
    posting_compose_args_send(test, "escaped", escaped);
    CHECK(test, posting_compose_bench_wanted(&draft));
    CHECK_EQ_U64(test, draft.wanted.text_bytes, 8192);
    CHECK(test, memcmp(draft.text.ptr, "\xD0\x96\xD0\x96", 4) == 0);
}

CTEST_SUITE("posting_compose_args",
            {"each_is_required", t_posting_compose_args_each_is_required},
            {"outside_the_range", t_posting_compose_args_outside_the_range},
            {"wrong_words", t_posting_compose_args_wrong_words},
            {"not_an_object", t_posting_compose_args_not_an_object},
            {"key_of_64_and_65", t_posting_compose_args_key_of_64_and_65},
            {"text_of_8192_and_8193", t_posting_compose_args_text_of_8192_and_8193},
            {"escaped_text_of_8192", t_posting_compose_args_escaped_text_of_8192})
