#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/sim/nastyserve/src/nastyserve_internal.h"

enum { DIGEST_PARTS = 4, REPEATED_TIMES = 2 };

static void put_clipped(core_buf_t *name, core_str_t text) {
    size_t room = NASTYSERVE_NAME_BYTES - 1u - core_buf_len(name);
    core_buf_put(name, text.ptr, text.len < room ? text.len : room);
}

static bool only_reads(core_str_t method) {
    return core_str_eq(method, core_str_from_cstr("GET")) || core_str_eq(method, core_str_from_cstr("HEAD"));
}

void nastyserve_work_name(nastyserve_work *work, const https_wire *wire) {
    const core_str_t parts[DIGEST_PARTS] = {wire->method, wire->host, wire->path, wire->body};
    uint8_t digests[DIGEST_PARTS * SHA256_BYTES] = {0};
    core_buf_t name;
    for (uint32_t part = 0; part < DIGEST_PARTS; part++) {
        sha256_must(parts[part].ptr, parts[part].len, digests + (size_t)part * SHA256_BYTES);
    }
    sha256_must(digests, sizeof digests, work->digest);
    CORE_BUF_START(&name, work->name);
    put_clipped(&name, wire->method);
    put_clipped(&name, core_str_from_cstr(" "));
    put_clipped(&name, wire->host);
    put_clipped(&name, wire->path);
    work->reads = only_reads(wire->method);
    work->times = 1;
}

void nastyserve_work_keep(nastyserve *serve, const nastyserve_work *work) {
    for (uint32_t index = 0; index < serve->work_count; index++) {
        if (memcmp(serve->works[index].digest, work->digest, sizeof work->digest) != 0) continue;
        serve->works[index].times++;
        return;
    }
    if (serve->work_count == NASTYSERVE_WORKS) {
        serve->counts.not_kept++;
        return;
    }
    serve->works[serve->work_count] = *work;
    serve->work_count++;
}

const nastyserve_work *nastyserve_done_twice(const nastyserve *serve, uint32_t index) {
    uint32_t found = 0;
    for (uint32_t place = 0; place < serve->work_count; place++) {
        const nastyserve_work *work = &serve->works[place];
        if (work->times < REPEATED_TIMES || work->reads || !serve->config.fakes[work->fake].once) continue;
        if (found == index) return work;
        found++;
    }
    return NULL;
}
