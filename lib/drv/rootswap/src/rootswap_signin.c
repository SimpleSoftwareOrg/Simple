#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootserve/rootserve.h"
#include "lib/drv/rootswap/src/rootswap_internal.h"
#include "lib/fmt/cred/cred.h"

static const char NO_ANSWER[] = "the sign-in service gives no good answer; the exchange waits for it";

static core_str_t issuer_of(void *context, core_str_t key) {
    (void)key;
    return *(const core_str_t *)context;
}

static bool request_of(rootswap *swap, keyset_request_t *request) {
    rootswap_signin *signin = &swap->signin;
    core_str_t issuer = swap->other.memory->access.edge.issuer;
    const keyset_config_t config = {.ctx = &issuer, .get = issuer_of};
    const keyset_wanted_t wanted = {.operation = KEYSET_OP_FETCH};
    core_buf_t room;
    return core_buf_init(&room, signin->host, sizeof signin->host) && keyset_build(&config, &wanted, &room, request);
}

static bool path_written(rootswap_signin *signin, core_str_t path) {
    core_buf_t room;
    cred_writer writer = {.out = &room};
    if (!core_buf_init(&room, signin->path, sizeof signin->path)) return false;
    cred_put_literal(&writer, path);
    signin->path_written = core_buf_str(&room);
    return !core_buf_overflow(&room);
}

__attribute__((noinline)) static bool is_good(rootswap_signin *signin) {
    const keyset_wanted_t wanted = {.operation = KEYSET_OP_FETCH};
    const keyset_answer_t answer = {.wanted = &wanted, .body = {(const char *)signin->answer, signin->reply.body_len}, .http_status = signin->reply.status};
    uint8_t told[KEYSET_DONE_ARG_BYTES];
    core_arena_t arena;
    if (signin->reply.body_len > sizeof signin->answer) return false;
    if (!core_arena_init(&arena, signin->room, sizeof signin->room)) return false;
    return keyset_parse(&signin->session, &answer, &arena, told) == KEYSET_NET_OK;
}

__attribute__((noinline)) static bool is_asked(rootswap *swap) {
    rootswap_signin *signin = &swap->signin;
    keyset_request_t request;
    const uint64_t until_ms = rootswap_now(swap) + ROOTSWAP_SIGNIN_MS;
    if (!request_of(swap, &request) || !path_written(signin, request.path)) return false;
    signin->wire = (https_wire){.method = request.method, .host = request.host, .path = request.path};
    const https_exchange exchange = {.wire = &signin->wire, .deadline_ms = until_ms, .answer = signin->answer, .capacity = sizeof signin->answer};
    const root_asked asked = {.exchange = &exchange, .reply = &signin->reply};
    memset(&signin->reply, 0, sizeof signin->reply);
    return signin->real.exchange(signin->real.context, &asked) == HTTPS_ANSWERED && is_good(signin);
}

static bool asks_at_all(const root_job *job) {
    const root_memory *memory = job->memory;
    return memory->access.pace_selector != NULL && memory->access.edge.issuer.len > 0 && memory->wiring.call_count > 0;
}

static void ask(rootswap *swap) {
    rootswap_signin *signin = &swap->signin;
    signin->is_held = is_asked(swap);
    signin->answered_ms = rootswap_now(swap);
    signin->next_ms = 0;
    if (signin->is_held) {
        signin->asks_in_vain = 0;
        return;
    }
    signin->asks_in_vain++;
    signin->next_ms = signin->answered_ms + (signin->asks_in_vain == 1 ? ROOTSWAP_SIGNIN_SECOND_MS : ROOTSWAP_SIGNIN_THIRD_MS);
    if (signin->asks_in_vain == 1) rootswap_say(swap, NO_ANSWER);
}

bool rootswap_signin_answers(rootswap *swap) {
    const rootswap_signin *signin = &swap->signin;
    const uint64_t now = rootswap_now(swap);
    if (!asks_at_all(&swap->other)) return true;
    if (signin->is_held && now - signin->answered_ms < ROOTSWAP_SIGNIN_FRESH_MS) return true;
    if (now >= signin->next_ms && signin->asks_in_vain < ROOTSWAP_SIGNIN_ASKS) ask(swap);
    return false;
}

static bool is_the_same(const https_wire *left, const https_wire *right) {
    if (!core_str_eq(left->method, right->method) || !core_str_eq(left->host, right->host)) return false;
    return left->body.len + left->authorization.len + left->content_type.len + left->header_count == 0;
}

static bool is_kept_for(const rootswap *swap, const https_wire *wire, core_str_t path) {
    const rootswap_signin *signin = &swap->signin;
    if (!signin->is_held || !signin->is_due || rootswap_now(swap) - signin->answered_ms >= ROOTSWAP_SIGNIN_KEPT_MS) return false;
    return is_the_same(wire, &signin->wire) && core_str_eq(wire->path, path);
}

bool rootswap_signin_at_hand(const void *context, const https_wire *wire) {
    const rootswap *swap = context;
    return is_kept_for(swap, wire, swap->signin.path_written);
}

bool rootswap_signin_misses(rootswap *swap) {
    const signin_store *keys;
    if (!asks_at_all(&swap->running)) return false;
    keys = root_keys_of(swap->running.memory);
    return keys == NULL || keys->store.n_keys == 0 || keys->age_known != 1;
}

https_outcome rootswap_signin_exchange(void *context, const root_asked *asked) {
    rootswap *swap = context;
    rootswap_signin *signin = &swap->signin;
    const https_exchange *exchange = asked->exchange;
    if (!is_kept_for(swap, exchange->wire, signin->wire.path) || exchange->capacity < signin->reply.body_len) {
        return signin->real.exchange(signin->real.context, asked);
    }
    memcpy(exchange->answer, signin->answer, signin->reply.body_len);
    *asked->reply = signin->reply;
    return HTTPS_ANSWERED;
}
