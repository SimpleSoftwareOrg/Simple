#include <string.h>

#include "lib/io/httpsx/src/internal.h"

static const pnet_addr_t *known_addr(void *ctx, const char *host)
{
    const httpsx_obj_t *o = ctx;
    (void) host;
    return o->hint == NULL ? NULL : &o->hint->addr;
}

static void note_step(void *ctx, pnet_step_t step, const pnet_addr_t *addr)
{
    httpsx_obj_t *o = ctx;
    if (step == PNET_LOOKING) {
        httpsx_phase_enter(o, HTTPSX_PHASE_LOOKUP);
    } else if (step == PNET_FOUND) {
        httpsx_phase_enter(o, HTTPSX_PHASE_CONNECT);
    } else if (step == PNET_TRYING) {
        o->connect_began = true;
    } else {
        httpsx_phase_enter(o, HTTPSX_PHASE_HANDSHAKE);
        o->reached = true;
        o->reached_addr = *addr;
    }
}

bool httpsx_net_begin(httpsx_obj_t *o)
{
    o->watch = (pnet_watch_t) {.ctx = o, .clock = o->cfg.clock, .known = known_addr, .said = note_step};
    return pnet_init_watched(&o->pnet, o->cfg.net, o->cfg.net_ctx, &o->watch);
}

static bool memo_is(const httpsx_memo_t *m, core_str_t host)
{
    return m->host_len == host.len && memcmp(m->host, host.ptr, host.len) == 0;
}

httpsx_memo_t *httpsx_memo_find(httpsx_obj_t *o, core_str_t host)
{
    size_t i;
    for (i = 0; i < HTTPSX_HOSTS; i++) {
        if (o->memo[i].host_len != 0u && memo_is(&o->memo[i], host)) {
            o->uses++;
            o->memo[i].last_use = o->uses;
            return &o->memo[i];
        }
    }
    return NULL;
}

static httpsx_memo_t *memo_slot(httpsx_obj_t *o)
{
    httpsx_memo_t *oldest = &o->memo[0];
    size_t i;
    for (i = 0; i < HTTPSX_HOSTS; i++) {
        if (o->memo[i].host_len == 0u) {
            return &o->memo[i];
        }
        if (o->memo[i].last_use < oldest->last_use) {
            oldest = &o->memo[i];
        }
    }
    return oldest;
}

void httpsx_memo_keep(httpsx_obj_t *o, core_str_t host, const pnet_addr_t *addr)
{
    httpsx_memo_t *m = httpsx_memo_find(o, host);
    if (m == NULL) {
        m = memo_slot(o);
        memcpy(m->host, host.ptr, host.len);
        m->host_len = host.len;
        o->uses++;
        m->last_use = o->uses;
    }
    m->addr = *addr;
}

void httpsx_memo_forget(httpsx_memo_t *m)
{
    memset(m, 0, sizeof *m);
}
