#ifndef SYSTEMS_DEMO_SHOP_SYSTEM_TESTS_SHOP_KIT_H
#define SYSTEMS_DEMO_SHOP_SYSTEM_TESTS_SHOP_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_shop/system/shop_system.h"
#include "systems/demo_shop/till/catalog/till_catalog.h"
#include "systems/demo_shop/till/orders/orders.h"
#include "systems/demo_shop/till/payments/payments.h"

enum { SHOP_KIT_KINDS = 19, SHOP_KIT_TEXT_BYTES = 256 };

typedef struct shop_kit_seen {
    uint32_t count[SHOP_KIT_KINDS];
    uint32_t pay_requests;
    uint32_t ask_requests;
    till_answer answer;
    till_payment_ended ended;
    outcall_request request;
    char text[SHOP_KIT_TEXT_BYTES];
} shop_kit_seen;

void shop_kit_open(void);
__attribute__((warn_unused_result)) evtest_kit *shop_kit_get(void);
__attribute__((warn_unused_result)) const shop_kit_seen *shop_kit_look(void);
__attribute__((warn_unused_result)) uint32_t shop_kit_count(uint16_t kind);
__attribute__((warn_unused_result)) const orders_book *shop_kit_orders(void);
__attribute__((warn_unused_result)) const payments_book *shop_kit_payments(void);
__attribute__((warn_unused_result)) uint16_t shop_kit_state_of(uint32_t order, uint32_t payment);

__attribute__((warn_unused_result)) uint16_t shop_kit_ask(const till_ask *ask);
__attribute__((warn_unused_result)) uint32_t shop_kit_order(void);
__attribute__((warn_unused_result)) uint16_t shop_kit_add(uint32_t order, uint16_t good);
__attribute__((warn_unused_result)) uint16_t shop_kit_remove(uint32_t order, uint32_t line);
__attribute__((warn_unused_result)) uint16_t shop_kit_pay(uint32_t order, uint32_t cents);
__attribute__((warn_unused_result)) uint16_t shop_kit_back(uint32_t order, uint32_t payment);
__attribute__((warn_unused_result)) uint16_t shop_kit_close(uint32_t order);

void shop_kit_tick(uint32_t missed);
void shop_kit_ticks(uint32_t count);
void shop_kit_answer(uint16_t status);
void shop_kit_driver(uint8_t outcome, uint8_t exchanged);
void shop_kit_start(void);
void shop_kit_paid(uint32_t order, uint32_t cents);
void shop_kit_fold(uint16_t kind, const void *payload, uint32_t bytes);

#endif
