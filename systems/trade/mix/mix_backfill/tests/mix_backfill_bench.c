#include "lib/sim/testfit/testfit.h"
#include "systems/trade/mix/mix_backfill/tests/mix_backfill_bench.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"

enum { AREA_BYTES = 1048576, JOURNAL_BYTES = 1048576, TRADE_NUMBER = 5, CONN = 77, SENT_BYTES = 4096, MICROS = 1000000 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static mix_backfill_state backfill_state;
static mix_backfill_scratch scratch;
static evtest_kit kit;
static bool opened;

static const ev_instance instances[] = {
    {.module = &mix_backfill_module, .state = &backfill_state, .state_bytes = sizeof backfill_state},
};

static const ev_subsystem subsystems[] = {
    {.name = "mix", .catalog = &mix_catalog, .instances = instances, .instance_count = 1},
};

static bool seat(void) {
    uint16_t count = evplan_instance_count(&kit.bench.plan, 0);
    for (uint16_t number = 0; number < count; number++) {
        evplan_instance *found = evplan_instance_at(&kit.bench.plan, 0, number);
        if (found == NULL) return false;
        found->view.system = TRADE_NUMBER;
        if (found->module == &mix_backfill_module) kit.bench.instance = number;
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
                                       .system_number = TRADE_NUMBER, .module = "mix.backfill",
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

static bool deliver(const call_ticket *ticket, const char *args, int64_t time_us) {
    static unsigned char sent[SENT_BYTES];
    uint32_t length = 0;
    while (length < SENT_BYTES && args[length] != 0) length++;
    call_request request = {.ticket = *ticket, .address = {.system = TRADE_NUMBER, .slot = 1}, .args_bytes = length};
    evtest_event event = {.kind = MIX_CALL_ASKED, .len = CALL_REQUEST_BYTES + length, .payload = sent, .time_us = time_us,
                          .stored = true};
    if (length + sizeof request > sizeof sent) return false;
    memcpy(sent, &request, sizeof request);
    memcpy(sent + sizeof request, args, length);
    return evtest_kit_deliver(&kit, &event) == EVTEST_OK;
}

static void render(backfill_answer *answer, const unsigned char *payload) {
    call_reply fixed;
    core_buf_t buffer;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != CONN || !core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return;
    rendered[core_buf_str(&buffer).len] = 0;
    answer->replied = true;
    answer->is_error = fixed.is_error != 0u;
    answer->text = rendered;
}

static void collect(backfill_answer *answer) {
    ev_head head;
    const unsigned char *payload = NULL;
    answer->outputs = evtest_output_count(&kit.bench);
    for (uint32_t index = 0; index < answer->outputs; index++) {
        if (!evtest_output(&kit.bench, index, &head, &payload)) return;
        if (head.kind == MIX_CALL_REPLY) render(answer, payload);
        if (head.kind == MIX_BACKFILL_WANTED && head.len == sizeof answer->wanted) {
            memcpy(&answer->wanted, payload, sizeof answer->wanted);
            answer->wanted_sent = true;
        }
    }
}

backfill_answer backfill_ask(uint16_t tool, uint8_t caller, const char *args, int64_t time_us) {
    backfill_answer answer = {.replied = false, .is_error = false, .wanted_sent = false, .outputs = 0, .text = ""};
    call_ticket ticket = {.conn = CONN, .person = 9, .tool = tool, .caller = caller};
    if (!opened || !deliver(&ticket, args, time_us)) return answer;
    collect(&answer);
    return answer;
}

bool backfill_reset(void) {
    if (!opened) opened = build();
    if (!opened) return false;
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

const mix_backfill_book *backfill_book_after(void) {
    if (evtest_kit_fold_outputs(&kit) != EVTEST_OK) return NULL;
    return backfill_book();
}

bool backfill_fold_wanted(int32_t from_night, int32_t to_night, int64_t time_us) {
    mix_backfill_wanted wanted = {.from_night = from_night, .to_night = to_night};
    evtest_event event = {.kind = MIX_BACKFILL_WANTED, .len = sizeof wanted, .payload = &wanted, .time_us = time_us, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

const mix_backfill_book *backfill_book(void) {
    uint32_t bytes = 0;
    const void *state = evtest_state(&kit.bench, "mix.backfill", &bytes);
    return bytes == sizeof(mix_backfill_book) ? state : NULL;
}

int32_t backfill_night(const char *date) {
    int32_t night = 0;
    testfit_sure(eutime_day_from_text(core_str_from_cstr(date), &night));
    return night;
}

int64_t backfill_noon_us(const char *date) {
    return eutime_night_start_utc(backfill_night(date), MIX_SALES_UTC_OFFSET_S) * MICROS;
}
