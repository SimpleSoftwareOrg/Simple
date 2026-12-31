#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/submit_ask/tests/submit_ask_bench.h"

static void submit_ask_refusal_check_answer(ctest_t *test, uint64_t reason, uint64_t expected_tool,
                                            const char *sentence) {
    sources_submit_answered answer;
    sources_submit_refused refused;
    call_reply reply;
    char text[260];
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_SUBMIT_SEEN), 0);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_SUBMIT_REFUSED), 1);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_SUBMIT_ANSWERED), 1);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_CALL_REPLY), 1);
    CHECK_EQ_U64(test, submit_ask_bench_outputs(), 3);
    CHECK(test, submit_ask_bench_read_refused(0, &refused));
    CHECK_EQ_U64(test, refused.reason, reason);
    CHECK_EQ_U64(test, refused.tool, expected_tool);
    CHECK(test, submit_ask_bench_read_answered(0, &answer, text, sizeof text));
    CHECK_EQ_U64(test, answer.outcome, 4);
    CHECK_EQ_U64(test, answer.reason, reason);
    CHECK_EQ_STR(test, text, sentence);
    CHECK(test, submit_ask_bench_read_reply(0, &reply, text, sizeof text));
    CHECK_EQ_U64(test, reply.is_error, 1);
    CHECK_EQ_STR(test, text, sentence);
    CHECK_EQ_U64(test, submit_ask_refused_count(submit_ask_bench_book()), 1);
    CHECK_EQ_U64(test, submit_ask_accepted_count(submit_ask_bench_book()), 0);
    CHECK_EQ_U64(test, submit_ask_dedup_count(submit_ask_bench_book()), 0);
}

static void submit_ask_refusal_check_answer_without_record(ctest_t *test, const char *sentence) {
    sources_submit_answered answer;
    call_reply reply;
    char text[260];
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_MESSAGE_READY), 0);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_SUBMIT_SEEN), 0);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_SUBMIT_REFUSED), 0);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_SUBMIT_ANSWERED), 1);
    CHECK_EQ_U64(test, submit_ask_bench_count_kind(SOURCES_CALL_REPLY), 1);
    CHECK_EQ_U64(test, submit_ask_bench_outputs(), 2);
    CHECK(test, submit_ask_bench_read_answered(0, &answer, text, sizeof text));
    CHECK_EQ_U64(test, answer.outcome, 4);
    CHECK_EQ_U64(test, answer.reason, 1);
    CHECK_EQ_STR(test, text, sentence);
    CHECK(test, submit_ask_bench_read_reply(0, &reply, text, sizeof text));
    CHECK_EQ_U64(test, reply.is_error, 1);
    CHECK_EQ_STR(test, text, sentence);
    CHECK_EQ_U64(test, submit_ask_refused_count(submit_ask_bench_book()), 0);
    CHECK_EQ_U64(test, submit_ask_accepted_count(submit_ask_bench_book()), 0);
    CHECK_EQ_U64(test, submit_ask_dedup_count(submit_ask_bench_book()), 0);
}

static void submit_ask_refusal_t_malformed_json_args_field_refused(ctest_t *test) {
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, "{"));
    submit_ask_refusal_check_answer(test, 8, 0, "refused: invalid argument.");
}

static void submit_ask_refusal_t_tool_above_family_caller_refused(ctest_t *test) {
    submit_ask_bench_call spec = {.conn = 1, .person = SUBMIT_ASK_BENCH_WORKER_ONE, .tool = 6,
                                  .caller = CALL_CALLER_INBOX,
                                  .time_us = (int64_t)SUBMIT_ASK_BENCH_BASE_TIME_S * 1000000,
                                  .args_json = "{}"};
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_send(&spec));
    submit_ask_refusal_check_answer_without_record(test, "refused: caller not permitted.");
}

static void submit_ask_refusal_t_missing_site_field_refused(ctest_t *test) {
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, "{}"));
    submit_ask_refusal_check_answer(test, 8, 0, "refused: invalid argument.");
}

