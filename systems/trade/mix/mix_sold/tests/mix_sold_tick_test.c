#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/mix/mix_sales/tests/mix_sales_kit.h"
#include "systems/trade/mix/mix_sold/mix_sold.h"

enum { AREA_BYTES = 8388608, JOURNAL_BYTES = 8388608, TRADE_NUMBER = 5, NIGHT = 20462, MICROS = 1000000 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static mix_sales_state sales_state;
static mix_sold_state sold_state;
static mix_sold_book staged;
static mix_sold_scratch scratch;
static evtest_kit kit;
static bool opened;

static const ev_instance instances[] = {
    {.module = &mix_sales_module, .state = &sales_state, .state_bytes = sizeof sales_state},
    {.module = &mix_sold_module, .state = &sold_state, .state_bytes = sizeof sold_state},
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
        if (found->module == &mix_sold_module) kit.bench.instance = number;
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
                                       .system_number = TRADE_NUMBER, .module = "mix.sold",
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

static int64_t final_s(void) {
    return eutime_night_start_utc(NIGHT + 1, MIX_SALES_UTC_OFFSET_S);
}

static void sell(uint32_t receipt, uint8_t status, const mix_kit_line *lines, uint8_t count) {
    static unsigned char payload[sizeof(mix_put_receipt_lines) + MIX_LINES_MAX * sizeof(mix_receipt_line)];
    mix_put_receipt_lines head = {.receipt = receipt, .night = NIGHT, .complete_utc = kit_utc(NIGHT, 2), .cash_register = 2,
                                  .status = status, .kind = 1, .parts = 1, .line_count = count};
    for (uint8_t index = 0; index < count; index++) {
        mix_receipt_line line = {.quantity_milli = lines[index].quantity_milli, .line_cents = lines[index].line_cents,
                                 .line_status = 1, .line_flags = lines[index].flags};
        strncpy(line.inventory, lines[index].inventory, sizeof line.inventory - 1);
        memcpy(payload + sizeof head + index * sizeof line, &line, sizeof line);
    }
    memcpy(payload, &head, sizeof head);
    mix_sales_kit_fold(MIX_PUT_RECEIPT_LINES, payload, sizeof head + count * sizeof(mix_receipt_line));
}

static const mix_sales_book *stock_the_book(void) {
    static const mix_kit_line first[] = {{"1001", 2000, 900, 0}, {"1002", 1000, 300, 0}, {"9001", 1000, 50, MIX_LINE_TIP}};
    static const mix_kit_line second[] = {{"1001", 1000, 450, 0}, {"7777", 1000, 999, 0}};
    static const mix_kit_line deleted[] = {{"1002", 5000, 1500, 0}};
    const mix_sales_book *book = mix_sales_kit_reset();
    kit_item("1001", 501, 0);
    kit_item("1002", 502, 0);
    kit_item("9001", 509, 0);
    sell(41, MIX_STATUS_NORMAL, first, 3);
    sell(42, MIX_STATUS_NORMAL, second, 2);
    sell(43, MIX_STATUS_DELETED, deleted, 1);
    return book;
}

static bool open_with(const mix_sold_night *night) {
    if (!opened) opened = build();
    if (!opened) return false;
    kit.journal_used = 0;
    if (evtest_kit_refold(&kit) != EVTEST_OK) return false;
    memset(&staged, 0, sizeof staged);
    staged.nights[NIGHT % MIX_SOLD_NIGHTS] = *night;
    if (evtest_kit_preset(&kit, "mix.book", stock_the_book(), sizeof(mix_sales_book)) != EVTEST_OK) return false;
    return evtest_kit_preset(&kit, "mix.sold", &staged, sizeof staged) == EVTEST_OK;
}

static evtest_rc tick_at(int64_t time_s) {
    static clock_tick tick;
    evtest_event event = {.kind = MIX_CLOCK_TICK, .len = sizeof tick, .payload = &tick, .time_us = time_s * MICROS, .stored = true};
    return evtest_kit_deliver(&kit, &event);
}

static bool output_of(uint32_t index, uint16_t kind, const unsigned char **payload, uint32_t *len) {
    ev_head head;
    if (!evtest_output(&kit.bench, index, &head, payload) || head.kind != kind) return false;
    *len = head.len;
    return true;
}

static mix_sold_product product_at(const unsigned char *payload, uint32_t index) {
    mix_sold_product product;
    memcpy(&product, payload + sizeof(mix_night_sold) + index * sizeof product, sizeof product);
    return product;
}

static void t_a_due_night_sends_its_known_products(ctest_t *test) {
    mix_sold_night night = {.night = NIGHT, .pending = 1};
    const unsigned char *payload = NULL;
    uint32_t len = 0;
    mix_night_sold fixed;
    CHECK(test, open_with(&night));
    CHECK_EQ_I64(test, tick_at(final_s() - 3600), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 2);
    CHECK(test, output_of(0, MIX_NIGHT_SOLD, &payload, &len));
    CHECK_EQ_U64(test, len, sizeof fixed + 2 * sizeof(mix_sold_product));
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_I64(test, fixed.night, NIGHT);
    CHECK_EQ_U64(test, fixed.count, 2);
    CHECK_EQ_U64(test, fixed.final, 0);
    CHECK_EQ_U64(test, product_at(payload, 0).pos_id, 501);
    CHECK_EQ_I64(test, product_at(payload, 0).quantity_milli, 3000);
    CHECK_EQ_I64(test, product_at(payload, 0).cents, 1350);
    CHECK_EQ_U64(test, product_at(payload, 1).pos_id, 502);
    CHECK_EQ_I64(test, product_at(payload, 1).quantity_milli, 1000);
    CHECK_EQ_I64(test, product_at(payload, 1).cents, 300);
    CHECK(test, output_of(1, MIX_CLOCK_WAKE, &payload, &len));
}

static void t_a_night_past_its_end_is_sent_final(ctest_t *test) {
    mix_sold_night night = {.night = NIGHT, .sent_s = final_s() - 600};
    const unsigned char *payload = NULL;
    uint32_t len = 0;
    mix_night_sold fixed;
    CHECK(test, open_with(&night));
    CHECK_EQ_I64(test, tick_at(final_s()), EVTEST_OK);
    CHECK(test, output_of(0, MIX_NIGHT_SOLD, &payload, &len));
    memcpy(&fixed, payload, sizeof fixed);
    CHECK_EQ_U64(test, fixed.final, 1);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
}

static void t_a_quiet_night_only_asks_for_its_next_tick(ctest_t *test) {
    mix_sold_night night = {.night = NIGHT, .pending = 1, .sent_s = final_s() - 7200};
    const unsigned char *payload = NULL;
    uint32_t len = 0;
    clock_wake wake;
    CHECK(test, open_with(&night));
    CHECK_EQ_I64(test, tick_at(final_s() - 7180), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK(test, output_of(0, MIX_CLOCK_WAKE, &payload, &len));
    memcpy(&wake, payload, sizeof wake);
    CHECK_EQ_U64(test, wake.after_s, 40);
}

static void t_new_lines_ask_for_a_tick(ctest_t *test) {
    mix_sold_night night = {.night = 0};
    static unsigned char payload[sizeof(mix_put_receipt_lines)];
    mix_put_receipt_lines head = {.receipt = 44, .night = NIGHT, .cash_register = 2, .status = 1, .kind = 1, .parts = 1};
    evtest_event event = {.kind = MIX_PUT_RECEIPT_LINES, .len = sizeof head, .payload = payload,
                          .time_us = (final_s() - 7200) * MICROS, .stored = true};
    const unsigned char *out = NULL;
    uint32_t len = 0;
    memcpy(payload, &head, sizeof head);
    CHECK(test, open_with(&night));
    CHECK_EQ_I64(test, evtest_kit_deliver(&kit, &event), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_output_count(&kit.bench), 1);
    CHECK(test, output_of(0, MIX_CLOCK_WAKE, &out, &len));
}

CTEST_SUITE("mix_sold_tick",
            {"a_due_night_sends_its_known_products", t_a_due_night_sends_its_known_products},
            {"a_night_past_its_end_is_sent_final", t_a_night_past_its_end_is_sent_final},
            {"a_quiet_night_only_asks_for_its_next_tick", t_a_quiet_night_only_asks_for_its_next_tick},
            {"new_lines_ask_for_a_tick", t_new_lines_ask_for_a_tick})
