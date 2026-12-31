#include "systems/trade/supply/supply_ask/tests/supply_ask_bench.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/rows/rows.h"

enum { AREA_BYTES = 1048576, JOURNAL_BYTES = 8388608, SENT_BYTES = CALL_REQUEST_BYTES + BENCH_TAIL_MAX + 16 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static _Alignas(16) unsigned char scratch[sizeof(supply_ask_scratch)];
static _Alignas(8) unsigned char sent[SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static supply_keep_state keep_state;
static supply_keep_state staged;
static evtest_kit kit;

static const ev_instance instances[] = {
    {.module = &supply_keep_module, .state = &keep_state, .state_bytes = sizeof keep_state},
    {.module = &supply_ask_module},
};

static const ev_subsystem subsystem = {.name = "supply", .catalog = &supply_catalog, .instances = instances, .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {SUPPLY_CALL_ASKED, &call_asked_entry},
};

static bool supply_bench_open(void) {
    evtest_config config = {.system_name = "trade", .subsystem = &subsystem, .foreign = &trade_foreign, .module = "supply.ask",
                            .area = area, .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .inputs = inputs,
                               .input_count = sizeof inputs / sizeof inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool supply_bench_reset(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) opened = supply_bench_open();
    if (!opened) return false;
    kit.journal_used = 0;
    kit.bench.next_seq = 1;
    memset(&staged, 0, sizeof staged);
    return supply_bench_preset();
}

bool supply_bench_preset(void) {
    return evtest_kit_preset(&kit, "supply.book", &staged.book, sizeof staged.book) == EVTEST_OK;
}

supply_book *supply_bench_book(void) {
    return &staged.book;
}

const supply_book *supply_bench_kept(void) {
    uint32_t bytes = 0;
    return evtest_state(&kit.bench, "supply.book", &bytes);
}

void supply_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    const ev_selector *selector = &supply_keep_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        const ev_fold *fold = &selector->folds[index];
        if (fold->kind == kind) fold->fold(&staged, &head, payload);
    }
}

static void put_text(char *field, size_t room, const char *text) {
    size_t length = strlen(text);
    memcpy(field, text, length < room ? length : room);
}

void supply_bench_supplier(const char *eik, const char *name) {
    supply_supplier_set event;
    memset(&event, 0, sizeof event);
    put_text(event.eik, sizeof event.eik, eik);
    put_text(event.name, sizeof event.name, name);
    supply_bench_fold(SUPPLY_SUPPLIER_SET, &event, sizeof event);
}

void supply_bench_article(const char *eik, const char *code, uint8_t unit, int32_t pack_milli) {
    supply_article_set event;
    memset(&event, 0, sizeof event);
    put_text(event.eik, sizeof event.eik, eik);
    put_text(event.code, sizeof event.code, code);
    put_text(event.name, sizeof event.name, code[0] == 'B' ? "House gin 0.7" : "Tonic crate");
    event.unit = unit;
    event.pack_milli = pack_milli;
    event.stock = code[0] == 'B' ? 201u : 0u;
    supply_bench_fold(SUPPLY_ARTICLE_SET, &event, sizeof event);
}

void supply_bench_price(const char *eik, const char *code, int32_t effective, int32_t cents) {
    unsigned char payload[sizeof(supply_prices_set) + sizeof(supply_price_row)];
    supply_prices_set event = {.source = SUPPLY_SOURCE_LIST, .count = 1, .effective = effective};
    supply_price_row row = {.net_pack_cents = cents, .vat_permille = 200};
    put_text(event.eik, sizeof event.eik, eik);
    put_text(row.code, sizeof row.code, code);
    memcpy(payload, &event, sizeof event);
    memcpy(payload + sizeof event, &row, sizeof row);
    supply_bench_fold(SUPPLY_PRICES_SET, payload, sizeof payload);
}

bool supply_bench_shelf(void) {
    supply_bench_supplier("175000001", "First Drinks Ltd");
    supply_bench_article("175000001", "B-07", SUPPLY_UNIT_ML, 700000);
    supply_bench_article("175000001", "C-24", SUPPLY_UNIT_PIECE, 24000);
    supply_bench_price("175000001", "B-07", BENCH_DAY, 1250);
    return supply_bench_preset();
}

uint32_t supply_bench_length(const char *text) {
    uint32_t length = 0;
    while (text[length] != 0) length++;
    return length;
}

call_request supply_bench_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = BENCH_CONN, .person = BENCH_PERSON, .tool = tool, .caller = CALL_CALLER_PERSON},
                         .starts = 3, .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}, .args_bytes = args_bytes};
    return call;
}

evtest_rc supply_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes) {
    evtest_event event = {.kind = SUPPLY_CALL_ASKED, .len = CALL_REQUEST_BYTES + tail_bytes, .payload = sent, .time_us = 1000,
                          .stored = true};
    if (tail_bytes > BENCH_TAIL_MAX) return EVTEST_ARG;
    memset(sent, 0, CALL_REQUEST_BYTES);
    memcpy(sent, call, sizeof *call);
    if (tail_bytes > 0u) memcpy(sent + CALL_REQUEST_BYTES, tail, tail_bytes);
    return evtest_kit_deliver(&kit, &event);
}

evtest_rc supply_bench_ask_as(uint16_t tool, uint32_t person, const char *arguments) {
    uint32_t length = supply_bench_length(arguments);
    call_request call = supply_bench_call(tool, length);
    call.ticket.person = person;
    return supply_bench_send(&call, arguments, length);
}

evtest_rc supply_bench_ask(uint16_t tool, const char *arguments) {
    return supply_bench_ask_as(tool, BENCH_PERSON, arguments);
}

uint32_t supply_bench_outputs(void) {
    return evtest_output_count(&kit.bench);
}

uint16_t supply_bench_output_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&kit.bench, index, &head, &payload)) return EV_NO_KIND;
    return head.kind;
}

bool supply_bench_output_payload(uint32_t index, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload)) return false;
    *bytes = head.len;
    return true;
}

const char *supply_bench_reply(bool *is_error) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    call_reply fixed;
    core_buf_t buffer;
    uint32_t last = supply_bench_outputs();
    if (last == 0u || supply_bench_output_kind(last - 1u) != SUPPLY_CALL_REPLY) return NULL;
    if (!supply_bench_output_payload(last - 1u, &payload, &bytes) || bytes < CALL_REPLY_BYTES) return NULL;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != BENCH_CONN || !core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return NULL;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return NULL;
    rendered[core_buf_str(&buffer).len] = 0;
    *is_error = fixed.is_error != 0u;
    return rendered;
}

static bool answer_with(uint16_t tool, const char *arguments, const char *text, bool error) {
    bool is_error = !error;
    const char *reply = NULL;
    if (supply_bench_ask(tool, arguments) != EVTEST_OK) return false;
    reply = supply_bench_reply(&is_error);
    return reply != NULL && is_error == error && strcmp(reply, text) == 0;
}

bool supply_bench_answer_is(uint16_t tool, const char *arguments, const char *text) {
    return answer_with(tool, arguments, text, false);
}

bool supply_bench_refused_is(uint16_t tool, const char *arguments, const char *text) {
    static char line[ROWS_TEXT_MAX + 2];
    size_t length = strlen(text);
    if (length > ROWS_TEXT_MAX) return false;
    memcpy(line, text, length);
    line[length] = '\n';
    line[length + 1u] = 0;
    return answer_with(tool, arguments, line, true) && supply_bench_outputs() == 1u;
}

evtest_rc supply_bench_fold_outputs(void) {
    return evtest_kit_fold_outputs(&kit);
}