static void submit_ask_refusal_t_missing_blob_bytes_field_refused(ctest_t *test) {
    static const char args[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"1111111111111111111111111111111111111111111111111111111111111111\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text_blob\":{\"hash\":\"4444444444444444444444444444444444444444444444444444444444444444\"}}";
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, args));
    submit_ask_refusal_check_answer(test, 8, 0, "refused: invalid argument.");
}

static void submit_ask_refusal_t_missing_blob_inline_refused(ctest_t *test) {
    static const char args[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"1111111111111111111111111111111111111111111111111111111111111111\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\"}";
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, args));
    submit_ask_refusal_check_answer(test, 4, 0, "refused: upload the text and pass its blob reference.");
}

static void submit_ask_refusal_t_non_object_blob_field_refused(ctest_t *test) {
    static const char args[] =
        "{\"site\":\"mail_alpha\","
        "\"message_id\":\"1111111111111111111111111111111111111111111111111111111111111111\","
        "\"time_utc\":1769939600,"
        "\"sender\":\"2222222222222222222222222222222222222222222222222222222222222222\","
        "\"thread\":\"3333333333333333333333333333333333333333333333333333333333333333\","
        "\"text_blob\":[]}";
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, args));
    submit_ask_refusal_check_answer(test, 8, 0, "refused: invalid argument.");
}

static void submit_ask_refusal_t_missing_time_utc_time_refused(ctest_t *test) {
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_submit_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S,
                                             "{\"site\":\"mail_alpha\"}"));
    submit_ask_refusal_check_answer(test, 7, 0, "refused: invalid time.");
}

static void submit_ask_refusal_t_known_unknown_key_field_refused(ctest_t *test) {
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_known_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S,
                                            "{\"extra_key\":7}"));
    submit_ask_refusal_check_answer(test, 8, 1, "refused: invalid argument.");
}

static void submit_ask_refusal_t_known_missing_ids_field_refused(ctest_t *test) {
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_known_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S,
                                            "{\"site\":\"mail_alpha\"}"));
    submit_ask_refusal_check_answer(test, 8, 1, "refused: invalid argument.");
}

static void submit_ask_refusal_t_known_empty_site_unknown_site_refused(ctest_t *test) {
    static const char args[] =
        "{\"site\":\"\",\"message_ids\":["
        "\"1111111111111111111111111111111111111111111111111111111111111111\"]}";
    CHECK(test, submit_ask_bench_open());
    CHECK(test, submit_ask_bench_configure_default());
    CHECK(test, submit_ask_bench_known_json(SUBMIT_ASK_BENCH_WORKER_ONE, SUBMIT_ASK_BENCH_BASE_TIME_S, args));
    submit_ask_refusal_check_answer(test, 3, 1, "refused: unknown site.");
}

typedef struct submit_ask_refusal_sink {
    unsigned char buffer[1024];
    char answered_text[260];
    sources_submit_answered answered;
    call_reply reply;
    uint32_t used;
    uint32_t pending_offset;
    uint32_t answered_count;
    uint32_t reply_count;
    uint32_t other_count;
    uint16_t pending_kind;
    uint8_t pending_active;
    uint8_t reserved[5];
} submit_ask_refusal_sink;

static submit_ask_refusal_sink submit_ask_refusal_output;

static unsigned char *submit_ask_refusal_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    submit_ask_refusal_sink *sink = &submit_ask_refusal_output;
    (void)out;
    if (len > sizeof sink->buffer - sink->used) return NULL;
    sink->pending_offset = sink->used;
    sink->pending_kind = kind;
    sink->pending_active = 1;
    sink->used += len;
    return sink->buffer + sink->pending_offset;
}

static void submit_ask_refusal_capture_answer(submit_ask_refusal_sink *sink) {
    uint32_t text_bytes = 0;
    memcpy(&sink->answered, sink->buffer + sink->pending_offset, sizeof sink->answered);
    text_bytes = sink->answered.text_bytes;
    if (text_bytes > 0 && text_bytes < sizeof sink->answered_text) {
        memcpy(sink->answered_text, sink->buffer + sink->pending_offset + sizeof sink->answered, text_bytes);
    }
    if (text_bytes < sizeof sink->answered_text) {
        sink->answered_text[text_bytes] = '\0';
    }
    sink->answered_count += 1;
}

