#include <stdio.h>
#include <string.h>

#include "lib/mod/switches/tests/switches_bench.h"

enum { AREA_BYTES = 131072, JOURNAL_BYTES = 1048576, STEP_BYTES = 65536, MANY_NAME_BYTES = 8 };

const int64_t switches_bench_t0 = 1798106400000000;

static const switches_code bench_codes[] = {
    {"cheaper_tea", "Tea costs less in the evening.", false},
    {"new_till", "The till shows the change as pictures.", false},
    {"door_sign", "The sign at the door says open.", true},
};
const switches_table switches_bench_table = {.codes = bench_codes, .count = 3};

static char many_names[2][SWITCHES_MOST + 1][MANY_NAME_BYTES];
static switches_code many[2][SWITCHES_MOST + 1];

switches_table switches_bench_many(uint32_t block, uint16_t count) {
    for (uint32_t index = 0; index <= SWITCHES_MOST; index++) {
        char *name = many_names[block % 2u][index];
        (void)snprintf(name, MANY_NAME_BYTES, "s%u_%u", (unsigned)(block % 2u), (unsigned)(index % 1000u));
        many[block % 2u][index] = (switches_code){name, "One of many.", false};
    }
    return (switches_table){.codes = many[block % 2u], .count = count};
}

static _Alignas(8) unsigned char bench_area[AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[JOURNAL_BYTES];
static switches_state bench_state;
static switches_state bench_initial;
static switches_shop_state shop_state;
static evtest_kit kit;

static const ev_instance bench_instances[] = {
    {.module = &switches_module, .state = &bench_state, .initial = &bench_initial, .state_bytes = sizeof bench_state},
    {.module = &switches_shop_module, .state = &shop_state, .state_bytes = sizeof shop_state},
};
static const ev_subsystem bench_subsystem = {
    .name = "shop", .catalog = &switches_shop_catalog, .instances = bench_instances, .instance_count = 2};
static ev_kind_ref bench_inputs[3];

static void list_inputs(void) {
    static const uint16_t kinds[] = {SWITCHES_SHOP_SET, SWITCHES_SHOP_ORDERED, SWITCHES_SHOP_PAID};
    for (uint32_t index = 0; index < 3; index++) {
        const ev_entry *entry = switches_shop_catalog.entries[kinds[index] % EV_SCOPE_KINDS];
        bench_inputs[index] = (ev_kind_ref){.kind = kinds[index], .entry = entry};
    }
}

bool switches_bench_open(const switches_table *table) {
    evtest_config config = {.system_name = "demo", .subsystem = &bench_subsystem, .module = "switches.keep",
                            .area = bench_area, .area_bytes = sizeof bench_area};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal, .step_bytes = STEP_BYTES,
                               .inputs = bench_inputs, .input_count = 3};
    list_inputs();
    memset(&bench_initial, 0, sizeof bench_initial);
    bench_initial.table = *table;
    memset(&bench_state, 0, sizeof bench_state);
    memset(&shop_state, 0, sizeof shop_state);
    switches_shop_plant_leak(false);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK &&
           evtest_kit_start(&kit, 1, switches_bench_t0) == EVTEST_OK;
}

bool switches_bench_restart(const switches_table *table, int64_t time_us) {
    bench_initial.table = *table;
    return evtest_kit_refold(&kit) == EVTEST_OK && evtest_kit_start(&kit, 2, time_us) == EVTEST_OK;
}

evtest_kit *switches_bench_kit(void) {
    return &kit;
}

const switches_book *switches_bench_book(void) {
    return &bench_state.book;
}

switches_set switches_bench_order(uint8_t state, uint64_t customer, uint32_t value) {
    return (switches_set){.question = SWITCHES_BENCH_QUESTION, .customer = customer, .set_by = SWITCHES_BENCH_SETTER,
                          .value = value, .state = state};
}

evtest_rc switches_bench_send(const switches_set *event, const char *name, int64_t time_us) {
    unsigned char payload[sizeof *event + SWITCHES_NAME_MOST] = {0};
    evtest_event record = {.kind = SWITCHES_SHOP_SET, .payload = payload, .time_us = time_us};
    switches_set named = *event;
    uint16_t bytes = 0;
    while (bytes < SWITCHES_NAME_MOST && name[bytes] != '\0') bytes++;
    named.name_bytes = bytes;
    memcpy(payload, &named, sizeof named);
    memcpy(payload + sizeof named, name, bytes);
    record.len = bytes;
    record.len += SWITCHES_SET_BYTES;
    return evtest_kit_step(&kit, &record);
}

evtest_rc switches_bench_set_with(const switches_set *event, const char *name, int64_t time_us) {
    const switches_entry *entry = switches_find(&bench_state.book, core_str_from_cstr(name));
    switches_set informed = *event;
    informed.after_order = entry != NULL ? entry->order : 0;
    return switches_bench_send(&informed, name, time_us);
}

bool switches_bench_set(const char *name, uint8_t state, uint64_t customer, uint32_t value) {
    switches_set event = switches_bench_order(state, customer, value);
    uint32_t refused = bench_state.book.refused;
    return switches_bench_set_with(&event, name, switches_bench_t0) == EVTEST_OK && bench_state.book.refused == refused;
}

bool switches_bench_on(const char *name, uint64_t customer) {
    relroute_known known = {.customer = customer};
    return switches_on(&bench_state.book, core_str_from_cstr(name), &known);
}

evtest_rc switches_bench_step(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = switches_bench_t0};
    return evtest_kit_step(&kit, &event);
}

static bool answer(uint16_t kind, void *event, uint32_t bytes) {
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        if (!evtest_output(&kit.bench, index, &head, &payload) || head.kind != kind || head.len != bytes) continue;
        memcpy(event, payload, bytes);
        return true;
    }
    return false;
}

uint64_t switches_bench_place_order(uint64_t customer) {
    switches_shop_ordered event = {.customer = customer};
    uint64_t order = evtest_next_seq(&kit.bench);
    return switches_bench_step(SWITCHES_SHOP_ORDERED, &event, sizeof event) == EVTEST_OK ? order : 0;
}

uint32_t switches_bench_priced(void) {
    switches_shop_priced priced = {0};
    return answer(SWITCHES_SHOP_PRICED, &priced, sizeof priced) ? priced.cents : 0;
}

uint32_t switches_bench_pay(uint64_t order) {
    switches_shop_paid event = {.order = order};
    switches_shop_charged charged = {0};
    if (switches_bench_step(SWITCHES_SHOP_PAID, &event, sizeof event) != EVTEST_OK) return 0;
    return answer(SWITCHES_SHOP_CHARGED, &charged, sizeof charged) && charged.order == order ? charged.cents : 0;
}
