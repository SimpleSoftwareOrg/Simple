#include <string.h>

#include "systems/demo_tally/counts/counts_ask/src/counts_ask_glue.h"
#include "systems/demo_tally/counts/counts_ask/tests/counts_ask_bench.h"

static _Alignas(16) unsigned char scratch_area[sizeof(counts_ask_scratch)];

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
    (void)out;
    *bytes = sizeof scratch_area;
    return scratch_area;
}

static void *direct_no_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = 0;
    return NULL;
}

void counts_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book) {
    ev_view view = {.tail = scene->tail, .tail_bytes = scene->tail_bytes};
    static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_scratch};
    static const ev_out_ops direct_no_scratch_out_ops = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_no_scratch};
    ev_out out = {.ops = scene->with_scratch ? &direct_out_ops : &direct_no_scratch_out_ops, .host = book};
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = COUNTS_CALL_ASKED, .seq = 1, .time_us = 1};
    memset(book, 0, sizeof *book);
    counts_ask_on_call_asked(&view, &head, call, &out);
}
