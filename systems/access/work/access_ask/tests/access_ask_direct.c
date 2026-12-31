#include <string.h>

#include "systems/access/work/access_ask/src/access_ask_glue.h"
#include "systems/access/work/access_ask/tests/access_ask_bench.h"

static _Alignas(16) unsigned char scratch_area[sizeof(access_ask_scratch)];

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    access_ask_book *book = out->host;
    uint32_t index = book->reserves;
    book->reserves++;
    if (index >= ACCESS_ASK_BENCH_OUTS || len > ACCESS_ASK_BENCH_SLOT_BYTES) return NULL;
    book->slots[index].kind = kind;
    book->slots[index].len = len;
    return book->slots[index].bytes;
}

static void direct_commit(ev_out *out) {
    access_ask_book *book = out->host;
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

static void fill_reads(ev_view_read reads[9], const access_ask_world *world, uint8_t missing) {
    reads[0] = (ev_view_read){.state = &world->members, .bytes = sizeof world->members};
    reads[1] = (ev_view_read){.state = &world->owners, .bytes = sizeof world->owners};
    reads[2] = (ev_view_read){.state = &world->teams, .bytes = sizeof world->teams};
    reads[3] = (ev_view_read){.state = &world->invites, .bytes = sizeof world->invites};
    reads[4] = (ev_view_read){.state = &world->keys, .bytes = sizeof world->keys};
    reads[5] = (ev_view_read){.state = &world->sessions, .bytes = sizeof world->sessions};
    reads[6] = (ev_view_read){.state = &world->waiting, .bytes = sizeof world->waiting};
    reads[7] = (ev_view_read){.state = &world->openers, .bytes = sizeof world->openers};
    reads[8] = (ev_view_read){.state = &world->asked, .bytes = sizeof world->asked};
    if (missing < 9u) reads[missing].state = NULL;
}

bool access_ask_bench_direct(const access_ask_scene *scene, const call_request *call, access_ask_book *book) {
    ev_view_read reads[9];
    ev_view view = {.reads = reads, .read_count = 9, .tail = scene->tail, .tail_bytes = scene->tail_bytes};
    static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_scratch};
    static const ev_out_ops direct_no_scratch_out_ops = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_no_scratch};
    ev_out out = {.ops = scene->with_scratch ? &direct_out_ops : &direct_no_scratch_out_ops, .host = book};
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = ACCESS_KIND_CALL_ASKED,
                    .seq = scene->seq == 0u ? 1u : scene->seq, .time_us = scene->time_us};
    fill_reads(reads, access_ask_bench_world(), scene->missing);
    memset(book, 0, sizeof *book);
    access_ask_on_call_asked(&view, &head, call, &out);
    return book->reserves == book->commits;
}
