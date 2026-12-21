#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/root/desk_root_transport.h"

static https_outcome desk_root_transport_outcome(httpsx_rc_t status) {
    if (status == HTTPSX_OK) return HTTPS_ANSWERED;
    if (status == HTTPSX_E_UNREACHABLE) return HTTPS_UNREACHABLE;
    if (status == HTTPSX_E_TLS) return HTTPS_TLS;
    if (status == HTTPSX_E_TIMEOUT) return HTTPS_TIMEOUT;
    if (status == HTTPSX_E_TOO_LARGE) return HTTPS_TOO_LARGE;
    return HTTPS_BAD_ANSWER;
}

static void desk_root_transport_extra(const https_wire *wire, httpsx_extra_t *extra) {
    memset(extra, 0, sizeof *extra);
    extra->count = wire->header_count;
    for (uint8_t index = 0; index < wire->header_count && index < HTTPS_HEADERS && index < HTTPSX_HEADERS; index++) {
        extra->headers[index].name = wire->header_names[index];
        extra->headers[index].value = wire->header_values[index];
    }
}

static httpsx_rc_t desk_root_transport_send(desk_root_https *transport, const https_exchange *call,
                                             httpsx_response_t *response) {
    const https_wire *wire = call->wire;
    httpsx_request_t request = {wire->method, wire->host, wire->path, wire->content_type,
                                wire->authorization, wire->body};
    httpsx_extra_t extra;
    httpsx_call_t whole;
    if (wire->header_count == 0) {
        return httpsx_exchange(&transport->client, &request, call->deadline_ms, (char *)call->answer, call->capacity,
                               response);
    }
    desk_root_transport_extra(wire, &extra);
    whole = (httpsx_call_t){.request = &request, .extra = &extra, .deadline_ms = call->deadline_ms,
                            .body = (char *)call->answer, .cap = call->capacity, .response = response};
    return httpsx_exchange_headers(&transport->client, &whole);
}

https_outcome desk_root_https_exchange(void *context, const https_exchange *call, https_reply *reply) {
    desk_root_https *transport = context;
    httpsx_response_t response = {0, 0, 0};
    httpsx_rc_t status = desk_root_transport_send(transport, call, &response);
    memset(reply, 0, sizeof *reply);
    reply->exchanged = httpsx_connect_began(&transport->client) ? 1u : 0u;
    reply->status = response.status;
    reply->retry_after_s = response.retry_after_s;
    reply->body_len = response.body_len;
    return desk_root_transport_outcome(status);
}
