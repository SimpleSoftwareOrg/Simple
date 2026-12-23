#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_request/posting_request.h"

static _Alignas(16) unsigned char request_res_memory[65536];
static char request_res_text[256];
static char request_res_long[1200];

static bool request_res_read(ctest_t *test, const char *arguments, posting_request_resolve *out) {
    static core_arena_t arena;
    static core_buf_t words;
    static args_reader reader;
    CHECK(test, core_arena_init(&arena, request_res_memory, sizeof request_res_memory));
    CHECK(test, core_buf_init(&words, request_res_text, sizeof request_res_text));
    CHECK(test, args_open(&reader, &arena, core_str_from_cstr(arguments), &words));
    return posting_request_read_resolve(&reader, out);
}

static bool request_res_more(ctest_t *test, const char *more, posting_request_resolve *out) {
    static const char HEAD[] = "{\"pub_id\":\"000102030405060708090a0b0c0d0e0f\"";
    size_t len = strlen(more);
    if (len + sizeof HEAD + 1u > sizeof request_res_long) return false;
    memcpy(request_res_long, HEAD, sizeof HEAD - 1u);
    memcpy(request_res_long + sizeof HEAD - 1u, more, len);
    memcpy(request_res_long + sizeof HEAD - 1u + len, "}", 2);
    return request_res_read(test, request_res_long, out);
}

static void t_request_res_reads_every_outcome(ctest_t *test) {
    posting_request_resolve got;
    CHECK(test, request_res_more(test, "", &got));
    CHECK_EQ_U64(test, got.outcome, POSTING_REQUEST_LOOK);
    CHECK_EQ_U64(test, got.pub_id[15], 15);
    CHECK(test, request_res_more(test, ",\"outcome\":\"send_again\"", &got));
    CHECK_EQ_U64(test, got.outcome, POSTING_REQUEST_SEND_AGAIN);
    CHECK(test, request_res_more(test, ",\"outcome\":\"not_online\"", &got));
    CHECK_EQ_U64(test, got.outcome, POSTING_REQUEST_NOT_ONLINE);
    CHECK(test, request_res_more(test, ",\"outcome\":\"online\",\"message\":\"42\",\"url\":\"https://t.me/example/42\"", &got));
    CHECK_EQ_U64(test, got.outcome, POSTING_REQUEST_ONLINE);
    CHECK_EQ_U64(test, got.message.len, 2);
    CHECK_EQ_U64(test, got.url.len, 23);
}

static void t_request_res_refuses_what_is_not_an_answer(ctest_t *test) {
    static const char *const BAD[] = {
        ",\"outcome\":\"\"", ",\"outcome\":\"ONLINE\"", ",\"outcome\":\"online \"", ",\"outcome\":1", ",\"outcome\":null",
        ",\"message\":\"42\"", ",\"outcome\":\"send_again\",\"message\":\"42\"",
        ",\"outcome\":\"not_online\",\"url\":\"https://t.me/example/42\"", ",\"outcome\":\"online\",\"message\":\"\"",
        ",\"outcome\":\"online\",\"message\":\"4 2\"", ",\"outcome\":\"online\",\"message\":\"42\\u0000\"",
        ",\"outcome\":\"online\",\"message\":\"4\\n2\"", ",\"outcome\":\"online\",\"message\":\"42\\\"\"",
        ",\"outcome\":\"online\",\"message\":42",
        ",\"outcome\":\"online\",\"url\":\"\"", ",\"force\":true"};
    posting_request_resolve got;
    for (size_t index = 0; index < sizeof BAD / sizeof BAD[0]; index++) CHECK(test, !request_res_more(test, BAD[index], &got));
    CHECK(test, !request_res_read(test, "{}", &got));
    CHECK(test, !request_res_read(test, "{\"pub_id\":\"00\"}", &got));
    CHECK(test, !request_res_read(test, "{\"pub_id\":\"000102030405060708090a0b0c0d0e0g\"}", &got));
}

static void t_request_res_a_long_message_or_url_is_refused(ctest_t *test) {
    static char more[900];
    posting_request_resolve got;
    static const char MESSAGE[] = ",\"outcome\":\"online\",\"message\":\"";
    static const char URL[] = ",\"outcome\":\"online\",\"url\":\"https://t.me/";
    memset(more, '7', sizeof more);
    memcpy(more, MESSAGE, sizeof MESSAGE - 1u);
    memcpy(more + sizeof MESSAGE - 1u + EDITORIAL_REMOTE_ID_MAX, "\"", 2);
    CHECK(test, request_res_more(test, more, &got));
    memcpy(more + sizeof MESSAGE - 1u + EDITORIAL_REMOTE_ID_MAX, "7\"", 3);
    CHECK(test, !request_res_more(test, more, &got));
    memset(more, '7', sizeof more);
    memcpy(more, URL, sizeof URL - 1u);
    memcpy(more + sizeof URL - 1u + EDITORIAL_URL_MAX - 13u, "\"", 2);
    CHECK(test, request_res_more(test, more, &got));
    memcpy(more + sizeof URL - 1u + EDITORIAL_URL_MAX - 13u, "7\"", 3);
    CHECK(test, !request_res_more(test, more, &got));
}

CTEST_SUITE("posting_request_resolve",
            {"reads_every_outcome", t_request_res_reads_every_outcome},
            {"refuses_what_is_not_an_answer", t_request_res_refuses_what_is_not_an_answer},
            {"a_long_message_or_url_is_refused", t_request_res_a_long_message_or_url_is_refused})
