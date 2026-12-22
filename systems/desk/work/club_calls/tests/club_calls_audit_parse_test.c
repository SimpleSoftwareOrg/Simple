#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/club_calls/club_calls.h"

typedef struct club_calls_audit_parse_spec {
    uint16_t operation;
    uint16_t status;
    uint32_t retry_after_s;
    uint8_t outcome;
    uint8_t exchanged;
    const char *body;
    size_t body_len;
} club_calls_audit_parse_spec;

typedef struct club_calls_audit_parse_expect {
    const char *body;
    uint64_t outcome;
    uint64_t verdict;
} club_calls_audit_parse_expect;

typedef struct club_calls_audit_parse_status_case {
    uint16_t status;
    uint64_t outcome;
} club_calls_audit_parse_status_case;

typedef struct club_calls_audit_builder {
    char *buffer;
    size_t capacity;
    size_t length;
    bool failed;
} club_calls_audit_builder;

static _Alignas(8) unsigned char club_calls_audit_parse_scratch[CLUB_PARSE_WORK_BYTES];
static club_calls_parse_out club_calls_audit_parse_out;
static club_calls_done_arg club_calls_audit_parse_done;
static char club_calls_audit_parse_body_buffer[22000];

static void club_calls_audit_builder_start(club_calls_audit_builder *builder, char *buffer, size_t capacity) {
    builder->buffer = buffer;
    builder->capacity = capacity;
    builder->length = 0u;
    builder->failed = false;
}

static void club_calls_audit_builder_add(club_calls_audit_builder *builder, const char *text) {
    size_t bytes = strlen(text);
    if (builder->failed || builder->length > builder->capacity || bytes > builder->capacity - builder->length) {
        builder->failed = true;
        return;
    }
    memcpy(builder->buffer + builder->length, text, bytes);
    builder->length += bytes;
}

static void club_calls_audit_builder_repeat(club_calls_audit_builder *builder, char byte, size_t count) {
    if (builder->failed || builder->length > builder->capacity || count > builder->capacity - builder->length) {
        builder->failed = true;
        return;
    }
    memset(builder->buffer + builder->length, byte, count);
    builder->length += count;
}

static bool club_calls_audit_parse_body_with(const char *body, size_t body_len, uint16_t operation,
                                             club_calls_parse_out *parsed) {
    return club_calls_parse_answer(&(club_calls_parse_in){
        .event = &(outcall_answered_headers){.go_seq = 5u, .status = 200u, .outcome = OUTCALL_OUTCOME_OK,
                                            .body_bytes = (uint32_t)body_len, .exchanged = 1u},
        .body = {body, body_len}, .scratch = club_calls_audit_parse_scratch,
        .scratch_cap = sizeof club_calls_audit_parse_scratch, .operation = operation}, parsed);
}

static bool club_calls_audit_parse_spec_run(const club_calls_audit_parse_spec *spec, club_calls_parse_out *parsed) {
    outcall_answered_headers event = {.go_seq = 5u, .retry_after_s = spec->retry_after_s, .status = spec->status,
                                      .outcome = spec->outcome, .body_bytes = (uint32_t)spec->body_len,
                                      .exchanged = spec->exchanged};
    club_calls_parse_in input = {.event = &event, .body = {spec->body, spec->body_len},
                                 .scratch = club_calls_audit_parse_scratch,
                                 .scratch_cap = sizeof club_calls_audit_parse_scratch, .operation = spec->operation};
    return club_calls_parse_answer(&input, parsed);
}

