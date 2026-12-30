#include "systems/trade/mix/mix_views/tests/mix_views_bench.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/foreign/trade_foreign.h"

enum { AREA_BYTES = 8388608, JOURNAL_BYTES = 8388608, TRADE_NUMBER = 5, CONN = 77, SENT_BYTES = 4096 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static mix_sales_state sales_state;
static mix_views_scratch scratch;
static evtest_kit kit;
static bool opened;

static const ev_instance instances[] = {
    {.module = &mix_sales_module, .state = &sales_state, .state_bytes = sizeof sales_state},
    {.module = &mix_views_module},
};

static const ev_subsystem subsystems[] = {
    {.name = "mix", .catalog = &mix_catalog, .instances = instances, .instance_count = 2},
};

static bool seat(void) {
    uint16_t count = evplan_instance_count(&kit.bench.plan, 0);
    for (uint16_t number = 0; number < count; number++) {
        evplan_instance *found = evplan_instance_at(&kit.bench.plan, 0, number);
        if (found == NULL) return false;
        found->view.system = TRADE_NUMBER;
        if (found->module == &mix_views_module) kit.bench.instance = number;
    }
    return kit.bench.instance != EVPLAN_NONE;
}

static bool build(void) {
    evplan_args args = {.application = &kit.bench.application, .mode = EVWIRE_BENCH,
                        .tables = {.kinds = kit.bench.kinds, .kind_cap = EVTEST_MAX_KINDS, .refs = kit.bench.refs,
                                   .ref_cap = EVTEST_MAX_REFS, .instances = kit.bench.instances,
                                   .instance_cap = EVTEST_MAX_INSTANCES}};
    memset(&kit, 0, sizeof kit);
    kit.bench.config = (evtest_config){.system_name = "trade", .area = area, .area_bytes = sizeof area,
                                       .system_number = TRADE_NUMBER, .module = "mix.views",
                                       .scratch = &scratch, .scratch_bytes = sizeof scratch};
    kit.bench.system = (ev_system){.name = "trade", .subsystems = subsystems, .subsystem_count = 1, .foreign = &trade_foreign,
                                   .step_bytes = AREA_BYTES};
    kit.bench.systems[0] = &kit.bench.system;
    kit.bench.application = (ev_application){.name = "bench", .systems = kit.bench.systems, .system_count = 1};
    kit.bench.instance = EVPLAN_NONE;
    kit.bench.next_seq = 1;
    kit.extra = (evtest_kit_config){.journal = journal, .journal_bytes = sizeof journal};
    return evplan_build(&kit.bench.plan, &args, NULL) == EVPLAN_OK && seat();
}

static bool deliver(uint8_t caller, uint16_t tool, const char *args) {
    static unsigned char sent[SENT_BYTES];
    uint32_t length = 0;
    while (length < SENT_BYTES && args[length] != 0) length++;
    call_request request = {.ticket = {.conn = CONN, .person = 9, .tool = tool, .caller = caller},
                            .address = {.system = TRADE_NUMBER, .slot = 1}, .args_bytes = length};
    evtest_event event = {.kind = MIX_CALL_ASKED, .len = CALL_REQUEST_BYTES + length, .payload = sent, .time_us = 1000, .stored = true};
    if (length + sizeof request > sizeof sent) return false;
    memcpy(sent, &request, sizeof request);
    memcpy(sent + sizeof request, args, length);
    return evtest_kit_deliver(&kit, &event) == EVTEST_OK;
}

static void render(views_answer *answer) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    core_buf_t buffer;
    answer->outputs = evtest_output_count(&kit.bench);
    if (answer->outputs != 1u || !evtest_output(&kit.bench, 0, &head, &payload) || head.kind != MIX_CALL_REPLY) return;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != CONN || !core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return;
    rendered[core_buf_str(&buffer).len] = 0;
    answer->replied = true;
    answer->is_error = fixed.is_error != 0u;
    answer->text = rendered;
}

views_answer views_ask_as(const mix_sales_book *book, uint8_t caller, uint16_t tool, const char *args) {
    views_answer answer = {.replied = false, .is_error = false, .outputs = 0, .text = ""};
    if (!opened) opened = build();
    if (!opened) return answer;
    kit.journal_used = 0;
    if (evtest_kit_refold(&kit) != EVTEST_OK) return answer;
    if (evtest_kit_preset(&kit, "mix.book", book, sizeof *book) != EVTEST_OK) return answer;
    if (!deliver(caller, tool, args)) return answer;
    render(&answer);
    return answer;
}

views_answer views_ask(const mix_sales_book *book, uint16_t tool, const char *args) {
    return views_ask_as(book, CALL_CALLER_PERSON, tool, args);
}

void views_sell(const views_receipt *receipt) {
    static unsigned char payload[sizeof(mix_put_receipt_lines) + MIX_LINES_MAX * sizeof(mix_receipt_line)];
    mix_put_receipt_lines head = {.receipt = receipt->receipt, .night = receipt->night, .cash_register = receipt->reg,
                                  .status = receipt->status, .kind = MIX_KIND_SALE, .flags = MIX_FLAG_TOTAL_KNOWN, .parts = 1,
                                  .line_count = receipt->count};
    head.complete_utc = eutime_night_start_utc(receipt->night, MIX_SALES_UTC_OFFSET_S) + receipt->minutes_after_noon * 60;
    for (uint8_t index = 0; index < receipt->count; index++) {
        const mix_kit_line *given = &receipt->lines[index];
        mix_receipt_line line = {.quantity_milli = given->quantity_milli, .line_cents = given->line_cents,
                                 .line_status = kit_line_status(given->flags),
                                 .line_flags = given->flags & MIX_LINE_FLAGS_ALL};
        line.unit_cents = given->quantity_milli != 0 ? given->line_cents * 1000 / given->quantity_milli : 0;
        strncpy(line.inventory, given->inventory, sizeof line.inventory - 1);
        memcpy(payload + sizeof head + index * sizeof line, &line, sizeof line);
        head.total_cents += given->line_cents;
    }
    memcpy(payload, &head, sizeof head);
    mix_sales_kit_fold(MIX_PUT_RECEIPT_LINES, payload, sizeof head + receipt->count * sizeof(mix_receipt_line));
}
