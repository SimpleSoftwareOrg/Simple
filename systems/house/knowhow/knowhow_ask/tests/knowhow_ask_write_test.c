#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/house/knowhow/knowhow_ask/tests/knowhow_ask_bench.h"

static const char closing[] = "{\"title\":\"Closing the bar\",\"body\":\"Count the till.\",\"steps\":[\"Open\",\"Close\"],"
                              "\"tags\":[\"bar\",\"door\"],\"category\":3}";
static const char closing_text[] = "Closing the barCount the till.Open\nClosebar,door";
static char expected[512];
static char arguments[70000];

static const char *created(uint32_t article, const char *title) {
    (void)snprintf(expected, sizeof expected, "Created article %u, version 1: %s\n", article, title);
    return expected;
}

static bool article_set_is(uint32_t index, const knowhow_article_set *wanted, const char *text) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    uint32_t length = knowhow_ask_bench_length(text);
    if (knowhow_ask_bench_output_kind(index) != KNOWHOW_ARTICLE_SET || !knowhow_ask_bench_output_payload(index, &payload, &bytes)) return false;
    if (bytes != sizeof *wanted + length || memcmp(payload, wanted, sizeof *wanted) != 0) return false;
    return memcmp(payload + sizeof *wanted, text, length) == 0;
}

static bool blob_writes_are(uint32_t article, uint32_t version, const char *text) {
    io_blob_part part = {.starts = BENCH_STARTS, .stream = ((uint64_t)article << 32) | version, .bytes = knowhow_ask_bench_length(text)};
    io_blob_close close = {.starts = BENCH_STARTS, .stream = part.stream, .parts = 1, .bytes = part.bytes};
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    if (knowhow_ask_bench_output_kind(1) != KNOWHOW_IO_BLOB_PART || !knowhow_ask_bench_output_payload(1, &payload, &bytes)) return false;
    if (bytes != sizeof part + part.bytes || memcmp(payload, &part, sizeof part) != 0) return false;
    if (memcmp(payload + sizeof part, text, part.bytes) != 0) return false;
    if (knowhow_ask_bench_output_kind(2) != KNOWHOW_IO_BLOB_CLOSE || !knowhow_ask_bench_output_payload(2, &payload, &bytes)) return false;
    return bytes == sizeof close && memcmp(payload, &close, sizeof close) == 0;
}

static void t_an_owner_creates_an_article_with_its_text_and_blob(ctest_t *test) {
    knowhow_article_set wanted = {.version = 1, .editor = BENCH_OWNER, .category = 3, .access = KNOWHOW_ACCESS_STAFF,
                                  .title_bytes = 15, .body_bytes = 15, .steps_bytes = 10, .tags_bytes = 8};
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    bool is_error = true;
    CHECK(test, knowhow_ask_bench_reset());
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_CREATE, closing), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 4);
    CHECK(test, knowhow_ask_bench_output_payload(0, &payload, &bytes));
    memcpy(&wanted.article, payload, sizeof wanted.article);
    CHECK(test, wanted.article != 0u);
    CHECK(test, article_set_is(0, &wanted, closing_text));
    CHECK(test, blob_writes_are(wanted.article, 1, closing_text));
    CHECK_EQ_STR(test, knowhow_ask_bench_reply(&is_error), created(wanted.article, "Closing the bar"));
    CHECK(test, !is_error);
    CHECK_EQ_I64(test, knowhow_ask_bench_fold_outputs(), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_book()->count, 1);
    CHECK_EQ_U64(test, knowhow_ask_bench_book()->articles[0].article, wanted.article);
}

static void t_the_stored_answer_folds_the_hash_once(ctest_t *test) {
    uint32_t article;
    const knowhow_keep_version *version;
    CHECK(test, knowhow_ask_bench_reset());
    article = bench_create(closing);
    CHECK(test, article != 0u);
    version = knowhow_keep_version_of(knowhow_keep_find(knowhow_ask_bench_book(), article), 1);
    CHECK_EQ_U64(test, version->stored, KNOWHOW_KEEP_STORED);
    CHECK_EQ_U64(test, version->hash[31], 0xA5);
    CHECK_EQ_I64(test, bench_store(IO_STORED_OK), EVTEST_ARG);
}

static uint32_t created_waiting(void) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    knowhow_article_set event;
    if (knowhow_ask_bench_ask(KNOWHOW_TOOL_CREATE, closing) != EVTEST_OK || !knowhow_ask_bench_output_payload(0, &payload, &bytes)) return 0;
    memcpy(&event, payload, sizeof event);
    return knowhow_ask_bench_fold_outputs() == EVTEST_OK ? event.article : 0u;
}

