#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_request/posting_request.h"

static const char REQUEST_ONE_ID[] = "{\"post_id\":\"000102030405060708090a0b0c0d0e0f\"}";

static _Alignas(16) unsigned char request_memory[65536];
static char request_text[256];
static core_arena_t request_arena;
static core_buf_t request_words;
static args_reader request_reader;
static posting_request_pair request_pairs[POSTING_APPROVE_PERIOD_MAX];

static args_reader *request_open(ctest_t *test, const char *arguments) {
    CHECK(test, core_arena_init(&request_arena, request_memory, sizeof request_memory));
    CHECK(test, core_buf_init(&request_words, request_text, sizeof request_text));
    CHECK(test, args_open(&request_reader, &request_arena, core_str_from_cstr(arguments), &request_words));
    return &request_reader;
}

static uint8_t request_edit_reason(ctest_t *test, const char *arguments) {
    posting_request_edit input = {0};
    uint8_t reason = 0;
    CHECK(test, !posting_request_read_edit(request_open(test, arguments), &input, &reason));
    return reason;
}

static uint8_t request_period_reason(ctest_t *test, const char *arguments) {
    posting_request_period period = {0};
    uint8_t reason = 0;
    CHECK(test, !posting_request_read_period(request_open(test, arguments), request_pairs, &period, &reason));
    return reason;
}

static void t_request_edit_reads_text_and_pictures(ctest_t *test) {
    posting_request_edit input = {0};
    uint8_t reason = 0;
    args_reader *reader = request_open(test, "{\"post_id\":\"000102030405060708090a0b0c0d0e0f\",\"text\":\"abc\","
                                             "\"images\":[\"wide\"]}");
    CHECK(test, posting_request_read_edit(reader, &input, &reason));
    CHECK_EQ_U64(test, input.event.post_id[15], 15);
    CHECK_EQ_U64(test, input.event.text_bytes, 3);
    CHECK_EQ_U64(test, input.event.blob_hash[0], 0xba);
    CHECK_EQ_U64(test, input.event.has_images, 1);
    CHECK_EQ_U64(test, input.event.image_count, 1);
    CHECK_EQ_U64(test, input.given_inline, 1);
    CHECK_EQ_U64(test, input.text.len, 3);
}

static void t_request_edit_reads_a_blob(ctest_t *test) {
    posting_request_edit input = {0};
    uint8_t reason = 0;
    args_reader *reader = request_open(test, "{\"post_id\":\"000102030405060708090a0b0c0d0e0f\",\"text_blob\":{\"bytes\":8192,"
                                             "\"hash\":\"1111111111111111111111111111111111111111111111111111111111111111\"}}");
    CHECK(test, posting_request_read_edit(reader, &input, &reason));
    CHECK_EQ_U64(test, input.event.text_bytes, 8192);
    CHECK_EQ_U64(test, input.event.blob_hash[31], 0x11);
    CHECK_EQ_U64(test, input.event.has_images, 0);
    CHECK_EQ_U64(test, input.given_inline, 0);
}

static void t_request_edit_names_the_reason(ctest_t *test) {
    CHECK_EQ_U64(test, request_edit_reason(test, "{\"text\":\"abc\"}"), POSTING_REASON_BAD_ARGS);
    CHECK_EQ_U64(test, request_edit_reason(test, REQUEST_ONE_ID), POSTING_REASON_INLINE_TEXT);
    CHECK_EQ_U64(test, request_edit_reason(test, "{\"post_id\":\"000102030405060708090a0b0c0d0e0f\",\"text\":\"abc\","
                                                 "\"text_blob\":{}}"), POSTING_REASON_BAD_ARGS);
    CHECK_EQ_U64(test, request_edit_reason(test, "{\"post_id\":\"000102030405060708090a0b0c0d0e0f\",\"text_blob\":{}}"),
                 POSTING_REASON_BAD_BLOB);
    CHECK_EQ_U64(test, request_edit_reason(test, "{\"post_id\":\"000102030405060708090a0b0c0d0e0f\",\"text_blob\":{\"bytes\":8193,"
                                                 "\"hash\":\"1111111111111111111111111111111111111111111111111111111111111111\"}}"),
                 POSTING_REASON_TOO_LONG);
    CHECK_EQ_U64(test, request_edit_reason(test, "{\"post_id\":\"000102030405060708090a0b0c0d0e0f\",\"text\":\"abc\",\"images\":7}"),
                 POSTING_REASON_BAD_ARGS);
}

