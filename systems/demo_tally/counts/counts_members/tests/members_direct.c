#include <string.h>

#include "systems/demo_tally/counts/counts_members/src/counts_members_glue.h"
#include "systems/demo_tally/counts/counts_members/tests/members_bench.h"

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    tally_members_book *book = out->host;
    (void)kind;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    tally_members_book *book = out->host;
    book->commits++;
}

static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit};

void tally_members_direct(const counts_members_book *book, const void *tail, uint32_t tail_bytes, tally_members_book *out) {
    ev_view_read read = {.state = book, .bytes = sizeof *book};
    ev_view view = {.reads = &read, .read_count = 1, .tail = tail, .tail_bytes = tail_bytes};
    ev_out sink = {.ops = &direct_out_ops, .host = out};
    caller_ask ask = {.conn = tally_members_conn(), .email_bytes = 7, .name_bytes = 3};
    ev_head head = {.len = CALLER_ASK_BYTES, .kind = COUNTS_CALLER_ASK, .seq = 1, .time_us = 1};
    memset(out, 0, sizeof *out);
    counts_members_on_caller_ask(&view, &head, &ask, &sink);
}
