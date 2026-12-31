/* tls_stream/src/tls_stream.c: a ports_stream_t over mbedTLS (client only). See tls_stream/tls_stream.h for the
 * contract; the trust rules live here: VERIFY_REQUIRED, the host name checked, certificate time from the injected
 * wall clock, and a transport end of file without close_notify is an error, never an end of stream. */
#include <stddef.h>
#include <string.h>

#include "mbedtls/platform.h"
#include "mbedtls/platform_time.h"
#include "mbedtls/psa_util.h"
#include "psa/crypto.h"

#include "lib/io/tls_stream/src/internal.h"

enum { HOST_MAX = 255 };

_Static_assert(sizeof(tls_obj_t) <= sizeof(tls_stream_t), "the object must fit in tls_stream_t");

static tls_obj_t *room_of(tls_stream_t *s)
{
    void *room = s->opaque.bytes;
    return room;
}

static tls_obj_t *obj_of(tls_stream_t *s)
{
    tls_obj_t *o = s == NULL ? NULL : room_of(s);
    return o != NULL && o->magic == TLS_OBJ_MAGIC ? o : NULL;
}

static const tls_obj_t *cobj_of(const tls_stream_t *s)
{
    const void *room = s == NULL ? NULL : s->opaque.bytes;
    const tls_obj_t *o = room;
    return o != NULL && o->magic == TLS_OBJ_MAGIC ? o : NULL;
}

/* ---- certificate time: the injected wall clock, installed as mbedTLS's time function ---- */

static const uint64_t wall_last_second = UINT64_C(253402300799); /* 9999-12-31T23:59:59Z; later is treated as unknown (0) */

static mbedtls_time_t wall_now(mbedtls_time_t *out)
{
    const tls_obj_t *o = tls_active();
    uint64_t secs = 0;
    mbedtls_time_t v;
    if (o != NULL) {
        secs = o->cfg.wall.unix_seconds(o->cfg.wall.ctx);
    }
    if (secs > wall_last_second) {
        secs = 0;
    }
    v = (mbedtls_time_t) secs;
    if (out != NULL) {
        *out = v;
    }
    return v;
}

/* ---- error mapping ---- */

static ports_stream_err_t map_error(const tls_obj_t *o, int ret)
{
    if (o->cause != PORTS_STREAM_OK) {
        return o->cause;
    }
    if (o->heap.failed || o->heap.broken || ret == 0 || ret == MBEDTLS_ERR_SSL_CONN_EOF) {
        return PORTS_STREAM_E_NET;
    }
    return PORTS_STREAM_E_TLS;
}

/* ---- connect ---- */

static void teardown(tls_obj_t *o)
{
    if (o->tconn) {
        o->cfg.transport.ops->close(o->cfg.transport.ctx);
        o->tconn = false;
    }
    mbedtls_ssl_free(&o->ssl);
    mbedtls_ssl_config_free(&o->conf);
    mbedtls_x509_crt_free(&o->ca);
    mbedtls_psa_crypto_free();
    o->open = false;
    tls_release(o);
}

static ports_stream_err_t load_ca(tls_obj_t *o)
{
    /* the result is not needed: it is 0 only when a certificate parsed, and then ca.version (1..3) is set */
    (void) mbedtls_x509_crt_parse(&o->ca, (const unsigned char *) o->cfg.ca_pem.ptr, o->cfg.ca_pem.len);
    if (o->heap.failed) {
        return PORTS_STREAM_E_NET;
    }
    /* a block that does not parse is skipped; with no usable certificate at all nothing is trusted */
    return o->ca.version == 0 ? PORTS_STREAM_E_TLS : PORTS_STREAM_OK;
}

static ports_stream_err_t configure(tls_obj_t *o, core_str_t host)
{
    char name[HOST_MAX + 1u];
    int defaults;
    memcpy(name, host.ptr, host.len);
    name[host.len] = '\0';
    defaults = mbedtls_ssl_config_defaults(&o->conf, MBEDTLS_SSL_IS_CLIENT, MBEDTLS_SSL_TRANSPORT_STREAM,
                                           MBEDTLS_SSL_PRESET_DEFAULT);
    mbedtls_ssl_conf_authmode(&o->conf, MBEDTLS_SSL_VERIFY_REQUIRED);
    mbedtls_ssl_conf_ca_chain(&o->conf, &o->ca, NULL);
    mbedtls_ssl_conf_rng(&o->conf, mbedtls_psa_get_random, MBEDTLS_PSA_RANDOM_STATE);
    if (defaults != 0 || mbedtls_ssl_setup(&o->ssl, &o->conf) != 0 || mbedtls_ssl_set_hostname(&o->ssl, name) != 0) {
        return PORTS_STREAM_E_NET;
    }
    mbedtls_ssl_set_bio(&o->ssl, o, tls_bio_send, tls_bio_recv, NULL);
    return PORTS_STREAM_OK;
}

