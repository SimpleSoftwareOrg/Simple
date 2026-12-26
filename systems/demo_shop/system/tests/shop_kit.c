#include "systems/demo_shop/system/tests/shop_kit.h"

#include <stdlib.h>
#include <string.h>

enum { KIT_AREA_BYTES = SHOP_SYSTEM_STEP_BYTES, KIT_JOURNAL_BYTES = 8 * SHOP_SYSTEM_STEP_BYTES, KIT_SCRATCH_BYTES = 16384 };

static const int64_t kit_noon_us = 1767225600000000;
static const int64_t kit_second_us = 1000000;

static evtest_kit kit;
static shop_kit_seen seen;
static int64_t now_us;
static uint64_t starts;
static _Alignas(16) unsigned char area[KIT_AREA_BYTES];
static _Alignas(16) unsigned char scratch[KIT_SCRATCH_BYTES];
static _Alignas(16) unsigned char journal[KIT_JOURNAL_BYTES];

void shop_kit_open(void) {
    evwire_report report;
    evtest_config config = {.system_name = "shop", .subsystem = &shop_system.subsystems[0], .module = "till.orders",
                            .area = area, .area_bytes = sizeof area, .scratch = scratch, .scratch_bytes = sizeof scratch,
                            .system_number = SHOP_SYSTEM_NUMBER};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = SHOP_SYSTEM_STEP_BYTES,
                               .inputs = shop_system.inputs, .input_count = shop_system.input_count};
    memset(&seen, 0, sizeof seen);
    now_us = kit_noon_us;
    starts = 1;
    if (evtest_kit_open(&kit, &config, &extra, &report) != EVTEST_OK) abort();
}

evtest_kit *shop_kit_get(void) {
    return &kit;
}

const shop_kit_seen *shop_kit_look(void) {
    return &seen;
}

uint32_t shop_kit_count(uint16_t kind) {
    return seen.count[kind - TILL_ASK];
}

const orders_book *shop_kit_orders(void) {
    return evtest_state(&kit.bench, "till.orders", NULL);
}

const payments_book *shop_kit_payments(void) {
    return evtest_state(&kit.bench, "till.payments", NULL);
}

uint16_t shop_kit_state_of(uint32_t order, uint32_t payment) {
    const orders_order *found = orders_find(shop_kit_orders(), order);
    if (found == NULL) return 0;
    for (uint32_t place = 0; place < found->payment_count && place < ORDERS_PAYMENTS_MAX; place++) {
        if (found->payments[place].number == payment) return found->payments[place].state;
    }
    return 0;
}

static void take_request(const ev_head *head, const unsigned char *payload) {
    uint32_t bytes = head->len - OUTCALL_REQUEST_BYTES;
    if (head->len < OUTCALL_REQUEST_BYTES || bytes >= sizeof seen.text) abort();
    memcpy(&seen.request, payload, sizeof seen.request);
    memset(seen.text, 0, sizeof seen.text);
    memcpy(seen.text, payload + sizeof seen.request, bytes);
    if (seen.text[0] == 'P') seen.pay_requests++;
    else seen.ask_requests++;
}

static void take_outputs(void) {
    for (uint32_t index = 0; index < evtest_output_count(&kit.bench); index++) {
        const unsigned char *payload = NULL;
        ev_head head;
        if (!evtest_output(&kit.bench, index, &head, &payload)) abort();
        if (head.kind < TILL_ASK || head.kind >= TILL_ASK + SHOP_KIT_KINDS) abort();
        seen.count[head.kind - TILL_ASK]++;
        if (head.kind == TILL_ANSWER) memcpy(&seen.answer, payload, sizeof seen.answer);
        if (head.kind == TILL_PAYMENT_ENDED) memcpy(&seen.ended, payload, sizeof seen.ended);
        if (head.kind == TILL_OUTCALL_REQUEST) take_request(&head, payload);
    }
}

static void step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us};
    if (evtest_kit_step(&kit, &event) != EVTEST_OK) abort();
    take_outputs();
}

void shop_kit_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = now_us, .stored = true};
    if (evtest_kit_fold(&kit, &event) != EVTEST_OK) abort();
}

uint16_t shop_kit_ask(const till_ask *ask) {
    uint32_t before = shop_kit_count(TILL_ANSWER);
    step(TILL_ASK, ask, sizeof *ask);
    if (shop_kit_count(TILL_ANSWER) != before + 1u) abort();
    return seen.answer.outcome;
}

uint32_t shop_kit_order(void) {
    const till_ask ask = {.request = 1u, .act = TILL_ACT_OPEN};
    return shop_kit_ask(&ask) == TILL_OUTCOME_DONE ? seen.answer.order : 0u;
}

uint16_t shop_kit_add(uint32_t order, uint16_t good) {
    const till_ask ask = {.request = 2u, .order = order, .act = TILL_ACT_ADD, .good = good};
    return shop_kit_ask(&ask);
}

uint16_t shop_kit_remove(uint32_t order, uint32_t line) {
    const till_ask ask = {.request = 3u, .order = order, .line = line, .act = TILL_ACT_REMOVE};
    return shop_kit_ask(&ask);
}

uint16_t shop_kit_pay(uint32_t order, uint32_t cents) {
    const till_ask ask = {.request = 4u, .order = order, .cents = cents, .act = TILL_ACT_PAY};
    return shop_kit_ask(&ask);
}

uint16_t shop_kit_back(uint32_t order, uint32_t payment) {
    const till_ask ask = {.request = 5u, .order = order, .payment = payment, .act = TILL_ACT_BACK};
    return shop_kit_ask(&ask);
}

uint16_t shop_kit_close(uint32_t order) {
    const till_ask ask = {.request = 6u, .order = order, .act = TILL_ACT_CLOSE};
    return shop_kit_ask(&ask);
}

void shop_kit_tick(uint32_t missed) {
    const clock_tick tick = {.missed = missed};
    now_us += (missed + INT64_C(1)) * kit_second_us;
    step(TILL_CLOCK_TICK, &tick, sizeof tick);
}

void shop_kit_ticks(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) shop_kit_tick(0);
}

static void answered(const outcall_answered *event) {
    if (event->go_seq == 0u) abort();
    step(TILL_OUTCALL_ANSWERED, event, sizeof *event);
}

void shop_kit_answer(uint16_t status) {
    const outcall_answered event = {.go_seq = seen.request.go_seq, .status = status, .exchanged = 1u};
    answered(&event);
}

void shop_kit_driver(uint8_t outcome, uint8_t exchanged) {
    const outcall_answered event = {.go_seq = seen.request.go_seq, .outcome = outcome, .exchanged = exchanged};
    answered(&event);
}

void shop_kit_start(void) {
    starts++;
    if (evtest_kit_start(&kit, starts, now_us) != EVTEST_OK) abort();
    take_outputs();
}

void shop_kit_paid(uint32_t order, uint32_t cents) {
    if (shop_kit_pay(order, cents) != TILL_OUTCOME_DONE) abort();
    shop_kit_ticks(2);
    shop_kit_answer(200);
}