static void t_request_text_that_is_not_utf8_is_found(ctest_t *test) {
    static const char *const ELSEWHERE[] = {"{\"post_id\":\"\xff\",\"text\":\"a\"}", "{\"text\":\"a\"}", "{\"text\":7"};
    CHECK(test, core_arena_init(&request_arena, request_memory, sizeof request_memory));
    CHECK(test, posting_request_text_not_utf8(core_str_from_cstr("{\"text\" : \"a\\\"\xff\"}"), &request_arena));
    for (size_t index = 0; index < sizeof ELSEWHERE / sizeof ELSEWHERE[0]; index++) {
        CHECK(test, !posting_request_text_not_utf8(core_str_from_cstr(ELSEWHERE[index]), &request_arena));
    }
}

static void t_request_pair_needs_post_and_hash(ctest_t *test) {
    posting_request_pair pair;
    args_reader *reader = request_open(test, "{\"post_id\":\"000102030405060708090a0b0c0d0e0f\",\"content_hash\":"
                                             "\"1111111111111111111111111111111111111111111111111111111111111111\"}");
    CHECK(test, posting_request_read_pair(reader, &pair));
    CHECK_EQ_U64(test, pair.post_id[14], 14);
    CHECK_EQ_U64(test, pair.content_hash[0], 0x11);
    CHECK(test, !posting_request_read_pair(request_open(test, REQUEST_ONE_ID), &pair));
}

static void t_request_period_reads_its_pairs(ctest_t *test) {
    posting_request_period period = {0};
    uint8_t reason = 0;
    uint8_t other[EDITORIAL_ID_BYTES] = {9};
    args_reader *reader = request_open(test, "{\"from_utc\":-5,\"to_utc\":7,\"items\":[{\"post_id\":"
                                             "\"000102030405060708090a0b0c0d0e0f\",\"content_hash\":"
                                             "\"1111111111111111111111111111111111111111111111111111111111111111\"}]}");
    CHECK(test, posting_request_read_period(reader, request_pairs, &period, &reason));
    CHECK_EQ_I64(test, period.from_utc, -5);
    CHECK_EQ_I64(test, period.to_utc, 7);
    CHECK_EQ_U64(test, period.count, 1);
    CHECK(test, posting_request_has_post(request_pairs, period.count, request_pairs[0].post_id));
    CHECK(test, !posting_request_has_post(request_pairs, period.count, other));
}

static void t_request_period_names_the_reason(ctest_t *test) {
    CHECK_EQ_U64(test, request_period_reason(test, "{\"from_utc\":7,\"to_utc\":5,\"items\":[]}"), POSTING_REASON_BAD_PERIOD);
    CHECK_EQ_U64(test, request_period_reason(test, "{\"from_utc\":5,\"to_utc\":7}"), POSTING_REASON_BAD_ARGS);
    CHECK_EQ_U64(test, request_period_reason(test, "{\"from_utc\":5,\"to_utc\":7,\"items\":[{}]}"), POSTING_REASON_BAD_ARGS);
    CHECK_EQ_U64(test, request_period_reason(test, "{\"from_utc\":5,\"to_utc\":7,\"items\":["
                                                   "0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,"
                                                   "0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0]}"),
                 POSTING_REASON_TOO_MANY_PAIRS);
}

static void t_request_note_reads_reason_and_words(ctest_t *test) {
    editorial_note_wanted event = {0};
    core_str_t note = {NULL, 0};
    uint8_t reason = 0;
    CHECK(test, posting_request_read_note(request_open(test, REQUEST_ONE_ID), &event, &note, &reason));
    CHECK_EQ_U64(test, event.reason, 1);
    CHECK_EQ_U64(test, event.note_bytes, 0);
    CHECK(test, posting_request_read_note(request_open(test, "{\"post_id\":\"000102030405060708090a0b0c0d0e0f\","
                                                             "\"reason_code\":4,\"note\":\"late\"}"), &event, &note, &reason));
    CHECK_EQ_U64(test, event.reason, 4);
    CHECK_EQ_U64(test, event.note_bytes, 4);
    CHECK_EQ_I64(test, memcmp(note.ptr, "late", 4), 0);
    CHECK(test, !posting_request_read_note(request_open(test, "{\"post_id\":\"000102030405060708090a0b0c0d0e0f\","
                                                              "\"reason_code\":5}"), &event, &note, &reason));
    CHECK_EQ_U64(test, reason, POSTING_REASON_BAD_ARGS);
}

CTEST_SUITE("posting_request",
            {"edit_reads_text_and_pictures", t_request_edit_reads_text_and_pictures},
            {"edit_reads_a_blob", t_request_edit_reads_a_blob},
            {"edit_names_the_reason", t_request_edit_names_the_reason},
            {"text_that_is_not_utf8_is_found", t_request_text_that_is_not_utf8_is_found},
            {"pair_needs_post_and_hash", t_request_pair_needs_post_and_hash},
            {"period_reads_its_pairs", t_request_period_reads_its_pairs},
            {"period_names_the_reason", t_request_period_names_the_reason},
            {"note_reads_reason_and_words", t_request_note_reads_reason_and_words})
