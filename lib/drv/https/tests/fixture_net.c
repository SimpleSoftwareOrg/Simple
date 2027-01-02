#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/tests/fixture.h"
#include "lib/sim/testfit/testfit.h"

fx_script fx_next;
fx_seen fx_wire;

typedef struct wire_copy {
    char method[OUTCALL_METHOD_MAX];
    char host[OUTCALL_HOST_MAX];
    char path[2 * CRED_PATH_MAX];
    char type[FX_WIRE_BYTES];
    char authorization[2 * CRED_AUTHORIZATION_MAX];
    char body[HTTPS_BLOB_BODY_MAX];
    char header_names[HTTPS_HEADERS][OUTCALL_HEADER_NAME_MAX];
    char header_values[HTTPS_HEADERS][OUTCALL_HEADER_VALUE_MAX];
} wire_copy;

static wire_copy copied;
static https_transport chosen;

static core_str_t keep(char *into, size_t room, core_str_t text) {
    size_t len = text.len < room ? text.len : room;
    if (text.ptr != NULL && len > 0) memcpy(into, text.ptr, len);
    return (core_str_t){.ptr = into, .len = len};
}

static void see(const https_exchange *exchange) {
    const https_wire *wire = exchange->wire;
    fx_wire.exchanges++;
    fx_wire.deadline_ms = exchange->deadline_ms;
    fx_wire.started_ms = simclock_port(&https_fx_clock).ops->now_ms(&https_fx_clock);
    fx_wire.capacity = exchange->capacity;
    fx_wire.index_keys = fx_driver.index.mixed + fx_driver.index.digits;
    fx_wire.index_state = fx_driver.index.state;
    fx_wire.method = keep(copied.method, sizeof copied.method, wire->method);
    fx_wire.host = keep(copied.host, sizeof copied.host, wire->host);
    fx_wire.path = keep(copied.path, sizeof copied.path, wire->path);
    fx_wire.type = keep(copied.type, sizeof copied.type, wire->content_type);
    fx_wire.authorization = keep(copied.authorization, sizeof copied.authorization, wire->authorization);
    fx_wire.body = keep(copied.body, sizeof copied.body, wire->body);
    fx_wire.header_count = wire->header_count <= HTTPS_HEADERS ? wire->header_count : HTTPS_HEADERS;
    for (uint8_t index = 0; index < fx_wire.header_count; index++) {
        fx_wire.header_names[index] = keep(copied.header_names[index], sizeof copied.header_names[index], wire->header_names[index]);
        fx_wire.header_values[index] = keep(copied.header_values[index], sizeof copied.header_values[index], wire->header_values[index]);
    }
}

static https_outcome scripted(void *context, const https_exchange *exchange, https_reply *reply) {
    const fx_script *script = context;
    size_t len = script->body_len < exchange->capacity ? script->body_len : exchange->capacity;
    see(exchange);
    simclock_advance(&https_fx_clock, script->advance_ms);
    if (script->body != NULL && len > 0) memcpy(exchange->answer, script->body, len);
    reply->status = script->status;
    reply->exchanged = script->exchanged;
    reply->retry_after_s = script->retry_after_s;
    reply->body_len = script->claimed_len > 0 ? script->claimed_len : len;
    return script->outcome;
}

void fx_transport_set(https_transport transport) {
    chosen = transport;
}

static const https_transport_ops fx_transport_ops = {.exchange = scripted};

https_transport https_fx_transport(void) {
    if (chosen.ops != NULL && chosen.ops->exchange != NULL) return chosen;
    return (https_transport){.context = &fx_next, .ops = &fx_transport_ops};
}

core_str_t https_fx_text(const char *text) {
    return core_str_from_cstr(text);
}

fx_script fx_bytes(uint16_t status, const unsigned char *body, size_t len) {
    fx_script script;
    memset(&script, 0, sizeof script);
    script.outcome = HTTPS_ANSWERED;
    script.status = status;
    script.exchanged = 1;
    script.body = body;
    script.body_len = len;
    return script;
}

fx_script fx_ok(uint16_t status, const char *body) {
    return fx_bytes(status, (const unsigned char *)body, strlen(body));
}

static uint32_t put_part(unsigned char *into, uint32_t offset, core_str_t part) {
    if (part.len > 0) memcpy(into + offset, part.ptr, part.len);
    return offset + testfit_u32(part.len);
}

uint32_t https_fx_request(const fx_call *call, unsigned char *into) {
    outcall_request fixed = {.go_seq = call->go_seq, .budget_ms = call->budget_ms, .answer_max = call->answer_max,
                             .to_blob = call->to_blob, .starts = https_fx_starts()};
    uint32_t offset = OUTCALL_REQUEST_BYTES;
    fixed.method_bytes = testfit_u16(call->method.len);
    fixed.host_bytes = testfit_u16(call->host.len);
    fixed.path_bytes = testfit_u16(call->path.len);
    fixed.type_bytes = testfit_u16(call->type.len);
    fixed.auth_bytes = testfit_u16(call->auth.len);
    fixed.capture_bytes = testfit_u16(call->capture.len);
    fixed.body_bytes = testfit_u32(call->body.len);
    memcpy(into, &fixed, sizeof fixed);
    offset = put_part(into, offset, call->method);
    offset = put_part(into, offset, call->host);
    offset = put_part(into, offset, call->path);
    offset = put_part(into, offset, call->type);
    offset = put_part(into, offset, call->auth);
    offset = put_part(into, offset, call->capture);
    return put_part(into, offset, call->body);
}

bool fx_take(uint16_t kind, const fx_call *call, bool again) {
    static unsigned char payload[FX_PAYLOAD_BYTES];
    uint32_t len = https_fx_request(call, payload);
    return fx_take_bytes(kind, payload, len, again);
}

fx_call fx_get(const char *host, uint64_t go_seq) {
    static fx_template path;
    fx_call call;
    memset(&call, 0, sizeof call);
    call.go_seq = go_seq;
    call.method = https_fx_text("GET");
    call.host = https_fx_text(host);
    call.path = fx_literal(&path, "/v1/items");
    return call;
}

bool https_fx_serve(const fx_call *call, const fx_script *script) {
    fx_next = *script;
    if (!fx_take(FIRST_REQUEST, call, false)) return false;
    while (fx_driver.gap_turns > 0 && !fx_driver.indoors && !drv_inlet_holding(&fx_driver.inlet)) https_fx_turn();
    https_fx_turn();
    return https_fx_run();
}
