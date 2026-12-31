#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/https/src/https_internal.h"

static uint64_t now_ms(const https *driver) {
    return driver->config.mono.ops->now_ms(driver->config.mono.ctx);
}

static bool may_stay_unexchanged(https_outcome outcome) {
    return outcome == HTTPS_UNREACHABLE || outcome == HTTPS_TLS || outcome == HTTPS_TIMEOUT;
}

static https_outcome settle(https_call *call, https_outcome outcome, const https_reply *reply, size_t capacity) {
    call->exchanged = reply->exchanged == 0 && may_stay_unexchanged(outcome) ? 0u : 1u;
    if ((unsigned)outcome > HTTPS_BAD_ANSWER) return HTTPS_BAD_ANSWER;
    if (outcome != HTTPS_ANSWERED) return outcome;
    if (reply->status > OUTCALL_STATUS_MAX) return HTTPS_BAD_ANSWER;
    call->status = reply->status;
    call->retry_after_s = reply->retry_after_s;
    return reply->body_len > capacity ? HTTPS_TOO_LARGE : HTTPS_ANSWERED;
}

static void put_wire_headers(https_wire *wire, const https_request *request, const https_filled *filled) {
    if (request->mode != HTTPS_REQUEST_HEADERS) return;
    wire->header_count = request->header_count;
    for (uint8_t index = 0; index < request->header_count && index < HTTPS_HEADERS; index++) {
        wire->header_names[index] = https_request_header_name(request, index);
        wire->header_values[index] = filled->outputs[HTTPS_OUTPUTS + index];
    }
}

static void wire_build(https_wire *wire, const https_request *request, const https_filled *filled) {
    memset(wire, 0, sizeof *wire);
    wire->method = request->method;
    wire->host = request->host;
    wire->path = filled->outputs[HTTPS_OUT_PATH];
    wire->content_type = request->type;
    wire->authorization = filled->outputs[HTTPS_OUT_AUTH];
    wire->body = filled->outputs[HTTPS_OUT_BODY];
    put_wire_headers(wire, request, filled);
}

void https_exchange_once(https_call *call, const https_filled *filled) {
    https *driver = call->driver;
    const https_request *request = &call->request;
    https_wire wire;
    wire_build(&wire, request, filled);
    size_t capacity = https_capacity(&request->fixed);
    size_t wipe_len = capacity > filled->body_len ? capacity : filled->body_len;
    https_exchange exchange = {.wire = &wire, .deadline_ms = now_ms(driver) + https_budget_ms(request->fixed.budget_ms),
                               .answer = driver->answer, .capacity = capacity};
    https_reply reply;
    https_outcome outcome;
    const https_transport *transport = &driver->config.transport;
    memset(&reply, 0, sizeof reply);
    outcome = transport->ops->exchange(transport->context, &exchange, &reply);
    https_wipe(driver->work, sizeof driver->work);
    outcome = settle(call, outcome, &reply, capacity);
    if (outcome == HTTPS_ANSWERED) https_answer(call, reply.body_len);
    else https_push_fixed(call, core_at_most_u8(outcome, HTTPS_BAD_ANSWER));
    https_wipe(driver->answer, wipe_len);
}