static void submit_ask_refusal_commit(ev_out *out) {
    submit_ask_refusal_sink *sink = &submit_ask_refusal_output;
    (void)out;
    if (sink->pending_active == 0) return;
    if (sink->pending_kind == SOURCES_SUBMIT_ANSWERED) {
        submit_ask_refusal_capture_answer(sink);
    } else if (sink->pending_kind == SOURCES_CALL_REPLY) {
        memcpy(&sink->reply, sink->buffer + sink->pending_offset, sizeof sink->reply);
        sink->reply_count += 1;
    } else {
        sink->other_count += 1;
    }
    sink->pending_active = 0;
}

static void *submit_ask_refusal_scratch_missing(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0;
    return NULL;
}

static const ev_out_ops submit_ask_refusal_out_ops = {
    .reserve = submit_ask_refusal_reserve,
    .commit = submit_ask_refusal_commit,
    .scratch = submit_ask_refusal_scratch_missing,
};

static void submit_ask_refusal_t_scratch_missing_unavailable_broken(ctest_t *test) {
    static const char sentence[] = "refused: inbox submit is not available.";
    const ev_handler *handler = &submit_ask_module.handlers[0];
    call_request request = {.ticket = {.conn = 1, .person = SUBMIT_ASK_BENCH_WORKER_ONE,
                                      .tool = SUBMIT_ASK_TOOL_SUBMIT, .caller = CALL_CALLER_INBOX},
                            .starts = 1, .address = {.system = SOURCES_SYSTEM_NUMBER, .slot = SOURCES_SCOPE},
                            .args_bytes = 2};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = sizeof request, .kind = SOURCES_CALL_ASKED,
                    .time_us = (int64_t)SUBMIT_ASK_BENCH_BASE_TIME_S * 1000000};
    ev_view view = {.system = SOURCES_SYSTEM_NUMBER, .base = SOURCES_SCOPE * EV_SCOPE_KINDS};
    ev_out out = {.ops = &submit_ask_refusal_out_ops};
    memset(&submit_ask_refusal_output, 0, sizeof submit_ask_refusal_output);
    memcpy(payload, &request, sizeof request);
    handler->handle(&view, &head, payload, &out);
    CHECK_EQ_U64(test, submit_ask_refusal_output.answered_count, 1);
    CHECK_EQ_U64(test, submit_ask_refusal_output.reply_count, 1);
    CHECK_EQ_U64(test, submit_ask_refusal_output.other_count, 0);
    CHECK_EQ_U64(test, submit_ask_refusal_output.answered.outcome, 6);
    CHECK_EQ_U64(test, submit_ask_refusal_output.answered.reason, 10);
    CHECK_EQ_STR(test, submit_ask_refusal_output.answered_text, sentence);
    CHECK_EQ_U64(test, submit_ask_refusal_output.reply.is_error, 1);
}

CTEST_SUITE("submit_ask_refusal",
            {"malformed_json_args_field_refused",
             submit_ask_refusal_t_malformed_json_args_field_refused},
            {"tool_above_family_caller_refused",
             submit_ask_refusal_t_tool_above_family_caller_refused},
            {"missing_site_field_refused",
             submit_ask_refusal_t_missing_site_field_refused},
            {"missing_blob_bytes_field_refused",
             submit_ask_refusal_t_missing_blob_bytes_field_refused},
            {"missing_blob_inline_refused",
             submit_ask_refusal_t_missing_blob_inline_refused},
            {"non_object_blob_field_refused",
             submit_ask_refusal_t_non_object_blob_field_refused},
            {"missing_time_utc_time_refused",
             submit_ask_refusal_t_missing_time_utc_time_refused},
            {"known_unknown_key_field_refused",
             submit_ask_refusal_t_known_unknown_key_field_refused},
            {"known_missing_ids_field_refused",
             submit_ask_refusal_t_known_missing_ids_field_refused},
            {"known_empty_site_unknown_site_refused",
             submit_ask_refusal_t_known_empty_site_unknown_site_refused},
            {"scratch_missing_unavailable_broken",
             submit_ask_refusal_t_scratch_missing_unavailable_broken})