static void t_a_failed_late_or_foreign_answer_stores_nothing(ctest_t *test) {
    CHECK(test, knowhow_ask_bench_reset());
    CHECK(test, created_waiting() != 0u);
    CHECK_EQ_I64(test, bench_store(IO_STORED_DISK), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 0);
    CHECK(test, knowhow_ask_bench_reset());
    CHECK(test, created_waiting() != 0u);
    bench_at(bench_time_us + KNOWHOW_ASK_WAIT_US + 1);
    CHECK_EQ_I64(test, bench_store(IO_STORED_OK), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 0);
    CHECK(test, knowhow_ask_bench_reset());
    CHECK(test, created_waiting() != 0u);
    bench_at(bench_time_us + KNOWHOW_ASK_WAIT_US);
    CHECK_EQ_I64(test, bench_store(IO_STORED_OK), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 1);
    CHECK_EQ_U64(test, knowhow_ask_bench_output_kind(0), KNOWHOW_BODY_STORED);
}

static void t_staff_create_an_article_that_staff_can_read(ctest_t *test) {
    knowhow_article_set wanted = {.version = 1, .editor = BENCH_STAFF, .category = 3, .access = KNOWHOW_ACCESS_STAFF,
                                  .title_bytes = 15, .body_bytes = 15, .steps_bytes = 10, .tags_bytes = 8};
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    bool is_error = true;
    CHECK(test, knowhow_ask_bench_reset());
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_CREATE, BENCH_STAFF, closing), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 4);
    CHECK(test, knowhow_ask_bench_output_payload(0, &payload, &bytes));
    memcpy(&wanted.article, payload, sizeof wanted.article);
    CHECK(test, article_set_is(0, &wanted, closing_text));
    CHECK(test, blob_writes_are(wanted.article, 1, closing_text));
    CHECK_EQ_STR(test, knowhow_ask_bench_reply(&is_error), created(wanted.article, "Closing the bar"));
    CHECK(test, !is_error);
    CHECK_EQ_I64(test, knowhow_ask_bench_fold_outputs(), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_book()->count, 1);
    CHECK_EQ_U64(test, knowhow_ask_bench_book()->articles[0].access, KNOWHOW_ACCESS_STAFF);
    (void)snprintf(arguments, sizeof arguments, "{\"article\":%u}", wanted.article);
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_GET, BENCH_STAFF, arguments), EVTEST_OK);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), "Count the till.") != NULL);
    CHECK(test, !is_error);
}

static void t_staff_may_choose_staff_access_but_not_owners_only(ctest_t *test) {
    static const char owners_only[] = "Refused: only owners can create owners-only know-how articles; nothing was changed.\n";
    static const char secret[] = "{\"title\":\"Safe code\",\"access\":\"owners\"}";
    CHECK(test, knowhow_ask_bench_reset());
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_STAFF, secret, owners_only));
    CHECK_EQ_U64(test, knowhow_ask_bench_book()->count, 0);
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_STAFF, "{\"title\":\"T\",\"access\":\"all\"}",
                                 "access must be staff or owners\n"));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask_as(KNOWHOW_TOOL_CREATE, BENCH_STAFF, "{\"title\":\"T\",\"access\":\"staff\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 4);
    CHECK_EQ_I64(test, knowhow_ask_bench_fold_outputs(), EVTEST_OK);
    CHECK(test, bench_create(secret) != 0u);
    CHECK_EQ_U64(test, knowhow_ask_bench_book()->count, 2);
}

static void t_strangers_and_readers_cannot_create(ctest_t *test) {
    static const char outsider[] = "Refused: the know-how base is for staff and owners signed in as a person; nothing was changed.\n";
    call_request call = {.ticket = {.conn = BENCH_CONN, .person = BENCH_OWNER, .tool = KNOWHOW_TOOL_CREATE,
                                    .caller = CALL_CALLER_READER},
                         .starts = BENCH_STARTS, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}, .args_bytes = 2};
    bool is_error = false;
    CHECK(test, knowhow_ask_bench_reset());
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_STRANGER, closing, outsider));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_GONE, closing, outsider));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, 0, closing, outsider));
    CHECK_EQ_I64(test, knowhow_ask_bench_send(&call, "{}", 2), EVTEST_OK);
    CHECK_EQ_STR(test, knowhow_ask_bench_reply(&is_error), outsider);
    CHECK(test, is_error);
}

