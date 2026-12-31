#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

static const char CREDENTIALS[] =
    "REFRESH_KEY=renew-key-delta-3333\n"
    "REFRESH_KEY_HOSTS=token.example\n"
    "OTHER_KEY=other-sec-gamma-4444\n"
    "OTHER_KEY_HOSTS=other.example\n"
    "SERVICE_TAKEN_HOSTS=token.example,api.example\n";

static const char OLD_TOKEN[] = "stale-tok-alpha-1111";
static const char NEW_TOKEN[] = "fresh-val-bravo-2222";
static const char REFRESH_KEY[] = "renew-key-delta-3333";
static const char OTHER_KEY[] = "other-sec-gamma-4444";

static fx_template path_part;
static fx_template auth_part;
static fx_template body_part;
static fx_template rules_part;
static unsigned char seen_answers[8192];
static size_t seen_used;
static bool seen_overflow;

static void record_reset(void) {
    memset(seen_answers, 0, sizeof seen_answers);
    seen_used = 0;
    seen_overflow = false;
    fx_on_answer = NULL;
}

static void record_answer(uint8_t subsystem, const unsigned char *payload, uint32_t len) {
    (void)subsystem;
    if (len > sizeof seen_answers - seen_used) {
        seen_overflow = true;
        return;
    }
    memcpy(seen_answers + seen_used, payload, len);
    seen_used += len;
}

static const fx_answer_ops record_answer_ops = {.seen = record_answer};

static bool token_absent(const char *secret, const char *lines) {
    core_str_t needle = https_fx_text(secret);
    if (fx_logged(needle) || fx_driver_holds(needle)) return false;
    if (fx_holds_run(seen_answers, seen_used, needle)) return false;
    return !fx_holds_run((const unsigned char *)lines, strlen(lines), needle);
}

static core_str_t bearer_taken(const char *name) {
    fx_template_begin(&auth_part);
    cred_open(&auth_part.writer, CRED_GROUP, 0);
    cred_put_literal(&auth_part.writer, https_fx_text("Bearer "));
    cred_put_name(&auth_part.writer, CRED_TAKEN, https_fx_text(name));
    cred_close(&auth_part.writer);
    return fx_template_end(&auth_part);
}

static core_str_t bearer_secret(const char *name) {
    fx_template_begin(&auth_part);
    cred_open(&auth_part.writer, CRED_GROUP, 0);
    cred_put_literal(&auth_part.writer, https_fx_text("Bearer "));
    cred_put_name(&auth_part.writer, CRED_SECRET, https_fx_text(name));
    cred_close(&auth_part.writer);
    return fx_template_end(&auth_part);
}

static core_str_t refresh_body(void) {
    fx_template_begin(&body_part);
    cred_put_literal(&body_part.writer, https_fx_text("grant_type=refresh_token&refresh_token="));
    cred_open(&body_part.writer, CRED_PERCENT, 0);
    cred_put_name(&body_part.writer, CRED_SECRET, https_fx_text("REFRESH_KEY"));
    cred_close(&body_part.writer);
    return fx_template_end(&body_part);
}

static core_str_t refresh_rules(void) {
    fx_template_begin(&rules_part);
    cred_put_name(&rules_part.writer, CRED_TAKEN, https_fx_text("access_token"));
    cred_put_plain(&rules_part.writer, CRED_PLAIN_NUMBER, 86400, https_fx_text("expires_in"));
    cred_put_plain(&rules_part.writer, CRED_PLAIN_TEXT, 64, https_fx_text("error"));
    return fx_template_end(&rules_part);
}

static fx_call api_call(const char *host, uint64_t go_seq) {
    fx_call call = fx_get(host, go_seq);
    call.auth = bearer_taken("access_token");
    return call;
}

