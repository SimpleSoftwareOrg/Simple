#include "systems/trade/mix/mix_attend/tests/mix_attend_bench.h"

#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/sim/testfit/testfit.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/foreign/trade_foreign.h"

enum { AREA_BYTES = 8388608, JOURNAL_BYTES = 8388608, TRADE_NUMBER = 5, CONN = 77, SENT_BYTES = 4096, SECONDS = 60, EVENING_S = 36000, ASKED_DAY = 20462 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static char free_reason_text[MIX_FREE_REASON_MAX + 1];
static mix_sales_state sales_state;
static mix_attend_state attend_state;
static mix_attend_scratch scratch;
static mix_scheme_state scheme_state;
static mix_free_state free_state;
static uint16_t attend_instance;
static uint16_t scheme_instance;
static evtest_kit kit;
static bool opened;

static const mix_kit_line two_early[] = {{"2001", 2000, 1600, 0}};
static const mix_kit_line late_and_early[] = {{"2002", 1000, 1000, 0}, {"2001", 1000, 600, 0}};
static const mix_kit_line two_late_comps[] = {{"2002", 2000, 0, 0}};
static const mix_kit_line a_guest[] = {{"2003", 1000, 0, 0}};
static const mix_kit_line lager_rum_tip[] = {{"1001", 2000, 900, 0}, {"1002", 1000, 600, 0}, {"9001", 1000, 100, MIX_LINE_TIP}};
static const mix_kit_line lagers_free_entry[] = {{"1001", 3000, 1350, 0}, {"2001", 1000, 0, 0}};
static const mix_kit_line one_late[] = {{"2002", 1000, 1000, 0}};
static const mix_kit_line two_rums[] = {{"1002", 2000, 1200, 0}};
static const mix_kit_line one_lager[] = {{"1001", 1000, 450, 0}};

static const attend_receipt night_receipts[] = {
    {51, NIGHT, 600, MIX_REG_DOOR, MIX_STATUS_NORMAL, 1, two_early},
    {52, NIGHT, 670, MIX_REG_DOOR, MIX_STATUS_NORMAL, 2, late_and_early},
    {53, NIGHT, 680, MIX_REG_DOOR, MIX_STATUS_NORMAL, 1, two_late_comps},
    {54, NIGHT, 690, MIX_REG_DOOR, MIX_STATUS_NORMAL, 1, a_guest},
    {55, NIGHT, 700, MIX_REG_BAR, MIX_STATUS_NORMAL, 3, lager_rum_tip},
    {56, NIGHT, 730, MIX_REG_BAR, MIX_STATUS_NORMAL, 2, lagers_free_entry},
    {57, NIGHT, 740, MIX_REG_BAR, MIX_STATUS_DELETED, 2, lagers_free_entry},
    {58, NIGHT + 1, 600, MIX_REG_DOOR, MIX_STATUS_NORMAL, 1, one_late},
    {59, NIGHT + 1, 660, MIX_REG_BAR, MIX_STATUS_NORMAL, 1, two_rums},
    {60, NIGHT + 2, 660, MIX_REG_BAR, MIX_STATUS_NORMAL, 1, one_lager},
};

static const ev_instance instances[] = {
    {.module = &mix_sales_module, .state = &sales_state, .state_bytes = sizeof sales_state},
    {.module = &mix_attend_module, .state = &attend_state, .state_bytes = sizeof attend_state},
    {.module = &mix_scheme_module, .state = &scheme_state, .state_bytes = sizeof scheme_state},
    {.module = &mix_free_module, .state = &free_state, .state_bytes = sizeof free_state},
};

static const ev_subsystem subsystems[] = {
    {.name = "mix", .catalog = &mix_catalog, .instances = instances, .instance_count = 4},
};

static bool seat(void) {
    uint16_t count = evplan_instance_count(&kit.bench.plan, 0);
    for (uint16_t number = 0; number < count; number++) {
        evplan_instance *found = evplan_instance_at(&kit.bench.plan, 0, number);
        if (found == NULL) return false;
        found->view.system = TRADE_NUMBER;
        if (found->module == &mix_attend_module) attend_instance = number;
        if (found->module == &mix_scheme_module) scheme_instance = number;
    }
    kit.bench.instance = attend_instance;
    return kit.bench.instance != EVPLAN_NONE;
}

static bool build(void) {
    evplan_args args = {.application = &kit.bench.application, .mode = EVWIRE_BENCH,
                        .tables = {.kinds = kit.bench.kinds, .kind_cap = EVTEST_MAX_KINDS, .refs = kit.bench.refs,
                                   .ref_cap = EVTEST_MAX_REFS, .instances = kit.bench.instances,
                                   .instance_cap = EVTEST_MAX_INSTANCES}};
    memset(&kit, 0, sizeof kit);
    kit.bench.config = (evtest_config){.system_name = "trade", .area = area, .area_bytes = sizeof area,
                                       .system_number = TRADE_NUMBER, .module = "mix.attend",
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

mix_sales_book *attend_menu(const char *entry_category) {
    mix_sales_book *book = mix_sales_kit_reset();
    kit_category(ENTRY_GROUP, entry_category);
    kit_category(BEER, "Beer");
    kit_category(SPIRITS, "Spirits");
    kit_item("2001", EARLY, ENTRY_GROUP);
    kit_item("2002", LATE, ENTRY_GROUP);
    kit_item("2003", GUEST, ENTRY_GROUP);
    kit_item("1001", LAGER, BEER);
    kit_item("1002", RUM, SPIRITS);
    kit_item_name(EARLY, "Entry early");
    kit_item_name(LATE, "Entry late");
    kit_item_name(GUEST, "Guest list");
    kit_item_name(LAGER, "Lager");
    kit_item_name(RUM, "Rum");
    return book;
}

mix_sales_book *attend_night(const char *entry_category) {
    mix_sales_book *book = attend_menu(entry_category);
    for (uint32_t index = 0; index < sizeof night_receipts / sizeof night_receipts[0]; index++) attend_sell(&night_receipts[index]);
    return book;
}

void attend_sell(const attend_receipt *receipt) {
    static unsigned char payload[sizeof(mix_put_receipt_lines) + MIX_LINES_MAX * sizeof(mix_receipt_line)];
    mix_put_receipt_lines head = {.receipt = receipt->receipt, .night = receipt->night, .cash_register = receipt->reg,
                                  .status = receipt->status, .kind = MIX_KIND_SALE, .flags = MIX_FLAG_TOTAL_KNOWN, .parts = 1,
                                  .line_count = receipt->count};
    head.complete_utc = eutime_night_start_utc(receipt->night, MIX_SALES_UTC_OFFSET_S) + receipt->minutes_after_noon * SECONDS;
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

bool attend_reset(const mix_sales_book *book) {
    if (!opened) opened = build();
    if (!opened) return false;
    kit.journal_used = 0;
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "mix.book", book, sizeof *book) == EVTEST_OK;
}

bool attend_fold(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    evtest_event folded = {.kind = kind, .len = bytes, .payload = payload, .time_us = time_us, .stored = true};
    return evtest_kit_fold(&kit, &folded) == EVTEST_OK;
}

bool attend_fold_entries(const mix_entries_set *event, int64_t time_us) {
    return attend_fold(MIX_ENTRIES_SET, event, sizeof *event, time_us);
}

bool attend_fold_free(const mix_free_set *event, const char *reason, int64_t time_us) {
    unsigned char payload[MIX_FREE_SET_BYTES + MIX_FREE_REASON_MAX + 1] = {0};
    memcpy(payload, event, sizeof *event);
    if (reason != NULL && event->reason_bytes > 0u) memcpy(payload + sizeof *event, reason, event->reason_bytes);
    return attend_fold(MIX_FREE_SET, payload, testfit_u32(sizeof *event + event->reason_bytes), time_us);
}

bool attend_event(uint8_t event, uint8_t series, int32_t night, const char *name) {
    static unsigned char named[sizeof(calendar_put_name) + CALENDAR_TEXT_MAX];
    calendar_event_set core = {.event_id = {event}, .brand = 1, .status = 1};
    calendar_put_event_series link = {.event_id = {event}, .series_id = {series}};
    calendar_put_name head = {.event_id = {event}, .text_bytes = testfit_u16(strlen(name))};
    core.start_utc = eutime_night_start_utc(night, MIX_SCHEME_UTC_OFFSET_S) + EVENING_S;
    core.end_utc = core.start_utc + EVENING_S;
    memcpy(named, &head, sizeof head);
    memcpy(named + sizeof head, name, head.text_bytes);
    return attend_fold(TRADE_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core, 10) &&
           attend_fold(TRADE_FOREIGN_CALENDAR_EVENT_SERIES_SET, &link, sizeof link, 10) &&
           attend_fold(TRADE_FOREIGN_CALENDAR_EVENT_NAMED, named, sizeof head + head.text_bytes, 10);
}

bool attend_scheme(uint8_t series, int32_t night, int32_t from_night, const mix_scheme_row rows[2]) {
    unsigned char payload[sizeof(mix_scheme_set) + 2 * sizeof(mix_scheme_row)];
    mix_scheme_set head = {.series = {series}, .night = night, .from_night = from_night, .count = rows == NULL ? 0 : 2};
    memcpy(payload, &head, sizeof head);
    if (rows != NULL) memcpy(payload + sizeof head, rows, 2 * sizeof rows[0]);
    return attend_fold(MIX_SCHEME_SET, payload, sizeof head + head.count * sizeof(mix_scheme_row), 20);
}

bool attend_fold_outputs(void) {
    return evtest_kit_fold_outputs(&kit) == EVTEST_OK;
}

const mix_scheme_book *attend_schemes(void) {
    uint32_t bytes = 0;
    const void *state = evtest_state(&kit.bench, "mix.schemes", &bytes);
    return bytes == sizeof(mix_scheme_book) ? state : NULL;
}

const mix_free_book *attend_free(void) {
    uint32_t bytes = 0;
    const void *state = evtest_state(&kit.bench, "mix.free", &bytes);
    return bytes == sizeof(mix_free_book) ? state : NULL;
}

static int64_t asked_at(void) {
    return (eutime_night_start_utc(ASKED_DAY, MIX_SCHEME_UTC_OFFSET_S) + EVENING_S) * 1000000;
}

static bool deliver_at(uint16_t tool, uint8_t caller, const char *args, int64_t time_us) {
    static unsigned char sent[SENT_BYTES];
    uint32_t length = 0;
    while (length < SENT_BYTES && args[length] != 0) length++;
    call_request request = {.ticket = {.conn = CONN, .person = 9, .tool = tool, .caller = caller},
                            .address = {.system = TRADE_NUMBER, .slot = 1}, .args_bytes = length};
    evtest_event event = {.kind = MIX_CALL_ASKED, .len = CALL_REQUEST_BYTES + length, .payload = sent, .time_us = time_us, .stored = true};
    if (length + sizeof request > sizeof sent) return false;
    memcpy(sent, &request, sizeof request);
    memcpy(sent + sizeof request, args, length);
    return evtest_kit_deliver(&kit, &event) == EVTEST_OK;
}

static void render(attend_answer *answer, const unsigned char *payload) {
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

static void take_free_output(attend_answer *answer, const ev_head *head, const unsigned char *payload) {
    if (head->len < MIX_FREE_SET_BYTES) return;
    memcpy(&answer->free_event, payload, sizeof answer->free_event);
    memset(free_reason_text, 0, sizeof free_reason_text);
    if (answer->free_event.reason_bytes > 0u && head->len == MIX_FREE_SET_BYTES + answer->free_event.reason_bytes &&
        answer->free_event.reason_bytes <= MIX_FREE_REASON_MAX) {
        memcpy(free_reason_text, payload + MIX_FREE_SET_BYTES, answer->free_event.reason_bytes);
    }
    answer->free_reason = free_reason_text;
    answer->free_sent = true;
}

static void collect(attend_answer *answer) {
    ev_head head;
    const unsigned char *payload = NULL;
    answer->outputs = evtest_output_count(&kit.bench);
    for (uint32_t index = 0; index < answer->outputs; index++) {
        if (!evtest_output(&kit.bench, index, &head, &payload)) return;
        if (head.kind == MIX_CALL_REPLY) render(answer, payload);
        if (head.kind == MIX_SCHEME_SET) answer->scheme_sent = true;
        if (head.kind == MIX_FREE_SET) take_free_output(answer, &head, payload);
        if (head.kind == MIX_ENTRIES_SET && head.len == sizeof answer->entries) {
            memcpy(&answer->entries, payload, sizeof answer->entries);
            answer->entries_sent = true;
        }
    }
}

attend_answer attend_ask_at(uint16_t tool, uint8_t caller, const char *args, int64_t time_us) {
    attend_answer answer = {.replied = false, .is_error = false, .entries_sent = false, .scheme_sent = false,
                            .free_sent = false, .outputs = 0, .free_reason = "", .text = ""};
    kit.bench.instance = (tool == MIX_TOOL_SET_SCHEME || tool == MIX_TOOL_SCHEMES) ? scheme_instance : attend_instance;
    if (!opened || !deliver_at(tool, caller, args, time_us)) return answer;
    collect(&answer);
    return answer;
}

attend_answer attend_ask(uint16_t tool, uint8_t caller, const char *args) {
    return attend_ask_at(tool, caller, args, asked_at());
}

attend_answer attend_ask_scheme(uint16_t tool, uint8_t caller, const char *args) {
    attend_answer answer = {.replied = false, .is_error = false, .entries_sent = false, .scheme_sent = false,
                            .free_sent = false, .outputs = 0, .free_reason = "", .text = ""};
    kit.bench.instance = scheme_instance;
    if (!opened || !deliver_at(tool, caller, args, asked_at())) return answer;
    collect(&answer);
    return answer;
}

const mix_attend_book *attend_entries(void) {
    uint32_t bytes = 0;
    const void *state = evtest_state(&kit.bench, "mix.entries", &bytes);
    return bytes == sizeof(mix_attend_book) ? state : NULL;
}

const mix_attend_book *attend_entries_after(void) {
    if (evtest_kit_fold_outputs(&kit) != EVTEST_OK) return NULL;
    return attend_entries();
}
