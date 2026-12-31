#include <string.h>

#include "systems/money/books/rules/src/rules_glue.h"
#include "systems/money/books/rules/tests/rules_bench.h"

enum { DIRECT_BYTES = 256, DIRECT_READS = 5 };

static _Alignas(8) unsigned char record[DIRECT_BYTES];
static uint16_t record_kind;
static uint32_t record_length;
static uint32_t reserves;
static uint32_t commits;

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    (void)out;
    reserves++;
    if (reserves > 1u || length > sizeof record) return NULL;
    record_kind = kind;
    record_length = length;
    memset(record, 0, sizeof record);
    return record;
}

static void direct_commit(ev_out *out) {
    (void)out;
    commits++;
}

static void direct_reads(ev_view_read *reads) {
    reads[0] = (ev_view_read){.state = rules_world_book(), .bytes = sizeof(bankbook_book)};
    reads[1] = (ev_view_read){.state = world_matches(), .bytes = sizeof(recon_matches)};
    reads[2] = (ev_view_read){.state = world_ledger(), .bytes = sizeof(money_ledger_shared_ledger)};
    reads[3] = (ev_view_read){.state = world_invoices(), .bytes = sizeof(money_invoices_slice)};
    reads[4] = (ev_view_read){.state = world_bank(), .bytes = sizeof(money_bank_bank)};
}

static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit};

bool rules_bench_direct(const books_suggest *request, uint32_t read_count, books_answered *answered) {
    ev_view_read reads[DIRECT_READS];
    ev_view view = {.reads = reads, .read_count = read_count < DIRECT_READS ? read_count : DIRECT_READS,
                    .system = BENCH_SYSTEM};
    ev_out out = {.ops = &direct_out_ops};
    ev_head head = {.len = sizeof *request, .kind = BOOKS_SUGGEST, .seq = 1, .time_us = BENCH_TIME_US};
    direct_reads(reads);
    reserves = 0;
    commits = 0;
    rules_on_suggest(&view, &head, request, &out);
    if (commits != 1u || record_kind != BOOKS_ANSWERED_MATCH || record_length != sizeof *answered) return false;
    memcpy(answered, record, sizeof *answered);
    return true;
}
