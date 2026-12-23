#include <string.h>

#include "systems/inbox/system/tests/inbox_actor_twin.h"

static actor_twin_state actor_twin;

static uint32_t actor_twin_u32_of_size(size_t value) {
    uint32_t out = 0U;
    if (value > UINT32_MAX) return 0U;
    memcpy(&out, &value, sizeof out);
    return out;
}

actor_twin_state *actor_bench_twin(void) { return &actor_twin; }

static void actor_copy_str(char *dst, size_t cap, core_str_t src) {
    size_t len = src.len < cap - 1U ? src.len : cap - 1U;
    if (len > 0U) memcpy(dst, src.ptr, len);
    dst[len] = '\0';
}
static https_outcome actor_reply_script(const https_exchange *exchange, https_reply *reply,
                                        const actor_twin_script *script) {
    size_t len = script->body != NULL ? strlen(script->body) : 0U;
    reply->status = script->status;
    reply->exchanged = script->exchanged;
    reply->retry_after_s = script->retry_after_s;
    if (len > 0U && len <= exchange->capacity) {
        memcpy(exchange->answer, script->body, len);
        reply->body_len = len;
    }
    return script->outcome;
}
static void actor_twin_record_wire(const https_wire *wire) {
    actor_copy_str(actor_twin.last_method, sizeof actor_twin.last_method, wire->method);
    actor_copy_str(actor_twin.last_host, sizeof actor_twin.last_host, wire->host);
    actor_copy_str(actor_twin.last_path, sizeof actor_twin.last_path, wire->path);
    actor_copy_str(actor_twin.last_type, sizeof actor_twin.last_type, wire->content_type);
}
static void actor_twin_record_reply(const https_wire *wire) {
    actor_copy_str(actor_twin.last_reply_method, sizeof actor_twin.last_reply_method, wire->method);
    actor_copy_str(actor_twin.last_reply_host, sizeof actor_twin.last_reply_host, wire->host);
    actor_copy_str(actor_twin.last_reply_path, sizeof actor_twin.last_reply_path, wire->path);
    actor_copy_str(actor_twin.last_reply_type, sizeof actor_twin.last_reply_type, wire->content_type);
    actor_copy_str(actor_twin.last_reply_auth, sizeof actor_twin.last_reply_auth, wire->authorization);
    actor_copy_str(actor_twin.last_reply_body, sizeof actor_twin.last_reply_body, wire->body);
    actor_twin.last_reply_body_len = actor_twin_u32_of_size(wire->body.len);
}
static https_outcome actor_twin_exchange_reviews(const https_exchange *exchange, https_reply *reply) {
    uint32_t idx;
    actor_twin_script fallback = {.outcome = HTTPS_ANSWERED, .status = 200, .exchanged = 1,
                                  .body = "{\"comment\":\"ok\"}"};
    if (strcmp(actor_twin.last_method, "GET") == 0) {
        fallback.body = actor_twin.review_poll_body != NULL ? actor_twin.review_poll_body : "{\"reviews\":[]}";
        actor_twin.review_poll_calls += 1U;
        return actor_reply_script(exchange, reply, &fallback);
    }
    actor_twin_record_reply(exchange->wire);
    idx = actor_twin.reply_calls;
    actor_twin.reply_calls += 1U;
    if (idx < actor_twin.reply_script_count) return actor_reply_script(exchange, reply, &actor_twin.reply_scripts[idx]);
    return actor_reply_script(exchange, reply, &fallback);
}
static https_outcome actor_twin_exchange_page(const https_exchange *exchange, https_reply *reply) {
    uint32_t idx;
    actor_twin_script fallback = {.outcome = HTTPS_ANSWERED, .status = 200, .exchanged = 1,
                                  .body = "{\"id\":\"page_reply_7001\","
                                          "\"recipient_id\":\"r_fake_7001\","
                                          "\"message_id\":\"m_page_reply_7001\"}"};
    actor_twin_record_reply(exchange->wire);
    idx = actor_twin.reply_calls;
    actor_twin.reply_calls += 1U;
    if (idx < actor_twin.reply_script_count) return actor_reply_script(exchange, reply, &actor_twin.reply_scripts[idx]);
    return actor_reply_script(exchange, reply, &fallback);
}

static https_outcome actor_twin_exchange_telegram(const https_exchange *exchange, https_reply *reply) {
    uint32_t idx = actor_twin.send_calls;
    actor_twin_script fallback = {.outcome = HTTPS_ANSWERED, .status = 200, .exchanged = 1,
                                  .body = "{\"ok\":true,\"result\":{\"message_id\":7001}}"};
    actor_twin.send_calls += 1U;
    actor_copy_str(actor_twin.last_body, sizeof actor_twin.last_body, exchange->wire->body);
    actor_twin.last_body_len = actor_twin_u32_of_size(exchange->wire->body.len);
    if (idx < actor_twin.send_script_count) return actor_reply_script(exchange, reply, &actor_twin.send_scripts[idx]);
    return actor_reply_script(exchange, reply, &fallback);
}
static https_outcome actor_twin_exchange_token(const https_exchange *exchange, https_reply *reply) {
    static const char *const keys[] = {"{\"access_token\":\"FAKE_REVIEWS_ACCESS_TOKEN_101\",\"expires_in\":3599}",
                                       "{\"access_token\":\"FAKE_REVIEWS_ACCESS_TOKEN_102\",\"expires_in\":3599}"};
    actor_twin_script answer = {.outcome = HTTPS_ANSWERED, .status = 200, .exchanged = 1};
    answer.body = keys[actor_twin.token_calls % 2U];
    actor_twin.token_calls += 1U;
    actor_copy_str(actor_twin.last_token_body, sizeof actor_twin.last_token_body, exchange->wire->body);
    if (actor_twin.token_refusal == 0U) return actor_reply_script(exchange, reply, &answer);
    answer.status = 400;
    answer.body = "{\"error\":\"invalid_grant\"}";
    return actor_reply_script(exchange, reply, &answer);
}
https_outcome actor_bench_exchange(void *context, const https_exchange *exchange, https_reply *reply) {
    actor_twin_script fallback = {.outcome = HTTPS_ANSWERED, .status = 200, .exchanged = 1,
                                  .body = "{\"ok\":true,\"result\":[]}"};
    (void)context;
    actor_twin_record_wire(exchange->wire);
    if (strstr(actor_twin.last_path, "getUpdates") != NULL) {
        fallback.body = actor_twin.poll_body != NULL ? actor_twin.poll_body : fallback.body;
        actor_twin.poll_calls += 1U;
        return actor_reply_script(exchange, reply, &fallback);
    }
    if (strcmp(actor_twin.last_host, "oauth2.googleapis.com") == 0) return actor_twin_exchange_token(exchange, reply);
    if (strcmp(actor_twin.last_host, "mybusiness.googleapis.com") == 0) {
        return actor_twin_exchange_reviews(exchange, reply);
    }
    if (strcmp(actor_twin.last_host, "graph.facebook.com") == 0) {
        return actor_twin_exchange_page(exchange, reply);
    }
    return actor_twin_exchange_telegram(exchange, reply);

}
