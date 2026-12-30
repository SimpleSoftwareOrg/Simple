#include <string.h>

#include "lib/io/cabundle/cacert.h"
#include "lib/io/httpsx/src/internal.h"

enum { VENDORED_BUNDLE_MAX = 229377 };

static const uint32_t k_magic = 0x68747378u;
static void *(*const volatile wipe_with)(void *, int, size_t) = memset;

_Static_assert(sizeof(httpsx_obj_t) <= sizeof(httpsx_t), "httpsx_obj_t fits HTTPSX_STATE_BYTES");
_Static_assert(HTTPSX_HEAP_BYTES >= TLS_STREAM_HEAP_BYTES(VENDORED_BUNDLE_MAX), "the arena holds the bundle");

static httpsx_obj_t *obj_of(httpsx_t *x)
{
    httpsx_obj_t *o = (httpsx_obj_t *) x;
    return x != NULL && o->magic == k_magic ? o : NULL;
}

static core_str_t trusted(core_str_t ca_pem)
{
    core_str_t vendored = {(const char *) cabundle_cacert, cabundle_cacert_len + 1u};
    return ca_pem.len == 0u ? vendored : ca_pem;
}

static bool net_complete(const pnet_sys_t *n)
{
    return n != NULL && n->resolve != NULL && n->socket != NULL && n->connect != NULL && n->so_error != NULL &&
           n->poll != NULL && n->send != NULL && n->recv != NULL && n->close != NULL && n->now_ms != NULL;
}

static bool ports_complete(const httpsx_config_t *c)
{
    return c->clock.ops != NULL && c->clock.ops->now_ms != NULL && c->wall.ops != NULL &&
           c->wall.ops->now_utc != NULL;
}

static bool user_agent_ok(core_str_t ua)
{
    return ua.ptr != NULL && ua.len >= 1u && ua.len <= HTTPSX_PRODUCT_MAX && httpsx_field_ok(ua);
}

static bool storage_ok(const httpsx_config_t *c, core_str_t ca)
{
    return c->heap != NULL && c->heap_size >= TLS_STREAM_HEAP_BYTES(ca.len) && c->out != NULL &&
           c->out_cap >= 1u && c->in != NULL && c->in_cap >= HTTPSX_IN_MIN;
}

static bool config_ok(const httpsx_config_t *c, core_str_t ca)
{
    return net_complete(c->net) && ports_complete(c) && ca.ptr != NULL && ca.ptr[ca.len - 1u] == '\0' &&
           user_agent_ok(c->user_agent) && storage_ok(c, ca);
}

bool httpsx_init(httpsx_t *x, const httpsx_config_t *cfg)
{
    httpsx_obj_t *o = (httpsx_obj_t *) x;
    if (x == NULL) {
        return false;
    }
    memset(x, 0, sizeof *x);
    if (cfg == NULL || !config_ok(cfg, trusted(cfg->ca_pem))) {
        return false;
    }
    o->cfg = *cfg;
    o->cfg.ca_pem = trusted(cfg->ca_pem);
    o->magic = k_magic;
    return true;
}

static uint64_t wall_seconds(void *ctx)
{
    const httpsx_obj_t *o = ctx;
    ports_wall_time_t t = {0, 0};
    if (o->cfg.wall.ops->now_utc(o->cfg.wall.ctx, &t) != PORTS_WALL_OK || t.sec <= 0) {
        return 0;
    }
    return (uint64_t) t.sec;
}

static bool tls_begin(httpsx_obj_t *o)
{
    tls_stream_config_t c;
    c.transport = tls_stream_pnet_transport(&o->pnet);
    c.clock = o->cfg.clock;
    c.wall.unix_seconds = wall_seconds;
    c.wall.ctx = o;
    c.ca_pem = o->cfg.ca_pem;
    c.heap = o->cfg.heap;
    c.heap_size = o->cfg.heap_size;
    return httpsx_net_begin(o) && tls_stream_init(&o->tls, &c);
}

bool httpsx_late(const httpsx_obj_t *o)
{
    return o->cfg.clock.ops->now_ms(o->cfg.clock.ctx) >= o->deadline_ms;
}

static httpsx_rc_t write_failure(const httpsx_obj_t *o, ports_stream_err_t e)
{
    if (e == PORTS_STREAM_E_NET && httpsx_late(o)) {
        return HTTPSX_E_TIMEOUT;
    }
    switch (e) {
    case PORTS_STREAM_E_TIMEOUT:
        return HTTPSX_E_TIMEOUT;
    case PORTS_STREAM_E_TLS:
        return HTTPSX_E_TLS;
    default:
        return HTTPSX_E_UNREACHABLE;
    }
}