static ports_stream_err_t prepare(tls_obj_t *o, core_str_t host)
{
    ports_stream_err_t e;
    mbedtls_ssl_init(&o->ssl);
    mbedtls_ssl_config_init(&o->conf);
    mbedtls_x509_crt_init(&o->ca);
    if (mbedtls_platform_set_time(wall_now) != 0 || psa_crypto_init() != PSA_SUCCESS) {
        return PORTS_STREAM_E_NET;
    }
    e = load_ca(o);
    return e != PORTS_STREAM_OK ? e : configure(o, host);
}

static ports_stream_err_t handshake(tls_obj_t *o)
{
    int ret = mbedtls_ssl_handshake(&o->ssl);
    return ret == 0 && !o->heap.broken ? PORTS_STREAM_OK : map_error(o, ret);
}

static ports_stream_err_t establish(tls_obj_t *o, core_str_t host, uint16_t port)
{
    ports_stream_err_t e = prepare(o, host);
    if (e == PORTS_STREAM_OK) {
        e = tls_transport_connect(o, host, port);
        o->tconn = e == PORTS_STREAM_OK;
    }
    return e == PORTS_STREAM_OK ? handshake(o) : e;
}

static bool host_ok(core_str_t host, uint16_t port)
{
    return host.ptr != NULL && host.len >= 1u && host.len <= HOST_MAX && port != 0u &&
           memchr(host.ptr, '\0', host.len) == NULL;
}

static void reset_connect(tls_obj_t *o, uint64_t deadline_ms)
{
    o->deadline = deadline_ms;
    o->sticky = PORTS_STREAM_OK;
    o->cause = PORTS_STREAM_OK;
    o->eof = false;
    o->heap.failed = false;
}

static ports_stream_err_t port_connect(void *ctx, core_str_t host, uint16_t port, uint64_t deadline_ms)
{
    tls_obj_t *o = obj_of(ctx);
    ports_stream_err_t e;
    if (o == NULL || !host_ok(host, port)) {
        return PORTS_STREAM_E_ARG;
    }
    if (o->open || !tls_claim(o)) {
        return PORTS_STREAM_E_NET;
    }
    reset_connect(o, deadline_ms);
    e = tls_deadline_passed(o) ? PORTS_STREAM_E_TIMEOUT : establish(o, host, port);
    if (e != PORTS_STREAM_OK) {
        teardown(o);
        return e;
    }
    o->open = true;
    return PORTS_STREAM_OK;
}

/* ---- read / write / close ---- */

/* The sticky error, or (and it becomes sticky) a broken arena or a deadline that has passed. */
static ports_stream_err_t io_precheck(tls_obj_t *o)
{
    if (o->sticky == PORTS_STREAM_OK && o->heap.broken) {
        o->sticky = PORTS_STREAM_E_NET;
    }
    if (o->sticky == PORTS_STREAM_OK && tls_deadline_passed(o)) {
        o->sticky = PORTS_STREAM_E_TIMEOUT;
    }
    return o->sticky;
}

static ports_stream_err_t write_loop(tls_obj_t *o, const unsigned char *p, size_t len)
{
    size_t off = 0;
    o->cause = PORTS_STREAM_OK;
    while (off < len) {
        int ret = mbedtls_ssl_write(&o->ssl, p + off, len - off);
        if (ret <= 0) {
            o->sticky = map_error(o, ret);
            return o->sticky;
        }
        off += (size_t) ret;
    }
    return PORTS_STREAM_OK;
}

static ports_stream_err_t port_write(void *ctx, const void *buf, size_t len)
{
    tls_obj_t *o = obj_of(ctx);
    if (o == NULL) {
        return PORTS_STREAM_E_ARG;
    }
    if (!o->open) {
        return PORTS_STREAM_E_CLOSED;
    }
    if (len == 0u) {
        return PORTS_STREAM_OK;
    }
    if (buf == NULL) {
        return PORTS_STREAM_E_ARG;
    }
    if (io_precheck(o) != PORTS_STREAM_OK) {
        return o->sticky;
    }
    return write_loop(o, buf, len);
}

