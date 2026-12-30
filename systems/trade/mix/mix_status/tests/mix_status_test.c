#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/mix/catalog/mix_catalog.h"
#include "systems/trade/mix/mix_backfill/mix_backfill.h"
#include "systems/trade/mix/mix_sales/mix_sales.h"
#include "systems/trade/mix/mix_status/mix_status.h"

enum { AREA_BYTES = 8388608, JOURNAL_BYTES = 16777216, TRADE_NUMBER = 5, CONN = 77 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static mix_sales_state sales_state;
static mix_backfill_state backfill_state;
static mix_backfill_scratch scratch;
static mix_sales_book staged;
static evtest_kit kit;
static bool opened;

static const ev_instance instances[] = {
    {.module = &mix_sales_module, .state = &sales_state, .state_bytes = sizeof sales_state},
    {.module = &mix_status_module},
    {.module = &mix_backfill_module, .state = &backfill_state, .state_bytes = sizeof backfill_state},
};

static const ev_subsystem subsystems[] = {
    {.name = "mix", .catalog = &mix_catalog, .instances = instances, .instance_count = 3},
};

static bool seat(void) {
    uint16_t count = evplan_instance_count(&kit.bench.plan, 0);
    for (uint16_t number = 0; number < count; number++) {
        evplan_instance *found = evplan_instance_at(&kit.bench.plan, 0, number);
        if (found == NULL) return false;
        found->view.system = TRADE_NUMBER;
        if (found->module == &mix_status_module) kit.bench.instance = number;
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
                                       .system_number = TRADE_NUMBER, .module = "mix.status",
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

static bool open_with(uint32_t rows, uint32_t lines) {
    if (!opened) opened = build();
    if (!opened) return false;
    kit.journal_used = 0;
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    memset(&staged, 0, sizeof staged);
    staged.row_count = rows;
    staged.lines_written = lines;
    staged.item_count = 3;
    staged.category_count = 2;
    return evtest_kit_preset(&kit, "mix.book", &staged, sizeof staged) == EVTEST_OK;
}

static evtest_rc ask(uint16_t tool, uint8_t caller) {
    static unsigned char sent[CALL_REQUEST_BYTES + 8];
    call_request request = {.ticket = {.conn = CONN, .person = 9, .tool = tool, .caller = caller},
                            .address = {.system = TRADE_NUMBER, .slot = 1}, .args_bytes = 2};
    evtest_event event = {.kind = MIX_CALL_ASKED, .len = CALL_REQUEST_BYTES + 2, .payload = sent, .time_us = 1000, .stored = true};
    memcpy(sent, &request, sizeof request);
    memcpy(sent + sizeof request, "{}", 2);
    return evtest_kit_deliver(&kit, &event);
}

static bool reply(core_str_t *text, bool *is_error) {
    ev_head head;
    const unsigned char *payload = NULL;
    call_reply fixed;
    core_buf_t buffer;
    if (evtest_output_count(&kit.bench) != 1u || !evtest_output(&kit.bench, 0, &head, &payload)) return false;
    if (head.kind != MIX_CALL_REPLY || head.len < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != CONN || !core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    *text = core_buf_str(&buffer);
    rendered[text->len] = 0;
    *is_error = fixed.is_error != 0u;
    return true;
}

static void t_the_status_counts_what_is_kept(ctest_t *test) {
    core_str_t text;
    bool is_error = true;
    CHECK(test, open_with(12, 140000));
    CHECK_EQ_I64(test, ask(MIX_TOOL_STATUS, CALL_CALLER_PERSON), EVTEST_OK);
    CHECK(test, reply(&text, &is_error));
    CHECK(test, !is_error);
    CHECK_EQ_STR(test, rendered,
                 "Receipts kept: 12\nReceipt lines kept: 131072\nProducts known: 3\nCategories known: 2\n");
}

static void t_fewer_lines_than_the_ring_are_all_kept(ctest_t *test) {
    core_str_t text;
    bool is_error = true;
    CHECK(test, open_with(1, 4));
    CHECK_EQ_I64(test, ask(MIX_TOOL_STATUS, CALL_CALLER_PERSON), EVTEST_OK);
    CHECK(test, reply(&text, &is_error));
    CHECK(test, strstr(rendered, "Receipt lines kept: 4\n") != NULL);
}

static bool preset_backfill(const mix_backfill_book *backfill) {
    return evtest_kit_preset(&kit, "mix.backfill", backfill, sizeof *backfill) == EVTEST_OK;
}

static void put_night(int32_t night, uint32_t receipts) {
    mix_sales_night *slot = &staged.nights[night % MIX_SALES_NIGHTS];
    slot->night = night;
    slot->receipts = receipts;
}

static void t_a_backfill_shows_its_window_and_nights_with_lines(ctest_t *test) {
    static const mix_backfill_book backfill = {.asked_us = 5, .from_night = 20790, .to_night = 20799, .requests = 2};
    core_str_t text;
    bool is_error = true;
    CHECK(test, open_with(12, 140000));
    put_night(20789, 4);
    put_night(20790, 3);
    put_night(20791, 0);
    put_night(20795, 1);
    put_night(20799, 2);
    put_night(20800, 6);
    put_night(20792 + MIX_SALES_NIGHTS, 5);
    CHECK_EQ_I64(test, evtest_kit_preset(&kit, "mix.book", &staged, sizeof staged), EVTEST_OK);
    CHECK(test, preset_backfill(&backfill));
    CHECK_EQ_I64(test, ask(MIX_TOOL_STATUS, CALL_CALLER_PERSON), EVTEST_OK);
    CHECK(test, reply(&text, &is_error));
    CHECK(test, !is_error);
    CHECK_EQ_STR(test, rendered,
                 "Receipts kept: 12\nReceipt lines kept: 131072\nProducts known: 3\nCategories known: 2\n"
                 "Backfill asked: 2026-12-03 to 2026-12-12\nBackfill nights with lines: 3 of 10\n");
}

static void t_no_or_a_broken_request_adds_no_backfill_line(ctest_t *test) {
    static const mix_backfill_book unasked = {.from_night = 20790, .to_night = 20799};
    static const mix_backfill_book too_wide = {.from_night = 20700, .to_night = 20792, .requests = 1};
    core_str_t text;
    bool is_error = true;
    CHECK(test, open_with(1, 1));
    CHECK(test, preset_backfill(&unasked));
    CHECK_EQ_I64(test, ask(MIX_TOOL_STATUS, CALL_CALLER_PERSON), EVTEST_OK);
    CHECK(test, reply(&text, &is_error));
    CHECK(test, strstr(rendered, "Backfill") == NULL);
    CHECK(test, open_with(1, 1));
    CHECK(test, preset_backfill(&too_wide));
    CHECK_EQ_I64(test, ask(MIX_TOOL_STATUS, CALL_CALLER_PERSON), EVTEST_OK);
    CHECK(test, reply(&text, &is_error));
    CHECK(test, !is_error);
    CHECK(test, strstr(rendered, "Backfill") == NULL);
}

static void t_a_view_or_backfill_tool_is_left_alone(ctest_t *test) {
    CHECK(test, open_with(1, 1));
    for (uint16_t tool = 1; tool <= 5; tool++) {
        CHECK_EQ_I64(test, ask(tool, CALL_CALLER_PERSON), EVTEST_OK);
        CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 0);
    }
}

static void t_an_unknown_tool_or_a_bad_caller_fails_politely(ctest_t *test) {
    core_str_t text;
    bool is_error = false;
    CHECK(test, open_with(1, 1));
    CHECK_EQ_I64(test, ask(MIX_TOOL_COUNT, CALL_CALLER_PERSON), EVTEST_OK);
    CHECK(test, reply(&text, &is_error));
    CHECK(test, is_error);
    CHECK_EQ_STR(test, rendered, "Failed: the sales status is not available.");
    CHECK(test, open_with(1, 1));
    CHECK_EQ_I64(test, ask(MIX_TOOL_STATUS, 0), EVTEST_OK);
    CHECK(test, reply(&text, &is_error));
    CHECK(test, is_error);
}

static void t_a_worker_is_refused(ctest_t *test) {
    core_str_t text;
    bool is_error = false;
    CHECK(test, open_with(1, 1));
    for (uint8_t caller = 4; caller <= 5; caller++) {
        CHECK_EQ_I64(test, ask(MIX_TOOL_STATUS, caller), EVTEST_OK);
        CHECK(test, reply(&text, &is_error) && is_error);
        CHECK_EQ_STR(test, rendered, "Failed: the sales status is not available.");
    }
}

CTEST_SUITE("mix_status",
            {"the_status_counts_what_is_kept", t_the_status_counts_what_is_kept},
            {"fewer_lines_than_the_ring_are_all_kept", t_fewer_lines_than_the_ring_are_all_kept},
            {"a_backfill_shows_its_window_and_nights_with_lines", t_a_backfill_shows_its_window_and_nights_with_lines},
            {"no_or_a_broken_request_adds_no_backfill_line", t_no_or_a_broken_request_adds_no_backfill_line},
            {"a_view_or_backfill_tool_is_left_alone", t_a_view_or_backfill_tool_is_left_alone},
            {"an_unknown_tool_or_a_bad_caller_fails_politely", t_an_unknown_tool_or_a_bad_caller_fails_politely},
            {"a_worker_is_refused", t_a_worker_is_refused})
