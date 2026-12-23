#include <string.h>

#include "systems/inbox/sources/reviews_shared/reviews_shared_token.h"

typedef struct token_part {
    core_buf_t room;
    cred_writer writer;
} token_part;

bool reviews_shared_put_target(cred_writer *writer, reviews_shared_target target) {
    if (!reviews_shared_number_ok(target.account) || !reviews_shared_number_ok(target.location)) return false;
    cred_put_literal(writer, core_str_from_cstr("/v4/accounts/"));
    cred_put_literal(writer, target.account);
    cred_put_literal(writer, core_str_from_cstr("/locations/"));
    cred_put_literal(writer, target.location);
    return true;
}

static uint16_t token_put_text(reviews_shared_token *token, const char *text) {
    size_t len = strlen(text);
    uint16_t bytes = 0U;
    memcpy(token->tail + token->tail_bytes, text, len);
    memcpy(&bytes, &len, sizeof bytes);
    token->tail_bytes += bytes;
    return bytes;
}

static bool token_open_part(reviews_shared_token *token, token_part *part) {
    memset(part, 0, sizeof *part);
    part->writer.out = &part->room;
    return core_buf_init(&part->room, token->tail + token->tail_bytes, sizeof token->tail - token->tail_bytes);
}

static uint16_t token_close_part(reviews_shared_token *token, const token_part *part) {
    size_t len = core_buf_len(&part->room);
    uint16_t bytes = 0U;
    if (core_buf_overflow(&part->room) || part->writer.depth != 0U) return 0U;
    memcpy(&bytes, &len, sizeof bytes);
    token->tail_bytes += bytes;
    return bytes;
}

static uint16_t token_put_path(reviews_shared_token *token) {
    token_part part;
    if (!token_open_part(token, &part)) return 0U;
    cred_put_literal(&part.writer, core_str_from_cstr("/token"));
    return token_close_part(token, &part);
}

static uint16_t token_put_capture(reviews_shared_token *token) {
    token_part part;
    if (!token_open_part(token, &part)) return 0U;
    cred_put_name(&part.writer, CRED_TAKEN, core_str_from_cstr("access_token"));
    cred_put_plain(&part.writer, CRED_PLAIN_NUMBER, REVIEWS_SHARED_TOKEN_LIFE_MAX_S,
                   core_str_from_cstr("expires_in"));
    cred_put_plain(&part.writer, CRED_PLAIN_TEXT, REVIEWS_SHARED_TOKEN_ERROR_MAX, core_str_from_cstr("error"));
    return token_close_part(token, &part);
}

static void token_put_secret(cred_writer *writer, const char *field, const char *name) {
    cred_put_literal(writer, core_str_from_cstr(field));
    cred_open(writer, CRED_PERCENT, 0);
    cred_put_name(writer, CRED_SECRET, core_str_from_cstr(name));
    cred_close(writer);
}

static uint16_t token_put_body(reviews_shared_token *token) {
    token_part part;
    if (!token_open_part(token, &part)) return 0U;
    token_put_secret(&part.writer, "grant_type=refresh_token&client_id=", "GBP_CLIENT_ID");
    token_put_secret(&part.writer, "&client_secret=", "GBP_CLIENT_SECRET");
    token_put_secret(&part.writer, "&refresh_token=", "GBP_REFRESH_TOKEN");
    return token_close_part(token, &part);
}

bool reviews_shared_token_build(const outcall_go *going, uint64_t go_seq, reviews_shared_token *token) {
    outcall_request *fixed = &token->fixed;
    memset(token, 0, sizeof *token);
    fixed->starts = going->starts;
    fixed->go_seq = go_seq;
    fixed->start_by_us = going->start_by_us;
    fixed->deadline_us = going->deadline_us;
    fixed->budget_ms = going->budget_ms <= OUTCALL_BUDGET_MAX_MS ? going->budget_ms : OUTCALL_BUDGET_MAX_MS;
    fixed->answer_max = OUTCALL_ANSWER_MAX;
    fixed->method_bytes = token_put_text(token, "POST");
    fixed->host_bytes = token_put_text(token, "oauth2.googleapis.com");
    fixed->path_bytes = token_put_path(token);
    fixed->type_bytes = token_put_text(token, "application/x-www-form-urlencoded");
    fixed->capture_bytes = token_put_capture(token);
    fixed->body_bytes = token_put_body(token);
    return fixed->path_bytes > 0U && fixed->capture_bytes > 0U && fixed->body_bytes > 0U;
}