static ports_stream_err_t read_once(tls_obj_t *o, void *buf, size_t cap, size_t *n)
{
    int ret;
    o->cause = PORTS_STREAM_OK;
    ret = mbedtls_ssl_read(&o->ssl, buf, cap);
    if (ret > 0) {
        *n = (size_t) ret;
        return PORTS_STREAM_OK;
    }
    if (ret == MBEDTLS_ERR_SSL_PEER_CLOSE_NOTIFY) {
        o->eof = true;
        *n = 0;
        return PORTS_STREAM_OK;
    }
    o->sticky = map_error(o, ret);
    return o->sticky;
}

static ports_stream_err_t port_read(void *ctx, void *buf, size_t cap, size_t *n)
{
    tls_obj_t *o = obj_of(ctx);
    if (o == NULL) {
        return PORTS_STREAM_E_ARG;
    }
    if (!o->open) {
        return PORTS_STREAM_E_CLOSED;
    }
    if (buf == NULL || cap == 0u || n == NULL) {
        return PORTS_STREAM_E_ARG;
    }
    if (o->eof) {
        *n = 0;
        return PORTS_STREAM_OK;
    }
    if (io_precheck(o) != PORTS_STREAM_OK) {
        return o->sticky;
    }
    return read_once(o, buf, cap, n);
}

static void shut(tls_obj_t *o)
{
    if (o->sticky == PORTS_STREAM_OK) {
        /* best effort: the peer may be gone, and close() still releases everything */
        int rc = mbedtls_ssl_close_notify(&o->ssl);
        (void) rc;
    }
    teardown(o);
}

static ports_stream_err_t port_close(void *ctx)
{
    tls_obj_t *o = obj_of(ctx);
    if (o == NULL) {
        return PORTS_STREAM_E_ARG;
    }
    if (!o->open) {
        return PORTS_STREAM_E_CLOSED;
    }
    shut(o);
    return PORTS_STREAM_OK;
}

static const ports_stream_ops_t k_ops = {port_connect, port_write, port_read, port_close};

/* ---- the public functions ---- */

static bool transport_ops_ok(const tls_stream_transport_ops_t *ops)
{
    return ops != NULL && ops->connect != NULL && ops->send != NULL &&
           ops->recv != NULL && ops->wait != NULL && ops->close != NULL;
}

static bool config_ok(const tls_stream_config_t *c)
{
    return transport_ops_ok(c->transport.ops) &&
           c->clock.ops != NULL && c->clock.ops->now_ms != NULL && c->wall.unix_seconds != NULL &&
           c->ca_pem.ptr != NULL && c->ca_pem.len != 0u && c->ca_pem.ptr[c->ca_pem.len - 1u] == '\0' &&
           c->heap != NULL && c->heap_size >= TLS_STREAM_HEAP_MIN;
}

bool tls_stream_init(tls_stream_t *s, const tls_stream_config_t *cfg)
{
    tls_obj_t *o;
    if (s == NULL) {
        return false;
    }
    memset(s, 0, sizeof *s);
    o = room_of(s);
    if (cfg == NULL || !config_ok(cfg)) {
        return false;
    }
    o->cfg = *cfg;
    tls_heap_setup(&o->heap, cfg->heap, cfg->heap_size);
    o->magic = TLS_OBJ_MAGIC;
    return true;
}

ports_stream_t tls_stream_port(tls_stream_t *s)
{
    ports_stream_t p;
    p.ops = &k_ops;
    p.ctx = s;
    return p;
}

void tls_stream_deinit(tls_stream_t *s)
{
    if (s == NULL) {
        return;
    }
    tls_obj_t *o = obj_of(s);
    if (o != NULL && o->open) {
        shut(o);
    }
    memset(s, 0, sizeof *s);
}

const char *tls_stream_version(const tls_stream_t *s)
{
    const tls_obj_t *o = cobj_of(s);
    return o != NULL && o->open ? mbedtls_ssl_get_version(&o->ssl) : NULL;
}

size_t tls_stream_heap_used(const tls_stream_t *s)
{
    const tls_obj_t *o = cobj_of(s);
    return o != NULL ? o->heap.used : 0u;
}

size_t tls_stream_heap_peak(const tls_stream_t *s)
{
    const tls_obj_t *o = cobj_of(s);
    return o != NULL ? o->heap.peak : 0u;
}
