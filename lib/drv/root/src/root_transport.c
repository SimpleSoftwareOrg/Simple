#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/src/root_production.h"

static const char USER_AGENT[] = "simple-club/0.2";

_Static_assert((int)ROOT_SPENT_LOOKUP == (int)HTTPSX_PHASE_LOOKUP && (int)ROOT_SPENT_CONNECT == (int)HTTPSX_PHASE_CONNECT &&
                   (int)ROOT_SPENT_HANDSHAKE == (int)HTTPSX_PHASE_HANDSHAKE &&
                   (int)ROOT_SPENT_ANSWER == (int)HTTPSX_PHASE_ANSWER && (int)ROOT_SPENT_PARTS == (int)HTTPSX_PHASES,
               "the parts of an exchange are the phases of httpsx");

static https_outcome outcome_of(httpsx_rc_t result) {
    switch (result) {
    case HTTPSX_OK: return HTTPS_ANSWERED;
    case HTTPSX_E_UNREACHABLE: return HTTPS_UNREACHABLE;
    case HTTPSX_E_TLS: return HTTPS_TLS;
    case HTTPSX_E_TIMEOUT: return HTTPS_TIMEOUT;
    case HTTPSX_E_TOO_LARGE: return HTTPS_TOO_LARGE;
    case HTTPSX_E_BAD_ANSWER: return HTTPS_BAD_ANSWER;
    case HTTPSX_E_REQUEST: return HTTPS_BAD_ANSWER;
    }
    return HTTPS_BAD_ANSWER;
}

static void extra_of(const https_wire *wire, httpsx_extra_t *extra) {
    memset(extra, 0, sizeof *extra);
    extra->count = wire->header_count;
    for (uint8_t index = 0; index < wire->header_count && index < HTTPS_HEADERS && index < HTTPSX_HEADERS; index++) {
        extra->headers[index].name = wire->header_names[index];
        extra->headers[index].value = wire->header_values[index];
    }
}

static httpsx_rc_t send_request(root_httpsx *transport, const https_exchange *call, httpsx_response_t *response) {
    const https_wire *wire = call->wire;
    httpsx_request_t request = {wire->method, wire->host, wire->path, wire->content_type, wire->authorization,
                                wire->body};
    httpsx_extra_t extra;
    httpsx_call_t whole;
    if (wire->header_count == 0) {
        return httpsx_exchange(&transport->client, &request, call->deadline_ms, (char *)call->answer, call->capacity,
                               response);
    }
    extra_of(wire, &extra);
    whole = (httpsx_call_t){.request = &request, .extra = &extra, .deadline_ms = call->deadline_ms,
                            .body = (char *)call->answer, .cap = call->capacity, .response = response};
    return httpsx_exchange_headers(&transport->client, &whole);
}

static void tell_spent(root_httpsx *transport, root_spent *spent) {
    httpsx_spent_t took = httpsx_spent(&transport->client);
    if (spent == NULL) return;
    for (uint8_t part = 0; part < ROOT_SPENT_PARTS; part++) spent->millis[part] = took.millis[part];
}

static https_outcome exchange(void *context, const root_asked *asked) {
    root_httpsx *transport = context;
    const https_exchange *call = asked->exchange;
    https_reply *reply = asked->reply;
    httpsx_response_t response = {0, 0, 0};
    httpsx_rc_t result = send_request(transport, call, &response);
    memset(reply, 0, sizeof *reply);
    reply->exchanged = httpsx_connect_began(&transport->client) ? 1u : 0u;
    reply->status = response.status;
    reply->retry_after_s = response.retry_after_s;
    reply->body_len = response.body_len;
    tell_spent(transport, asked->spent);
    return outcome_of(result);
}

static void configure(root_httpsx *transport, httpsx_config_t *config) {
    memset(config, 0, sizeof *config);
    config->net = transport->net;
    config->net_ctx = transport;
    config->user_agent = (core_str_t){USER_AGENT, sizeof USER_AGENT - 1u};
    config->heap = transport->heap;
    config->heap_size = sizeof transport->heap;
    config->out = transport->outgoing;
    config->out_cap = sizeof transport->outgoing;
    config->in = transport->incoming;
    config->in_cap = sizeof transport->incoming;
}

bool root_httpsx_init(root_httpsx *transport, const pnet_sys_t *net, ports_clock_t clock, ports_wall_t wall) {
    httpsx_config_t config;
    if (transport == NULL || net == NULL) return false;
    transport->net = net;
    configure(transport, &config);
    config.clock = clock;
    config.wall = wall;
    return httpsx_init(&transport->client, &config);
}

root_exchanger root_httpsx_transport(root_httpsx *transport) {
    return (root_exchanger){.context = transport, .exchange = exchange};
}