static const char *club_calls_audit_parse_ok_body(uint16_t operation) {
    static const char claim_none[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"none\\\"}\"}]}}";
    static const char report_ok[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";
    static const char renew_ok[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
        "\"{\\\"status\\\":\\\"ok\\\",\\\"lease_end_utc\\\":1700009000}\"}]}}";
    if (operation == CLUB_OP_CLAIM) return claim_none;
    return operation == CLUB_OP_REPORT ? report_ok : renew_ok;
}

static void t_club_calls_audit_parse_refuses_null_and_short_arguments(ctest_t *test) {
    outcall_answered_headers event = {.go_seq = 5u, .status = 200u, .outcome = OUTCALL_OUTCOME_OK, .exchanged = 1u};
    club_calls_parse_in input = {.event = &event, .body = {"x", 1u}, .scratch = club_calls_audit_parse_scratch,
                                 .scratch_cap = sizeof club_calls_audit_parse_scratch, .operation = 1u};
    CHECK(test, !club_calls_parse_answer(NULL, &club_calls_audit_parse_out));
    input.event = NULL;
    CHECK(test, !club_calls_parse_answer(&input, &club_calls_audit_parse_out));
    input.event = &event;
    CHECK(test, !club_calls_parse_answer(&input, NULL));
    club_calls_audit_parse_out.has_job = 7u;
    input.scratch = NULL;
    CHECK(test, !club_calls_parse_answer(&input, &club_calls_audit_parse_out));
    CHECK_EQ_U64(test, club_calls_audit_parse_out.has_job, 0u);
    input.scratch = club_calls_audit_parse_scratch;
    input.scratch_cap = CLUB_PARSE_WORK_BYTES - 1u;
    CHECK(test, !club_calls_parse_answer(&input, &club_calls_audit_parse_out));
    input.scratch_cap = sizeof club_calls_audit_parse_scratch;
    input.operation = 0u;
    CHECK(test, !club_calls_parse_answer(&input, &club_calls_audit_parse_out));
    input.operation = 4u;
    CHECK(test, !club_calls_parse_answer(&input, &club_calls_audit_parse_out));
}

static void t_club_calls_audit_parse_maps_driver_outcomes_for_each_call_kind(ctest_t *test) {
    for (uint16_t operation = CLUB_OP_CLAIM; operation <= CLUB_OP_MAX; operation++) {
        for (uint8_t outcome = OUTCALL_OUTCOME_REFUSED; outcome <= OUTCALL_OUTCOME_LOST; outcome++) {
            uint64_t expected = outcome >= OUTCALL_OUTCOME_UNREACHABLE && outcome <= OUTCALL_OUTCOME_NOT_CONFIGURED
                                    ? outcome : OUTCALL_OUTCOME_UNKNOWN;
            club_calls_audit_parse_spec spec = {.operation = operation, .status = 200u, .outcome = outcome,
                                                .exchanged = (uint8_t)(outcome & 1u), .body = "", .body_len = 0u};
            CHECK(test, club_calls_audit_parse_spec_run(&spec, &club_calls_audit_parse_out));
            CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, expected);
            CHECK_EQ_U64(test, club_calls_audit_parse_out.result.exchanged, outcome & 1u);
            CHECK_EQ_U64(test, club_calls_audit_parse_out.result.go_seq, 5u);
            CHECK_EQ_U64(test, club_calls_audit_parse_out.has_job, 0u);
            memcpy(&club_calls_audit_parse_done, club_calls_audit_parse_out.result.done_arg, sizeof club_calls_audit_parse_done);
            CHECK_EQ_U64(test, club_calls_audit_parse_done.verdict, 0u);
        }
    }
}

static void t_club_calls_audit_parse_accepts_ok_outcome_for_each_call_kind(ctest_t *test) {
    static const uint64_t verdicts[] = {CLUB_VERDICT_NO_JOB, CLUB_VERDICT_ACKED, CLUB_VERDICT_RENEWED};
    for (uint16_t operation = CLUB_OP_CLAIM; operation <= CLUB_OP_MAX; operation++) {
        const char *body = club_calls_audit_parse_ok_body(operation);
        club_calls_audit_parse_spec spec = {.operation = operation, .status = 200u, .outcome = OUTCALL_OUTCOME_OK,
                                            .exchanged = 2u, .body = body, .body_len = strlen(body)};
        CHECK(test, club_calls_audit_parse_spec_run(&spec, &club_calls_audit_parse_out));
        CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, OUTCALL_OUTCOME_OK);
        CHECK_EQ_U64(test, club_calls_audit_parse_out.result.exchanged, 1u);
        CHECK_EQ_U64(test, club_calls_audit_parse_out.has_job, 0u);
        memcpy(&club_calls_audit_parse_done, club_calls_audit_parse_out.result.done_arg, sizeof club_calls_audit_parse_done);
        CHECK_EQ_U64(test, club_calls_audit_parse_done.verdict, verdicts[operation - 1u]);
    }
}

static void t_club_calls_audit_parse_maps_http_status_for_ok_outcome(ctest_t *test) {
    static const club_calls_audit_parse_status_case cases[] = {
        {0u, 4u}, {1u, 4u}, {199u, 4u}, {200u, 0u}, {201u, 4u}, {204u, 4u}, {300u, 4u}, {400u, 4u},
        {401u, 6u}, {403u, 6u}, {404u, 4u}, {413u, 5u}, {429u, 7u}, {499u, 4u}, {500u, 9u},
        {503u, 9u}, {599u, 9u}, {600u, 4u}, {65535u, 4u}
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        const char *body = cases[index].status == 200u ? club_calls_audit_parse_ok_body(CLUB_OP_CLAIM) : "";
        club_calls_audit_parse_spec spec = {.operation = CLUB_OP_CLAIM, .status = cases[index].status,
                                            .outcome = OUTCALL_OUTCOME_OK, .exchanged = 1u,
                                            .body = body, .body_len = strlen(body)};
        CHECK(test, club_calls_audit_parse_spec_run(&spec, &club_calls_audit_parse_out));
        CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, cases[index].outcome);
        CHECK_EQ_U64(test, club_calls_audit_parse_out.result.http_status,
                     cases[index].status <= OUTCALL_STATUS_MAX ? cases[index].status : 0u);
        CHECK_EQ_U64(test, club_calls_audit_parse_out.result.exchanged, 1u);
        CHECK_EQ_U64(test, club_calls_audit_parse_out.has_job, 0u);
    }
}

