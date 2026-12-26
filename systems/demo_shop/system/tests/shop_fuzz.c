#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/demo_shop/system/tests/shop_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_PRESET_BYTES = 8, FUZZ_PRESETS_MAX = 16, FUZZ_STEP_BYTES = 3, FUZZ_STEPS_MAX = 160, FUZZ_PAYMENTS = 256 };

typedef struct fuzz_marks {
    bool is_back[FUZZ_PAYMENTS];
    bool is_paid_for[FUZZ_PAYMENTS];
    uint32_t backs;
    uint32_t pay_requests;
} fuzz_marks;

static fuzz_marks marks;
static orders_book book_before;
static payments_book payments_before;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t extreme(uint8_t choice, uint8_t raw) {
    if (choice % 4u == 0u) return raw % 9u;
    if (choice % 4u == 1u) return UINT32_MAX - raw % 3u;
    if (choice % 4u == 2u) return TILL_CENTS_MAX - 1u + raw % 3u;
    return raw * UINT32_C(16843009);
}

static void preset_order(uint8_t kind, uint32_t first, uint32_t second, uint32_t third) {
    const till_order_opened opened = {.order = first, .forgets = second};
    const till_line_added added = {.order = first, .line = second, .good = third & UINT16_MAX};
    const till_line_removed removed = {.order = first, .line = second};
    const till_order_closed closed = {.order = first};
    if (kind == 0u) shop_kit_fold(TILL_ORDER_OPENED, &opened, sizeof opened);
    if (kind == 1u) shop_kit_fold(TILL_LINE_ADDED, &added, sizeof added);
    if (kind == 2u) shop_kit_fold(TILL_LINE_REMOVED, &removed, sizeof removed);
    if (kind == 3u) shop_kit_fold(TILL_ORDER_CLOSED, &closed, sizeof closed);
}

static void preset_payment(uint8_t kind, uint32_t first, uint32_t second, uint32_t third) {
    const till_payment_opened opened = {.payment = second, .order = first, .cents = third};
    const till_payment_unclear unclear = {.payment = second, .outcome = third & UINT16_MAX};
    const till_payment_ended ended = {.payment = second, .order = first, .cents = third, .result = third & UINT16_MAX};
    const till_money_back back = {.payment = second, .order = first, .cents = third};
    if (kind == 4u) shop_kit_fold(TILL_PAYMENT_OPENED, &opened, sizeof opened);
    if (kind == 5u) shop_kit_fold(TILL_PAYMENT_UNCLEAR, &unclear, sizeof unclear);
    if (kind == 6u) shop_kit_fold(TILL_PAYMENT_ENDED, &ended, sizeof ended);
    if (kind == 7u) shop_kit_fold(TILL_MONEY_BACK, &back, sizeof back);
}

static void preset(const uint8_t *bytes) {
    uint8_t kind = bytes[0] % 8u;
    uint32_t first = extreme(bytes[1], bytes[2]);
    uint32_t second = extreme(bytes[3], bytes[4]);
    uint32_t third = extreme(bytes[5], bytes[6]);
    preset_order(kind, first, second, third);
    preset_payment(kind, first, second, third);
}

static void ask(const uint8_t *bytes) {
    static const uint32_t cents[] = {0u, 1u, 45u, 1250u, 99800u, 99801u, TILL_CENTS_MAX, UINT32_MAX};
    const till_ask event = {.request = bytes[2], .order = bytes[1] % 8u, .line = bytes[2] % 24u, .payment = bytes[2],
                            .cents = cents[bytes[2] % 8u], .act = bytes[0] % 8u, .good = bytes[2] % 14u};
    (void)shop_kit_ask(&event);
}

static void outside(const uint8_t *bytes) {
    static const uint16_t statuses[] = {200u, 201u, 402u, 404u, 500u, 0u};
    static const uint32_t missed[] = {0u, 0u, 0u, 1u, 9u, 60u, 600u, UINT32_MAX};
    uint8_t choice = bytes[1] % 8u;
    if (choice < 5u) {
        shop_kit_tick(missed[bytes[2] % 8u]);
        return;
    }
    if (choice == 5u) {
        shop_kit_start();
        return;
    }
    if (shop_kit_look()->request.go_seq == 0u) return;
    if (choice == 6u) shop_kit_answer(statuses[bytes[2] % 6u]);
    else shop_kit_driver(1u + bytes[2] % 9u, (bytes[2] >> 4) & 1u);
}

static void check_orders(void) {
    const orders_book *book = shop_kit_orders();
    for (uint32_t place = 0; place < ORDERS_MAX; place++) {
        const orders_order *order = &book->orders[place];
        const orders_order *earlier = &book_before.orders[place];
        require(orders_held(order) <= orders_price(order));
        if (order->is_closed != 0u) {
            for (uint32_t index = 0; index < order->payment_count; index++) {
                require(order->payments[index].state != TILL_PAYMENT_STATE_OPEN);
            }
        }
        if (earlier->is_closed != 0u && earlier->number == order->number) {
            require(memcmp(earlier, order, sizeof *order) == 0);
        }
    }
    book_before = *book;
}

static void mark_back(void) {
    uint32_t payment = shop_kit_look()->answer.payment;
    if (shop_kit_count(TILL_MONEY_BACK) == marks.backs) return;
    marks.backs = shop_kit_count(TILL_MONEY_BACK);
    require(payment < FUZZ_PAYMENTS && !marks.is_back[payment]);
    marks.is_back[payment] = true;
}

static void mark_pay_request(void) {
    const char *number = strstr(shop_kit_look()->text, "payment=");
    unsigned long payment;
    if (shop_kit_look()->pay_requests == marks.pay_requests) return;
    require(shop_kit_look()->pay_requests == marks.pay_requests + 1u && number != NULL);
    marks.pay_requests++;
    payment = strtoul(number + strlen("payment="), NULL, 10);
    require(payment < FUZZ_PAYMENTS && !marks.is_paid_for[payment]);
    marks.is_paid_for[payment] = true;
}

static void check_refold(void) {
    book_before = *shop_kit_orders();
    payments_before = *shop_kit_payments();
    require(evtest_kit_refold(shop_kit_get()) == EVTEST_OK);
    require(memcmp(&book_before, shop_kit_orders(), sizeof book_before) == 0);
    require(memcmp(&payments_before, shop_kit_payments(), sizeof payments_before) == 0);
}

static void run_steps(const uint8_t *data, size_t size, bool is_clean) {
    for (size_t step = 0; step < FUZZ_STEPS_MAX && (step + 1u) * FUZZ_STEP_BYTES <= size; step++) {
        const uint8_t *bytes = data + step * FUZZ_STEP_BYTES;
        if ((bytes[0] & 8u) != 0u) outside(bytes);
        else ask(bytes);
        if (!is_clean) continue;
        check_orders();
        mark_back();
        mark_pay_request();
    }
    check_refold();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t presets;
    if (size < 1u) return 0;
    presets = data[0] % (FUZZ_PRESETS_MAX + 1u);
    data++;
    size--;
    if (presets * FUZZ_PRESET_BYTES > size) return 0;
    memset(&marks, 0, sizeof marks);
    memset(&book_before, 0, sizeof book_before);
    shop_kit_open();
    for (size_t index = 0; index < presets; index++) preset(data + index * FUZZ_PRESET_BYTES);
    run_steps(data + presets * FUZZ_PRESET_BYTES, size - presets * FUZZ_PRESET_BYTES, presets == 0u);
    return 0;
}
