#include "lib/sim/testfit/testfit.h"
#include "systems/trade/supply/supply_report/src/supply_report_glue.h"
#include "systems/trade/supply/supply_report/tests/supply_report_bench.h"

#include <stddef.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"

enum { REPORT_BENCH_CONN = 77, REPORT_BENCH_PERSON = 9, REPORT_BENCH_REPLY_BYTES = 70000, REPORT_BENCH_VAT = 200 };

typedef struct report_bench_run {
    unsigned char bytes[REPORT_BENCH_REPLY_BYTES];
    uint32_t reserved_bytes;
    uint32_t reserves;
    uint32_t commits;
    uint16_t kind;
    uint8_t reserved[2];
} report_bench_run;

static supply_book staged_supply;
static supply_staff_book staged_staff;
static supply_nights_book staged_nights;
static _Alignas(16) unsigned char scratch[sizeof(supply_report_scratch)];
static report_bench_run run;
static report_bench_answer answer;
static uint32_t read_count = 3;

void report_bench_read_count(uint32_t count) {
    read_count = count;
}

void report_bench_reset(void) {
    read_count = 3;
    memset(&staged_supply, 0, sizeof staged_supply);
    memset(&staged_staff, 0, sizeof staged_staff);
    memset(&staged_nights, 0, sizeof staged_nights);
}

supply_book *report_bench_supply(void) {
    return &staged_supply;
}

supply_staff_book *report_bench_staff(void) {
    return &staged_staff;
}

supply_nights_book *report_bench_nights(void) {
    return &staged_nights;
}

static void put_text(char *field, size_t room, const char *text) {
    size_t length = strlen(text);
    memcpy(field, text, length < room ? length : room);
}

void report_bench_supplier(const char *eik, const char *name) {
    supply_supplier *supplier = &staged_supply.suppliers[staged_supply.supplier_count];
    put_text(supplier->eik, sizeof supplier->eik, eik);
    put_text(supplier->name, sizeof supplier->name, name);
    staged_supply.supplier_count++;
}

void report_bench_article_add(uint32_t supplier, const report_bench_article *article) {
    supply_supplier *into = &staged_supply.suppliers[supplier];
    supply_article *made = &into->articles[into->article_count];
    put_text(made->code, sizeof made->code, article->code);
    put_text(made->name, sizeof made->name, article->name);
    made->unit = article->unit;
    made->pack_milli = article->pack_milli;
    made->stock = article->stock;
    into->article_count++;
}

void report_bench_price(uint32_t supplier, uint32_t article, int32_t effective, int32_t cents) {
    supply_article *into = &staged_supply.suppliers[supplier].articles[article];
    memmove(&into->prices[1], &into->prices[0], sizeof into->prices[0] * (SUPPLY_KEEP_PRICES - 1u));
    into->prices[0] = (supply_price){.effective = effective, .net_pack_cents = cents, .vat_permille = REPORT_BENCH_VAT,
                                     .source = SUPPLY_SOURCE_LIST};
    if (into->price_count < SUPPLY_KEEP_PRICES) into->price_count++;
}

void report_bench_shift(int32_t night, uint8_t slot, int32_t pay_cents) {
    uint32_t event = 0;
    while (event < staged_staff.event_count && staged_staff.events[event].night != night) event++;
    if (event == staged_staff.event_count) {
        staged_staff.events[event].night = night;
        memcpy(staged_staff.events[event].identity, &night, sizeof night);
        staged_staff.event_count++;
    }
    staged_staff.rows[staged_staff.row_count] =
        (supply_staff_row){.event = testfit_u16(event + 1u), .position = 1, .slot = slot, .pay_cents = pay_cents};
    staged_staff.row_count++;
}

supply_night *report_bench_night(int32_t night, int64_t gross_cents, int64_t entries_milli) {
    supply_night *found = NULL;
    for (uint32_t index = 0; index < staged_nights.count; index++) {
        if (staged_nights.nights[index].night == night) found = &staged_nights.nights[index];
    }
    if (found == NULL) {
        found = &staged_nights.nights[staged_nights.count];
        memset(found, 0, sizeof *found);
        found->night = night;
        staged_nights.count++;
    }
    found->gross_cents = gross_cents;
    found->entries_milli = entries_milli;
    return found;
}