static void t_club_calls_audit_parse_clamps_retry_after_and_normalizes_exchanged(ctest_t *test) {
    club_calls_audit_parse_spec spec = {.operation = CLUB_OP_REPORT, .status = 429u, .retry_after_s = 3601u,
                                        .outcome = OUTCALL_OUTCOME_TIMEOUT, .exchanged = 0u, .body = "", .body_len = 0u};
    CHECK(test, club_calls_audit_parse_spec_run(&spec, &club_calls_audit_parse_out));
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.retry_after_s, 3600u);
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.http_status, 429u);
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.exchanged, 0u);
    spec.retry_after_s = 7u;
    spec.status = 200u;
    spec.outcome = OUTCALL_OUTCOME_OK;
    spec.exchanged = 255u;
    const char *body = club_calls_audit_parse_ok_body(CLUB_OP_REPORT);
    spec.body = body;
    spec.body_len = strlen(body);
    CHECK(test, club_calls_audit_parse_spec_run(&spec, &club_calls_audit_parse_out));
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.retry_after_s, 7u);
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.exchanged, 1u);
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, 0u);
}

static void t_club_calls_audit_parse_maps_outer_and_inner_errors(ctest_t *test) {
    static const club_calls_audit_parse_expect cases[] = {
        {"not json", 4u, 0u},
        {"", 4u, 0u},
        {"{\"jsonrpc\":\"1.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{}\"}]}}", 4u, 0u},
        {"{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"not json\"}]}}", 4u, 0u},
        {"{\"jsonrpc\":\"2.0\",\"error\":{\"message\":\"lease_lost\"}}", 1u, 5u},
        {"{\"jsonrpc\":\"2.0\",\"error\":{\"message\":\"job_unknown\"}}", 1u, 6u},
        {"{\"jsonrpc\":\"2.0\",\"error\":{\"message\":\"not_allowed\"}}", 1u, 7u},
        {"{\"jsonrpc\":\"2.0\",\"error\":{\"message\":\"other\"}}", 1u, 9u},
        {"{\"jsonrpc\":\"2.0\",\"error\":{\"code\":-32000}}", 1u, 9u},
        {"{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"lease_lost\"}],\"isError\":true}}", 1u, 5u},
        {"{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"job_unknown\"}],\"isError\":true}}", 1u, 6u},
        {"{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"not_allowed\"}],\"isError\":true}}", 1u, 7u},
        {"{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"other\"}],\"isError\":true}}", 1u, 9u}
    };
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        club_calls_audit_parse_spec spec = {.operation = CLUB_OP_CLAIM, .status = 200u, .outcome = OUTCALL_OUTCOME_OK,
                                            .exchanged = 1u, .body = cases[index].body,
                                            .body_len = strlen(cases[index].body)};
        CHECK(test, club_calls_audit_parse_spec_run(&spec, &club_calls_audit_parse_out));
        CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, cases[index].outcome);
        CHECK_EQ_U64(test, club_calls_audit_parse_out.has_job, 0u);
        memcpy(&club_calls_audit_parse_done, club_calls_audit_parse_out.result.done_arg, sizeof club_calls_audit_parse_done);
        CHECK_EQ_U64(test, club_calls_audit_parse_done.verdict, cases[index].verdict);
    }
}