static fx_call refresh_call(uint64_t go_seq) {
    fx_call call = fx_get("token.example", go_seq);
    call.method = https_fx_text("POST");
    call.path = fx_literal(&path_part, "/oauth/token");
    call.type = https_fx_text("application/x-www-form-urlencoded");
    call.body = refresh_body();
    call.capture = refresh_rules();
    return call;
}

static bool send_refresh(uint64_t go_seq, uint16_t status, const char *body) {
    fx_call call = refresh_call(go_seq);
    fx_script script = fx_ok(status, body);
    return https_fx_serve(&call, &script);
}

static bool send_api(uint64_t go_seq, uint16_t status, const char *body) {
    fx_call call = api_call("api.example", go_seq);
    fx_script script = fx_ok(status, body);
    return https_fx_serve(&call, &script);
}

static void check_clean_run(ctest_t *test) {
    CHECK(test, !seen_overflow);
    CHECK_EQ_U64(test, fx_blob_files(), 0);
    CHECK(test, fx_work_zero());
    CHECK(test, fx_index_zero());
}

static void check_api_answer(ctest_t *test, const char *expected_auth, uint16_t status) {
    CHECK(test, core_str_eq(fx_wire.authorization, https_fx_text(expected_auth)));
    CHECK(test, fx_answer_is(FIRST, 0, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->status, status);
}

static void check_refresh_ok(ctest_t *test) {
    const outcall_answered *answer = https_fx_answer(FIRST);
    CHECK(test, fx_answer_is(FIRST, 0, 1));
    CHECK_EQ_U64(test, answer->status, 200);
    CHECK_EQ_U64(test, answer->captured, 1);
    CHECK_EQ_U64(test, answer->body_bytes, 0);
    CHECK_EQ_U64(test, answer->plain_count, 2);
    CHECK_EQ_U64(test, answer->plain_state[0], 1);
    CHECK_EQ_U64(test, answer->plain_number[0], 3600);
    CHECK_EQ_U64(test, answer->plain_state[1], 0);
}

static void t_expiry_refresh_and_retry_carry_the_new_token_without_leaking(ctest_t *test) {
    const char *lines;
    CHECK(test, fx_start_with(CREDENTIALS));
    record_reset();
    fx_on_answer = &record_answer_ops;
    fx_lines_begin();
    CHECK_EQ_I64(test, secrets_take(&fx_secrets, https_fx_text("access_token"), https_fx_text("token.example"),
                                    https_fx_text(OLD_TOKEN)), 0);
    CHECK(test, send_api(1, 401, "{\"error\":\"token_expired\"}"));
    check_api_answer(test, "Bearer stale-tok-alpha-1111", 401);
    CHECK(test, send_refresh(2, 200, "{\"access_token\":\"fresh-val-bravo-2222\",\"expires_in\":3600}"));
    CHECK(test, core_str_eq(fx_wire.body, https_fx_text("grant_type=refresh_token&refresh_token=renew-key-delta-3333")));
    check_refresh_ok(test);
    CHECK(test, send_api(3, 200, "{\"result\":\"done\"}"));
    check_api_answer(test, "Bearer fresh-val-bravo-2222", 200);
    lines = fx_lines_end();
    check_clean_run(test);
    CHECK(test, token_absent(OLD_TOKEN, lines));
    CHECK(test, token_absent(NEW_TOKEN, lines));
    CHECK(test, token_absent(REFRESH_KEY, lines));
}

static void check_failed_refresh(ctest_t *test) {
    const outcall_answered *answer = https_fx_answer(FIRST);
    CHECK(test, fx_answer_is(FIRST, 0, 1));
    CHECK_EQ_U64(test, answer->status, 400);
    CHECK_EQ_U64(test, answer->captured, 0);
    CHECK_EQ_U64(test, answer->body_bytes, 0);
    CHECK_EQ_U64(test, answer->plain_count, 2);
    CHECK_EQ_U64(test, answer->plain_state[0], 0);
    CHECK_EQ_U64(test, answer->plain_state[1], 1);
    CHECK(test, core_str_eq(fx_answer_tail(FIRST), https_fx_text("invalid_grant")));
}

static void t_failed_refresh_reports_host_only_and_does_not_loop(ctest_t *test) {
    fx_call other;
    fx_script script = fx_ok(200, "{\"result\":\"done\"}");
    const char *lines;
    CHECK(test, fx_start_with(CREDENTIALS));
    record_reset();
    fx_on_answer = &record_answer_ops;
    fx_lines_begin();
    CHECK(test, send_refresh(10, 400, "{\"error\":\"invalid_grant\"}"));
    lines = fx_lines_end();
    CHECK_EQ_U64(test, fx_wire.exchanges, 1);
    check_failed_refresh(test);
    CHECK_EQ_STR(test, lines, "https: token.example: the capture rules were not met (not found); nothing captured\n");
    https_fx_turn();
    CHECK(test, https_fx_run());
    CHECK_EQ_U64(test, fx_wire.exchanges, 1);
    CHECK(test, send_api(11, 200, "{}"));
    CHECK_EQ_U64(test, fx_wire.exchanges, 1);
    CHECK(test, fx_answer_is(FIRST, 6, 0));
    other = fx_get("other.example", 12);
    other.auth = bearer_secret("OTHER_KEY");
    CHECK(test, https_fx_serve(&other, &script));
    CHECK_EQ_U64(test, fx_wire.exchanges, 2);
    check_api_answer(test, "Bearer other-sec-gamma-4444", 200);
    check_clean_run(test);
    CHECK(test, token_absent(REFRESH_KEY, lines));
    CHECK(test, token_absent(OTHER_KEY, lines));
}

static void check_echo_refused(ctest_t *test) {
    const outcall_answered *answer = https_fx_answer(FIRST);
    CHECK(test, fx_answer_is(FIRST, 5, 1));
    CHECK_EQ_U64(test, answer->status, 400);
    CHECK_EQ_U64(test, answer->captured, 0);
    CHECK_EQ_U64(test, answer->body_bytes, 0);
    CHECK_EQ_U64(test, answer->plain_count, 0);
    CHECK_EQ_U64(test, fx_books[FIRST].last.len, 104);
}

static void t_failed_refresh_keeps_prior_token_and_blocks_echoed_error(ctest_t *test) {
    const char *lines;
    CHECK(test, fx_start_with(CREDENTIALS));
    record_reset();
    fx_on_answer = &record_answer_ops;
    CHECK_EQ_I64(test, secrets_take(&fx_secrets, https_fx_text("access_token"), https_fx_text("token.example"),
                                    https_fx_text(OLD_TOKEN)), 0);
    fx_lines_begin();
    CHECK(test, send_refresh(20, 400, "{\"error\":\"bad stale-tok-alpha-1111\"}"));
    lines = fx_lines_end();
    CHECK_EQ_U64(test, fx_wire.exchanges, 1);
    check_echo_refused(test);
    CHECK_EQ_STR(test, lines, "https: token.example: answer refused (36 bytes): it shares a run with a secret held for the host\n");
    CHECK(test, core_str_eq(secrets_taken(&fx_secrets, https_fx_text("access_token"), https_fx_text("token.example")),
                            https_fx_text(OLD_TOKEN)));
    check_clean_run(test);
    CHECK(test, token_absent(OLD_TOKEN, lines));
    CHECK(test, token_absent(REFRESH_KEY, lines));
}

CTEST_SUITE("https_refresh",
            {"expiry_refresh_and_retry_carry_the_new_token_without_leaking",
             t_expiry_refresh_and_retry_carry_the_new_token_without_leaking},
            {"failed_refresh_reports_host_only_and_does_not_loop",
             t_failed_refresh_reports_host_only_and_does_not_loop},
            {"failed_refresh_keeps_prior_token_and_blocks_echoed_error",
             t_failed_refresh_keeps_prior_token_and_blocks_echoed_error})
