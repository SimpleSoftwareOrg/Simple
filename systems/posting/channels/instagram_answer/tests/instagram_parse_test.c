#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static instagram_parse_scratch scratch;
static instagram_parse_outcome slot_a;
static instagram_parse_outcome slot_b;
static instagram_parse_outcome slot_c;
static instagram_parse_outcome slot_d;
static instagram_parse_outcome slot_e;
static instagram_parse_outcome slot_f;
static instagram_parse_outcome slot_g;

static const instagram_parse_outcome *parse_into(const instagram_call_record *rec, const outcall_answered *event,
                                                 const char *body_text, instagram_parse_outcome *dest) {
    instagram_parse_input input = {
        .record = rec,
        .target = NULL,
        .event = event,
        .scratch = &scratch,
        .body = body_text != NULL ? core_str_from_cstr(body_text) : (core_str_t){NULL, 0},
    };
    instagram_parse_answer(&input, dest);
    return dest;
}

static channels_done_arg done_of(const instagram_parse_outcome *outcome) {
    channels_done_arg done;
    memcpy(&done, outcome->result.done_arg, sizeof done);
    return done;
}

static void t_step_one_and_two_success(ctest_t *test) {
    instagram_call_record rec1 = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_call_record rec2 = bench_make_record(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_10");
    outcall_answered event = bench_make_answered(11, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const instagram_parse_outcome *out1 = parse_into(&rec1, &event, "{\"id\":\"ctr_100200300\"}", &slot_a);
    const instagram_parse_outcome *out2 = parse_into(&rec2, &event, "{\"id\":\"med_900800700600\"}", &slot_b);
    channels_done_arg done1 = done_of(out1);
    channels_done_arg done2 = done_of(out2);
    CHECK_EQ_U64(test, out1->result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, out1->result.exchanged, 1);
    CHECK_EQ_U64(test, done1.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK_EQ_MEM(test, done1.remote_id, done1.remote_id_bytes, "ctr_100200300", 13);
    CHECK_EQ_U64(test, out2->result.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_MEM(test, done2.remote_id, done2.remote_id_bytes, "med_900800700600", 16);
}

static void t_step_one_rejects_oversize_or_missing_id(ctest_t *test) {
    instagram_call_record rec = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered event = bench_make_answered(11, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    CHECK_EQ_U64(test, parse_into(&rec, &event, "{\"id\":\"12345678901234567890123456789012\"}",
                                  &slot_a)->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parse_into(&rec, &event, "{}", &slot_a)->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parse_into(&rec, &event, "{\"id\":\"\"}", &slot_a)->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parse_into(&rec, &event, "not-json", &slot_a)->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_container_status_values(ctest_t *test) {
    instagram_call_record rec = bench_make_record(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_55");
    outcall_answered event = bench_make_answered(11, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const instagram_parse_outcome *fin = parse_into(&rec, &event, "{\"status_code\":\"FINISHED\",\"id\":\"ctr_55\"}", &slot_a);
    const instagram_parse_outcome *prog = parse_into(&rec, &event, "{\"status_code\":\"IN_PROGRESS\",\"id\":\"ctr_55\"}", &slot_b);
    const instagram_parse_outcome *err = parse_into(&rec, &event, "{\"status_code\":\"ERROR\",\"id\":\"ctr_55\"}", &slot_c);
    const instagram_parse_outcome *exp = parse_into(&rec, &event, "{\"status_code\":\"EXPIRED\",\"id\":\"ctr_55\"}", &slot_d);
    const instagram_parse_outcome *pub = parse_into(&rec, &event, "{\"status_code\":\"PUBLISHED\",\"id\":\"med_55\"}", &slot_e);
    const instagram_parse_outcome *unk = parse_into(&rec, &event, "{\"status_code\":\"WEIRD\",\"id\":\"ctr_55\"}", &slot_f);
    CHECK_EQ_U64(test, done_of(fin).check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_U64(test, fin->container_state, INSTAGRAM_STATUS_FINISHED);
    CHECK_EQ_U64(test, done_of(prog).check_verdict, CHANNELS_CHECK_UNSURE);
    CHECK_EQ_U64(test, done_of(err).check_verdict, CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, done_of(exp).check_verdict, CHANNELS_CHECK_ABSENT);
    CHECK_EQ_U64(test, done_of(pub).check_verdict, CHANNELS_CHECK_PRESENT);
    CHECK_EQ_MEM(test, done_of(pub).remote_id, done_of(pub).remote_id_bytes, "med_55", 6);
    CHECK_EQ_U64(test, unk->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_container_of_another_number_decides_nothing(ctest_t *test) {
    static const char *const states[] = {"FINISHED", "IN_PROGRESS", "ERROR", "EXPIRED"};
    instagram_call_record rec = bench_make_record(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_55");
    outcall_answered event = bench_make_answered(11, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    char body[96];
    for (size_t index = 0; index < sizeof states / sizeof states[0]; index++) {
        const instagram_parse_outcome *out;
        (void)snprintf(body, sizeof body, "{\"status_code\":\"%s\",\"id\":\"ctr_5\"}", states[index]);
        out = parse_into(&rec, &event, body, &slot_a);
        CHECK_EQ_U64(test, out->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, done_of(out).check_verdict, CHANNELS_CHECK_NONE);
        CHECK_EQ_U64(test, done_of(out).remote_id_bytes, 0);
        (void)snprintf(body, sizeof body, "{\"status_code\":\"%s\"}", states[index]);
        CHECK_EQ_U64(test, parse_into(&rec, &event, body, &slot_a)->result.outcome, OUTCALL_OUTCOME_OK);
    }
}

static void t_step_sent_aside_is_unclear(ctest_t *test) {
    static const uint16_t operations[] = {CHANNELS_OP_SEND, CHANNELS_OP_PUBLISH_STEP};
    outcall_answered event = bench_make_answered(11, 302, INSTAGRAM_DRIVER_ANSWERED, 1);
    for (size_t index = 0; index < sizeof operations / sizeof operations[0]; index++) {
        instagram_call_record rec = bench_make_record(operations[index], CHANNELS_STEP_CONTAINER, "ctr_55");
        const instagram_parse_outcome *out = parse_into(&rec, &event, "{\"id\":\"med_1\"}", &slot_a);
        CHECK_EQ_U64(test, out->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
        CHECK_EQ_U64(test, done_of(out).remote_id_bytes, 0);
    }
}

static void t_graph_error_auth_and_rate_limits(ctest_t *test) {
    instagram_call_record rec = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered ev400 = bench_make_answered(11, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    outcall_answered ev429 = bench_make_answered(11, 429, INSTAGRAM_DRIVER_ANSWERED, 1);
    const instagram_parse_outcome *err190 = parse_into(&rec, &ev400, "{\"error\":{\"message\":\"tok\",\"code\":190}}", &slot_a);
    const instagram_parse_outcome *err4 = parse_into(&rec, &ev400, "{\"error\":{\"code\":4}}", &slot_b);
    const instagram_parse_outcome *err17 = parse_into(&rec, &ev400, "{\"error\":{\"code\":17}}", &slot_c);
    const instagram_parse_outcome *err32 = parse_into(&rec, &ev400, "{\"error\":{\"code\":32}}", &slot_d);
    const instagram_parse_outcome *err613 = parse_into(&rec, &ev400, "{\"error\":{\"code\":613}}", &slot_e);
    const instagram_parse_outcome *err_day = parse_into(&rec, &ev400, "{\"error\":{\"code\":9,\"error_subcode\":2207042}}", &slot_f);
    const instagram_parse_outcome *err429 = parse_into(&rec, &ev429, "{}", &slot_g);
    CHECK_EQ_U64(test, err190->result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, done_of(err190).error_code, 190);
    CHECK_EQ_U64(test, err4->result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, err17->result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, err32->result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, err613->result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, err_day->result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, err_day->error_subcode, 2207042);
    CHECK_EQ_U64(test, err429->result.outcome, OUTCALL_OUTCOME_LIMITED);
}

static void t_graph_error_perm_and_content(ctest_t *test) {
    instagram_call_record rec1 = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered ev400 = bench_make_answered(11, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    CHECK_EQ_U64(test, parse_into(&rec1, &ev400, "{\"error\":{\"code\":10}}", &slot_a)->result.outcome,
                 OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, parse_into(&rec1, &ev400, "{\"error\":{\"code\":200}}", &slot_a)->result.outcome,
                 OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, parse_into(&rec1, &ev400, "{\"error\":{\"code\":299}}", &slot_a)->result.outcome,
                 OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, parse_into(&rec1, &ev400, "{\"error\":{\"code\":100}}", &slot_a)->result.outcome,
                 OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, parse_into(&rec1, &ev400, "{\"error\":{\"code\":36003}}", &slot_a)->result.outcome,
                 OUTCALL_OUTCOME_REFUSED);
}

static void t_graph_error_not_ready_and_unknown(ctest_t *test) {
    instagram_call_record rec1 = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    instagram_call_record rec2 = bench_make_record(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    outcall_answered ev400 = bench_make_answered(11, 400, INSTAGRAM_DRIVER_ANSWERED, 1);
    outcall_answered ev500 = bench_make_answered(11, 500, INSTAGRAM_DRIVER_ANSWERED, 1);
    CHECK_EQ_U64(test, parse_into(&rec2, &ev400, "{\"error\":{\"code\":9007}}", &slot_a)->result.outcome,
                 OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, parse_into(&rec2, &ev400, "{\"error\":{\"code\":99,\"error_subcode\":2207027}}",
                                  &slot_a)->result.outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK_EQ_U64(test, parse_into(&rec1, &ev400, "{\"error\":{\"code\":1}}", &slot_a)->result.outcome,
                 OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, parse_into(&rec2, &ev400, "{\"error\":{\"code\":2}}", &slot_a)->result.outcome,
                 OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, parse_into(&rec1, &ev500, "{\"error\":{\"code\":100}}", &slot_a)->result.outcome,
                 OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, parse_into(&rec2, &ev500, "gateway error", &slot_a)->result.outcome,
                 OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, parse_into(&rec1, &ev400, "{\"error\":{\"code\":777}}", &slot_a)->result.outcome,
                 OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK_EQ_U64(test, parse_into(&rec1, &ev400, "{\"error\":{}}", &slot_a)->result.outcome,
                 OUTCALL_OUTCOME_BAD_ANSWER);
}

static void t_a_5xx_decides_nothing_whatever_code_it_names(ctest_t *test) {
    static const uint16_t statuses[] = {500, 503, 599};
    static const char *const bodies[] = {
        "{\"error\":{\"code\":190}}", "{\"error\":{\"code\":10}}", "{\"error\":{\"code\":200}}", "{\"error\":{\"code\":299}}",
        "{\"error\":{\"code\":4}}", "{\"error\":{\"code\":17}}", "{\"error\":{\"code\":32}}", "{\"error\":{\"code\":613}}",
        "{\"error\":{\"code\":9,\"error_subcode\":2207042}}", "{\"error\":{\"code\":9007}}",
        "{\"error\":{\"code\":99,\"error_subcode\":2207027}}", "{\"error\":{\"code\":100}}", "{\"error\":{\"code\":777}}"};
    static const uint8_t calls[][2] = {{CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER}, {CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH},
                                       {CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER}, {CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH}};
    for (size_t row = 0; row < 3u * 13u * 4u; row++) {
        const outcall_answered event = bench_make_answered(11, statuses[row % 3u], INSTAGRAM_DRIVER_ANSWERED, 1);
        const instagram_call_record record = bench_make_record(calls[row / 39u][0], calls[row / 39u][1], "ctr_1");
        const instagram_parse_outcome *out = parse_into(&record, &event, bodies[row / 3u % 13u], &slot_a);
        CHECK_EQ_U64(test, out->result.outcome, OUTCALL_OUTCOME_UNKNOWN);
        CHECK_EQ_U64(test, done_of(out).flags, CHANNELS_DONE_FLAG_EXCHANGED);
        CHECK(test, done_of(out).error_code != 0);
    }
}

static void t_a_5xx_to_the_quota_decides_nothing(ctest_t *test) {
    const instagram_call_record record = bench_make_record(CHANNELS_OP_CHECK, CHANNELS_STEP_SINGLE, "quota");
    const outcall_answered event = bench_make_answered(11, 500, INSTAGRAM_DRIVER_ANSWERED, 1);
    CHECK_EQ_U64(test, parse_into(&record, &event, "{\"error\":{\"code\":190}}", &slot_a)->result.outcome, OUTCALL_OUTCOME_UNKNOWN);
}

static void t_driver_outcomes_preserve_exchanged(ctest_t *test) {
    instagram_call_record rec2 = bench_make_record(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_1");
    outcall_answered event;
    const instagram_parse_outcome *res;
    event = bench_make_answered(11, 0, INSTAGRAM_DRIVER_UNREACHABLE, 0);
    res = parse_into(&rec2, &event, NULL, &slot_a);
    CHECK_EQ_U64(test, res->result.outcome, OUTCALL_OUTCOME_UNREACHABLE);
    CHECK_EQ_U64(test, done_of(res).flags, CHANNELS_DONE_FLAG_NOT_SENT);
    event = bench_make_answered(11, 0, INSTAGRAM_DRIVER_UNREACHABLE, 1);
    res = parse_into(&rec2, &event, NULL, &slot_b);
    CHECK_EQ_U64(test, res->result.outcome, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, done_of(res).flags, CHANNELS_DONE_FLAG_EXCHANGED);
    event = bench_make_answered(11, 0, INSTAGRAM_DRIVER_NO_SECRET, 0);
    res = parse_into(&rec2, &event, NULL, &slot_c);
    CHECK_EQ_U64(test, res->result.outcome, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK_EQ_U64(test, done_of(res).flags, CHANNELS_DONE_FLAG_NOT_SENT);
    event = bench_make_answered(11, 200, INSTAGRAM_DRIVER_TOO_LARGE, 1);
    res = parse_into(&rec2, &event, NULL, &slot_d);
    CHECK_EQ_U64(test, res->result.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    event = bench_make_answered(11, 0, INSTAGRAM_DRIVER_AGAIN, 0);
    res = parse_into(&rec2, &event, NULL, &slot_e);
    CHECK_EQ_U64(test, res->result.outcome, OUTCALL_OUTCOME_UNKNOWN);
}

static void t_http_200_error_envelope_is_not_success(ctest_t *test) {
    instagram_call_record rec = bench_make_record(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    outcall_answered event = bench_make_answered(11, 200, INSTAGRAM_DRIVER_ANSWERED, 1);
    const instagram_parse_outcome *out = parse_into(&rec, &event, "{\"error\":{\"message\":\"expired\",\"code\":190}}",
                                                    &slot_a);
    CHECK_EQ_U64(test, out->result.outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK_EQ_U64(test, done_of(out).error_code, 190);
}

CTEST_SUITE("instagram_parse",
            {"step_one_and_two_success", t_step_one_and_two_success},
            {"step_one_rejects_oversize_or_missing_id", t_step_one_rejects_oversize_or_missing_id},
            {"container_status_values", t_container_status_values},
            {"container_of_another_number_decides_nothing", t_container_of_another_number_decides_nothing},
            {"step_sent_aside_is_unclear", t_step_sent_aside_is_unclear},
            {"graph_error_auth_and_rate_limits", t_graph_error_auth_and_rate_limits},
            {"graph_error_perm_and_content", t_graph_error_perm_and_content},
            {"graph_error_not_ready_and_unknown", t_graph_error_not_ready_and_unknown},
            {"a_5xx_decides_nothing_whatever_code_it_names", t_a_5xx_decides_nothing_whatever_code_it_names},
            {"a_5xx_to_the_quota_decides_nothing", t_a_5xx_to_the_quota_decides_nothing},
            {"driver_outcomes_preserve_exchanged", t_driver_outcomes_preserve_exchanged},
            {"http_200_error_envelope_is_not_success", t_http_200_error_envelope_is_not_success})