static void club_calls_audit_add_claim_prefix(club_calls_audit_builder *builder) {
    club_calls_audit_builder_add(builder,
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":"
        "\"{\\\"status\\\":\\\"job\\\",\\\"job_id\\\":\\\"0102030405060708090a0b0c0d0e0f10\\\","
        "\\\"pub_id\\\":\\\"1112131415161718191a1b1c1d1e1f20\\\","
        "\\\"playbook_hash\\\":\\\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\\\","
        "\\\"content_hash\\\":\\\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\\\","
        "\\\"lease_seq\\\":7,\\\"lease_end_utc\\\":1700001000,\\\"site_id\\\":3,\\\"flags\\\":1,");
}

static void club_calls_audit_build_inline_text_body(club_calls_audit_builder *builder, size_t text_len) {
    club_calls_audit_builder_start(builder, club_calls_audit_parse_body_buffer, sizeof club_calls_audit_parse_body_buffer);
    club_calls_audit_add_claim_prefix(builder);
    club_calls_audit_builder_add(builder, "\\\"text\\\":\\\"");
    club_calls_audit_builder_repeat(builder, 'a', text_len);
    club_calls_audit_builder_add(builder, "\\\",\\\"images\\\":[]}\"}]}}");
}

static void club_calls_audit_build_images_body(club_calls_audit_builder *builder, uint32_t image_count,
                                               const char *byte_text) {
    club_calls_audit_builder_start(builder, club_calls_audit_parse_body_buffer, sizeof club_calls_audit_parse_body_buffer);
    club_calls_audit_add_claim_prefix(builder);
    club_calls_audit_builder_add(builder, "\\\"text\\\":\\\"\\\",\\\"images\\\":[");
    for (uint32_t index = 0u; index < image_count; index++) {
        if (index != 0u) club_calls_audit_builder_add(builder, ",");
        club_calls_audit_builder_add(builder,
            "{\\\"hash\\\":\\\"dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd\\\",\\\"bytes\\\":");
        club_calls_audit_builder_add(builder, byte_text);
        club_calls_audit_builder_add(builder, "}");
    }
    club_calls_audit_builder_add(builder, "]}\"}]}}");
}

static void t_club_calls_audit_parse_inline_text_8192_accepts_8193_refuses(ctest_t *test) {
    club_calls_audit_builder builder;
    club_calls_audit_build_inline_text_body(&builder, 8192u);
    CHECK(test, !builder.failed);
    CHECK(test, club_calls_audit_parse_body_with(builder.buffer, builder.length, CLUB_OP_CLAIM, &club_calls_audit_parse_out));
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, club_calls_audit_parse_out.has_job, 1u);
    CHECK_EQ_U64(test, club_calls_audit_parse_out.job.text_bytes, 8192u);
    club_calls_audit_build_inline_text_body(&builder, 8193u);
    CHECK(test, !builder.failed);
    CHECK(test, club_calls_audit_parse_body_with(builder.buffer, builder.length, CLUB_OP_CLAIM, &club_calls_audit_parse_out));
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, club_calls_audit_parse_out.has_job, 0u);
    memcpy(&club_calls_audit_parse_done, club_calls_audit_parse_out.result.done_arg, sizeof club_calls_audit_parse_done);
    CHECK_EQ_U64(test, club_calls_audit_parse_done.verdict, 0u);
}