void report_bench_drain(int32_t night, uint32_t stock, uint8_t unit, int64_t amount_milli) {
    supply_night *found = NULL;
    for (uint32_t index = 0; index < staged_nights.count; index++) {
        if (staged_nights.nights[index].night == night) found = &staged_nights.nights[index];
    }
    if (found == NULL) found = report_bench_night(night, 0, 0);
    found->lines[found->count] = (recipes_drained_stock){.stock = stock, .unit = unit, .amount_milli = amount_milli};
    found->count++;
}

void report_bench_bar(void) {
    report_bench_supplier("175000001", "First Drinks Ltd");
    report_bench_article gin = {.code = "B-07", .name = "House gin 0.7", .stock = REPORT_BENCH_GIN, .unit = SUPPLY_UNIT_ML,
                                .pack_milli = 700000};
    report_bench_article tonic = {.code = "T-24", .name = "Tonic crate", .stock = REPORT_BENCH_TONIC, .unit = SUPPLY_UNIT_PIECE,
                                  .pack_milli = 24000};
    report_bench_article_add(0, &gin);
    report_bench_article_add(0, &tonic);
    report_bench_price(0, 0, REPORT_BENCH_NIGHT - 10, 1250);
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    report_bench_run *into = out->host;
    into->reserves++;
    if (len > sizeof into->bytes) return NULL;
    into->kind = kind;
    into->reserved_bytes = len;
    return into->bytes;
}

static void direct_commit(ev_out *out) {
    report_bench_run *into = out->host;
    into->commits++;
}

static void *direct_scratch(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = sizeof scratch;
    memset(scratch, 0, sizeof scratch);
    return scratch;
}

static void render(void) {
    call_reply fixed;
    core_buf_t buffer;
    core_str_t shown;
    memset(&answer, 0, sizeof answer);
    if (run.reserves != 1u || run.commits != 1u || run.kind != SUPPLY_CALL_REPLY || run.reserved_bytes < CALL_REPLY_BYTES) return;
    memcpy(&fixed, run.bytes, sizeof fixed);
    if (fixed.conn != REPORT_BENCH_CONN || !core_buf_init(&buffer, answer.text, ROWS_TEXT_MAX)) return;
    if (rows_render(run.bytes + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return;
    shown = core_buf_str(&buffer);
    answer.text[shown.len] = 0;
    answer.is_error = fixed.is_error != 0u;
    answer.replied = true;
}

static const ev_out_ops direct_out_ops = {.reserve = direct_reserve, .commit = direct_commit, .scratch = direct_scratch};

const report_bench_answer *report_bench_ask_as(uint8_t caller, uint16_t tool, const char *arguments) {
    uint32_t length = testfit_u32(strlen(arguments));
    ev_view_read reads[3] = {{.state = &staged_supply, .bytes = sizeof staged_supply},
                             {.state = &staged_staff, .bytes = sizeof staged_staff},
                             {.state = &staged_nights, .bytes = sizeof staged_nights}};
    ev_view view = {.tail = (const unsigned char *)arguments, .tail_bytes = length, .reads = reads, .read_count = read_count};
    ev_out out = {.ops = &direct_out_ops, .host = &run};
    call_request call = {.ticket = {.conn = REPORT_BENCH_CONN, .person = REPORT_BENCH_PERSON, .tool = tool, .caller = caller},
                         .address = {.system = 5, .slot = 3}, .args_bytes = length};
    ev_head head = {.len = testfit_u32(sizeof call + length), .kind = SUPPLY_CALL_ASKED, .seq = 1};
    memset(&run, 0, sizeof run);
    supply_report_on_call_asked(&view, &head, &call, &out);
    render();
    return &answer;
}

const report_bench_answer *report_bench_ask(uint16_t tool, const char *arguments) {
    return report_bench_ask_as(CALL_CALLER_PERSON, tool, arguments);
}

static bool answered_with(uint16_t tool, const char *arguments, const char *text, bool error) {
    const report_bench_answer *got = report_bench_ask(tool, arguments);
    return got->replied && got->is_error == error && strcmp(got->text, text) == 0;
}

bool report_bench_answer_is(uint16_t tool, const char *arguments, const char *text) {
    return answered_with(tool, arguments, text, false);
}

bool report_bench_refused_is(uint16_t tool, const char *arguments, const char *text) {
    return answered_with(tool, arguments, text, true);
}

bool report_bench_silent_as(uint8_t caller, uint16_t tool, const char *arguments) {
    return !report_bench_ask_as(caller, tool, arguments)->replied && run.reserves == 0u && run.commits == 0u;
}

bool report_bench_silent(uint16_t tool, const char *arguments) {
    return report_bench_silent_as(CALL_CALLER_PERSON, tool, arguments);
}