static httpsx_rc_t converse(httpsx_obj_t *o, ports_stream_t port, core_str_t head, core_str_t body)
{
    ports_stream_err_t e = port.ops->write(port.ctx, head.ptr, head.len);
    if (e == PORTS_STREAM_OK) {
        e = port.ops->write(port.ctx, body.ptr, body.len);
    }
    return e == PORTS_STREAM_OK ? httpsx_answer_read(o, port) : write_failure(o, e);
}

static httpsx_rc_t run(httpsx_obj_t *o, const httpsx_request_t *rq, const httpsx_extra_t *extra)
{
    core_buf_t out;
    ports_stream_t port;
    httpsx_rc_t rc;
    if (!core_buf_init(&out, o->cfg.out, o->cfg.out_cap) || !httpsx_head_write(&out, rq, extra, o->cfg.user_agent)) {
        return HTTPSX_E_REQUEST;
    }
    if (!tls_begin(o)) {
        return HTTPSX_E_UNREACHABLE;
    }
    port = tls_stream_port(&o->tls);
    rc = httpsx_open(o, port, rq->host);
    httpsx_phase_enter(o, HTTPSX_PHASE_ANSWER);
    if (rc == HTTPSX_OK) {
        rc = converse(o, port, core_buf_str(&out), rq->body);
        (void) port.ops->close(port.ctx);
    }
    return rc;
}

static void wipe(httpsx_obj_t *o)
{
    tls_stream_deinit(&o->tls);
    (void) wipe_with(o->cfg.out, 0, o->cfg.out_cap);
    (void) wipe_with(o->cfg.in, 0, o->cfg.in_cap);
    (void) wipe_with(o->cfg.heap, 0, o->cfg.heap_size);
    memset(&o->parser, 0, sizeof o->parser);
}

static void clear_outputs(httpsx_obj_t *obj, httpsx_response_t *response)
{
    if (response != NULL) {
        response->status = 0;
        response->body_len = 0;
        response->retry_after_s = 0;
    }
    if (obj != NULL) {
        obj->connect_began = false;
        httpsx_phase_begin(obj);
    }
}

static bool call_ok(const httpsx_call_t *call)
{
    return call != NULL && call->request != NULL && call->response != NULL && (call->body != NULL || call->cap == 0u) &&
           call->deadline_ms != PORTS_NO_DEADLINE && httpsx_request_ok(call->request, call->extra);
}

static void copy_response(const httpsx_obj_t *obj, httpsx_response_t *response)
{
    response->status = obj->status;
    response->body_len = obj->body_len;
    response->retry_after_s = httpsx_retry_after_s(obj);
}

httpsx_rc_t httpsx_exchange_headers(httpsx_t *x, const httpsx_call_t *call)
{
    httpsx_obj_t *obj = obj_of(x);
    httpsx_rc_t rc;
    clear_outputs(obj, call != NULL ? call->response : NULL);
    if (obj == NULL || !call_ok(call)) return HTTPSX_E_REQUEST;
    obj->deadline_ms = call->deadline_ms;
    if (httpsx_late(obj)) return HTTPSX_E_TIMEOUT;
    obj->body = call->body;
    obj->cap = call->cap;
    rc = run(obj, call->request, call->extra);
    httpsx_phase_enter(obj, HTTPSX_PHASE_ANSWER);
    wipe(obj);
    if (rc == HTTPSX_OK) copy_response(obj, call->response);
    return rc;
}

httpsx_rc_t httpsx_exchange(httpsx_t *x, const httpsx_request_t *rq, uint64_t deadline_ms, char *body, size_t cap,
                            httpsx_response_t *rs)
{
    httpsx_call_t call = {.request = rq, .extra = NULL, .deadline_ms = deadline_ms, .body = body, .cap = cap,
                          .response = rs};
    return httpsx_exchange_headers(x, &call);
}

httpsx_spent_t httpsx_spent(httpsx_t *client)
{
    static const httpsx_spent_t nothing;
    const httpsx_obj_t *obj = obj_of(client);
    return obj != NULL ? obj->spent : nothing;
}

bool httpsx_connect_began(httpsx_t *client)
{
    const httpsx_obj_t *obj = obj_of(client);
    return obj != NULL && obj->connect_began;
}