static void t_titles_are_one_to_160_bytes_without_control_characters(ctest_t *test) {
    bool is_error = true;
    static const char bad[] = "title must be 1 to 160 bytes of UTF-8 text without control characters\n";
    CHECK(test, knowhow_ask_bench_reset());
    memset(arguments, 0, sizeof arguments);
    strcpy(arguments, "{\"title\":\"");
    memset(arguments + 10, 'T', 160);
    strcpy(arguments + 170, "\"}");
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_CREATE, arguments), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 4);
    strcpy(arguments + 170, "T\"}");
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_OWNER, arguments, bad));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_OWNER, "{\"title\":\"\"}", bad));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_OWNER, "{\"title\":\"a\\nb\"}", bad));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_OWNER, "{\"title\":\"a\\u007fb\"}", bad));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_OWNER, "{\"body\":\"x\"}", "title is required\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_OWNER, "{\"title\":7}", "title must be a string\n"));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_CREATE, "{\"title\":\"\\u0417\\u0430\\u043a\\u0440\\u0438\\u0432\\u0430\\u043d\\u0435\"}"),
                 EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 4);
    CHECK(test, strstr(knowhow_ask_bench_reply(&is_error), ": \xd0\x97\xd0\xb0\xd0\xba\xd1\x80\xd0\xb8\xd0\xb2\xd0\xb0\xd0\xbd\xd0\xb5\n") != NULL);
}

static void put_body_of(uint32_t body_bytes, const char *extra) {
    memset(arguments, 0, sizeof arguments);
    strcpy(arguments, "{\"title\":\"T\",\"body\":\"");
    memset(arguments + 21, 'b', body_bytes);
    strcpy(arguments + 21 + body_bytes, "\"");
    strcat(arguments, extra);
    strcat(arguments, "}");
}

static void t_the_four_texts_together_are_at_most_sixty_thousand_bytes(ctest_t *test) {
    CHECK(test, knowhow_ask_bench_reset());
    put_body_of(59999, "");
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_CREATE, arguments), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 4);
    put_body_of(60000, "");
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_OWNER, arguments,
                                 "the title, body, steps and tags together are 60001 bytes; at most 60,000\n"));
    put_body_of(59990, ",\"tags\":[\"abcdefghij\"]");
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_OWNER, arguments,
                                 "the title, body, steps and tags together are 60001 bytes; at most 60,000\n"));
    put_body_of(60001, "");
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_OWNER, arguments,
                                 "body must be at most 60,000 bytes of UTF-8 text; new line and tab are its only control characters\n"));
    CHECK(test, knowhow_ask_bench_refused_is(KNOWHOW_TOOL_CREATE, BENCH_OWNER, "{\"title\":\"T\",\"body\":\"a\\rb\"}",
                                 "body must be at most 60,000 bytes of UTF-8 text; new line and tab are its only control characters\n"));
    CHECK_EQ_I64(test, knowhow_ask_bench_ask(KNOWHOW_TOOL_CREATE, "{\"title\":\"T\",\"body\":\"a\\n\\tb\"}"), EVTEST_OK);
    CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 4);
}

static void t_a_worker_is_refused(ctest_t *test) {
    call_request call = {.ticket = {.conn = BENCH_CONN, .person = BENCH_OWNER, .tool = KNOWHOW_TOOL_CREATE},
                         .starts = BENCH_STARTS, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}, .args_bytes = 2};
    CHECK(test, knowhow_ask_bench_reset());
    for (uint8_t caller = 4; caller <= 5; caller++) {
        call.ticket.caller = caller;
        CHECK_EQ_I64(test, knowhow_ask_bench_send(&call, "{}", 2), EVTEST_OK);
        CHECK_EQ_U64(test, knowhow_ask_bench_outputs(), 0);
    }
}

CTEST_SUITE("knowhow_ask_write",
            {"an_owner_creates_an_article_with_its_text_and_blob", t_an_owner_creates_an_article_with_its_text_and_blob},
            {"the_stored_answer_folds_the_hash_once", t_the_stored_answer_folds_the_hash_once},
            {"a_failed_late_or_foreign_answer_stores_nothing", t_a_failed_late_or_foreign_answer_stores_nothing},
            {"staff_create_an_article_that_staff_can_read", t_staff_create_an_article_that_staff_can_read},
            {"staff_may_choose_staff_access_but_not_owners_only", t_staff_may_choose_staff_access_but_not_owners_only},
            {"strangers_and_readers_cannot_create", t_strangers_and_readers_cannot_create},
            {"titles_are_one_to_160_bytes_without_control_characters", t_titles_are_one_to_160_bytes_without_control_characters},
            {"the_four_texts_together_are_at_most_sixty_thousand_bytes", t_the_four_texts_together_are_at_most_sixty_thousand_bytes},
            {"a_worker_is_refused", t_a_worker_is_refused})