static void t_club_calls_audit_parse_images_4_accepts_5_and_bytes_edges_refuse(ctest_t *test) {
    club_calls_audit_builder builder;
    club_calls_audit_build_images_body(&builder, 4u, "1");
    CHECK(test, !builder.failed);
    CHECK(test, club_calls_audit_parse_body_with(builder.buffer, builder.length, CLUB_OP_CLAIM, &club_calls_audit_parse_out));
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, club_calls_audit_parse_out.has_job, 1u);
    CHECK_EQ_U64(test, club_calls_audit_parse_out.job.image_count, 4u);
    club_calls_audit_build_images_body(&builder, 5u, "1");
    CHECK(test, club_calls_audit_parse_body_with(builder.buffer, builder.length, CLUB_OP_CLAIM, &club_calls_audit_parse_out));
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    memcpy(&club_calls_audit_parse_done, club_calls_audit_parse_out.result.done_arg, sizeof club_calls_audit_parse_done);
    CHECK_EQ_U64(test, club_calls_audit_parse_done.verdict, CLUB_VERDICT_BAD_JOB);
    CHECK_EQ_U64(test, club_calls_audit_parse_done.has_bad_ids, 1u);
    club_calls_audit_build_images_body(&builder, 1u, "0");
    CHECK(test, club_calls_audit_parse_body_with(builder.buffer, builder.length, CLUB_OP_CLAIM, &club_calls_audit_parse_out));
    memcpy(&club_calls_audit_parse_done, club_calls_audit_parse_out.result.done_arg, sizeof club_calls_audit_parse_done);
    CHECK_EQ_U64(test, club_calls_audit_parse_done.verdict, CLUB_VERDICT_BAD_JOB);
    club_calls_audit_build_images_body(&builder, 1u, "16777217");
    CHECK(test, club_calls_audit_parse_body_with(builder.buffer, builder.length, CLUB_OP_CLAIM, &club_calls_audit_parse_out));
    memcpy(&club_calls_audit_parse_done, club_calls_audit_parse_out.result.done_arg, sizeof club_calls_audit_parse_done);
    CHECK_EQ_U64(test, club_calls_audit_parse_done.verdict, CLUB_VERDICT_BAD_JOB);
    club_calls_audit_build_images_body(&builder, 1u, "16777216");
    CHECK(test, club_calls_audit_parse_body_with(builder.buffer, builder.length, CLUB_OP_CLAIM, &club_calls_audit_parse_out));
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, club_calls_audit_parse_out.job.images[0].byte_len, 16777216u);
}

static void t_club_calls_audit_parse_rejects_cross_operation_status(ctest_t *test) {
    static const char ok_body[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"ok\\\"}\"}]}}";
    static const char none_body[] =
        "{\"jsonrpc\":\"2.0\",\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"{\\\"status\\\":\\\"none\\\"}\"}]}}";
    club_calls_audit_parse_spec spec = {.operation = CLUB_OP_CLAIM, .status = 200u, .outcome = 0u, .exchanged = 1u,
                                        .body = ok_body, .body_len = sizeof ok_body - 1u};
    CHECK(test, club_calls_audit_parse_spec_run(&spec, &club_calls_audit_parse_out));
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    spec.operation = CLUB_OP_REPORT;
    spec.body = none_body;
    spec.body_len = sizeof none_body - 1u;
    CHECK(test, club_calls_audit_parse_spec_run(&spec, &club_calls_audit_parse_out));
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    spec.operation = CLUB_OP_RENEW;
    CHECK(test, club_calls_audit_parse_spec_run(&spec, &club_calls_audit_parse_out));
    CHECK_EQ_U64(test, club_calls_audit_parse_out.result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

CTEST_SUITE("club_calls_audit_parse",
            {"club_calls_audit_parse_refuses_null_and_short_arguments",
             t_club_calls_audit_parse_refuses_null_and_short_arguments},
            {"club_calls_audit_parse_maps_driver_outcomes_for_each_call_kind",
             t_club_calls_audit_parse_maps_driver_outcomes_for_each_call_kind},
            {"club_calls_audit_parse_accepts_ok_outcome_for_each_call_kind",
             t_club_calls_audit_parse_accepts_ok_outcome_for_each_call_kind},
            {"club_calls_audit_parse_maps_http_status_for_ok_outcome",
             t_club_calls_audit_parse_maps_http_status_for_ok_outcome},
            {"club_calls_audit_parse_clamps_retry_after_and_exchanged",
             t_club_calls_audit_parse_clamps_retry_after_and_normalizes_exchanged},
            {"club_calls_audit_parse_maps_outer_and_inner_errors",
             t_club_calls_audit_parse_maps_outer_and_inner_errors},
            {"club_calls_audit_parse_inline_text_8192_accepts_8193_refuses",
             t_club_calls_audit_parse_inline_text_8192_accepts_8193_refuses},
            {"club_calls_audit_parse_images_4_accepts_5_and_bytes_edges_refuse",
             t_club_calls_audit_parse_images_4_accepts_5_and_bytes_edges_refuse},
            {"club_calls_audit_parse_rejects_cross_operation_status",
             t_club_calls_audit_parse_rejects_cross_operation_status})
