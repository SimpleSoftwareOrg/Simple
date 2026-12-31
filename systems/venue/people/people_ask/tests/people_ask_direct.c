#include <string.h>

#include "systems/venue/people/people_ask/src/people_ask_glue.h"
#include "systems/venue/people/people_ask/tests/people_ask_bench.h"

static _Alignas(16) unsigned char scratch_area[sizeof(people_ask_scratch)];

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    ask_bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    ask_bench_book *book = out->host;
    book->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    const ask_bench_book *book = out->host;
    *bytes = book->scratch_bytes;
    if (book->scratch_bytes == 0u) return NULL;
    return scratch_area;
}

static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_scratch};

void people_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book) {
    ev_view view = {.tail = scene->tail, .tail_bytes = scene->tail_bytes};
    ev_out out = {.ops = &direct_out_ops, .host = book};
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = PEOPLE_CALL_ASKED, .seq = 1, .time_us = 1};
    memset(book, 0, sizeof *book);
    book->scratch_bytes = scene->scratch_bytes;
    people_ask_on_call_asked(&view, &head, call, &out);
}
