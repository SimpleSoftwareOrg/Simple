#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/sim/tillsim/tests/tillsim_seller.h"

enum { NIGHTS = 40, STEPS = 1000, SEED = 5501, START_MS = 1000000000, ANY_FAULT = 12, SECOND_MS = 1000, SETTLING_S = 600, LAST_BILLS = 5 };

typedef struct tally {
    uint32_t printed;
    uint32_t closes;
    uint32_t faults[TILLSIM_FAULTS];
} tally;

static tillsim_seller g_seller;
static simrng_t g_random;
static int64_t g_now_ms;
static uint32_t g_press;
static tally g_tally;

static uint32_t pick(uint32_t below) {
    return (uint32_t)simrng_below(&g_random, below);
}

static billbook_step press(uint8_t kind) {
    uint32_t back = pick(LAST_BILLS);
    uint32_t last = g_seller.book.last_number;
    g_press++;
    return (billbook_step){.time_s = g_now_ms / SECOND_MS, .device = 1, .press = g_press, .person = 1, .bill = last > back ? last - back : 0,
                           .kind = kind};
}

static void sell(void) {
    billbook_step step = press(BILLBOOK_LINE);
    step.product = 1 + pick(40);
    step.line = (billsum_line){.price_cents = (int32_t)(1 + pick(1500)), .pieces = (uint16_t)(1 + pick(4))};
    if (pick(4) == 0) step.line.percent_off = (uint8_t)pick(60);
    if (pick(6) == 0) step.line = (billsum_line){.pieces = 1, .reason = (uint8_t)(1 + pick(4))};
    (void)billbook_apply(&g_seller.book, &step);
}

static void change(void) {
    billbook_step step = press(0);
    step.kind = BILLBOOK_TAKE_BACK;
    if (pick(2) == 0) step.kind = BILLBOOK_TIP;
    if (step.kind == BILLBOOK_TIP) step.cents = 50 * (int64_t)pick(6);
    if (step.kind == BILLBOOK_TAKE_BACK) {
        step.pieces = 1;
        step.line_index = (uint16_t)pick(4);
        step.choice = BILLBOOK_WRONG_ENTRY;
    }
    (void)billbook_apply(&g_seller.book, &step);
}

static void pay(void) {
    billbook_step step = press(BILLBOOK_PAY);
    const billbook_bill *bill = billbook_find(&g_seller.book, step.bill);
    uint32_t jobs = 0;
    for (uint32_t index = 0; index < TILLSIM_SELLER_JOBS; index++) jobs += g_seller.jobs[index].stage != TILLSIM_STAGE_NONE;
    if (bill == NULL || jobs == TILLSIM_SELLER_JOBS) return;
    step.choice = (uint8_t)(1 + pick(2));
    step.version = bill->version;
    step.cents = billbook_total(bill).due_cents;
    if (billbook_apply(&g_seller.book, &step).answer != BILLBOOK_DONE) return;
    (void)billbook_apply(&g_seller.book, &step);
    (void)tillsim_seller_take(&g_seller, step.bill, g_now_ms);
}

static void open_bill(void) {
    billbook_step step = press(BILLBOOK_OPEN);
    step.bill = 0;
    (void)billbook_apply(&g_seller.book, &step);
}

static void play(uint64_t seed) {
    memset(&g_seller, 0, sizeof g_seller);
    simrng_seed(&g_random, seed);
    tillsim_init(&g_seller.till, seed);
    for (uint32_t fault = 1; fault < TILLSIM_FAULTS; fault++) g_seller.till.one_in[fault] = 20 + pick(ANY_FAULT) * 10;
    g_seller.book.moment = BILLBOOK_AT_PAYMENT;
    g_now_ms = START_MS;
    g_press = 0;
    for (uint32_t count = 0; count < STEPS; count++) {
        uint32_t choice = pick(20);
        g_now_ms += pick(3000);
        if (choice < 9) sell();
        if (choice >= 9 && choice < 12) change();
        if (choice >= 12 && choice < 16) pay();
        if (choice >= 16) open_bill();
        tillsim_seller_tick(&g_seller, g_now_ms);
    }
    for (uint32_t second = 0; second < SETTLING_S; second++) {
        g_now_ms += SECOND_MS;
        tillsim_seller_tick(&g_seller, g_now_ms);
    }
}

static uint32_t receipts_that_do_not_fit(void) {
    uint32_t wrong = 0;
    for (uint32_t index = 0; index < g_seller.till.sale_count; index++) {
        const tillsim_sale *sale = &g_seller.till.sales[index];
        const billbook_head *head = billbook_printed(&g_seller.book, sale->reference / 100);
        if (sale->receipts > 1) wrong++;
        if (sale->receipts == 0) continue;
        if (head == NULL || head->receipt != sale->receipt || head->attempt != sale->reference % 100) {
            wrong++;
            continue;
        }
        if (head->turnover_cents + head->tip_cents != tillsim_total(&g_seller.till, sale)) wrong++;
    }
    return wrong;
}

static void check_night(ctest_t *test) {
    const billbook_sums *sums = &g_seller.book.sums;
    const tillsim_counts *counts = &g_seller.till.counts;
    CHECK_EQ_U64(test, sums->printed, counts->printed);
    CHECK_EQ_I64(test, sums->turnover_cents + sums->tip_cents[BILLBOOK_CARD] + sums->tip_cents[BILLBOOK_CASH], counts->printed_cents);
    CHECK_EQ_I64(test, sums->paid_cents[BILLBOOK_CARD], counts->charged_cents);
    CHECK_EQ_I64(test, sums->paid_cents[BILLBOOK_CASH], counts->printed_cents - counts->charged_cents);
    CHECK_EQ_U64(test, receipts_that_do_not_fit(), 0);
    CHECK_EQ_U64(test, g_seller.in_dispute, 0);
    CHECK_EQ_U64(test, billbook_unclear(&g_seller.book), 0);
    g_tally.printed += counts->printed;
    g_tally.closes += g_seller.closes_sent;
    for (uint32_t fault = 0; fault < TILLSIM_FAULTS; fault++) g_tally.faults[fault] += counts->faults[fault];
}

static void t_every_receipt_of_a_bad_night_is_one_bill_and_every_cent_agrees(ctest_t *test) {
    memset(&g_tally, 0, sizeof g_tally);
    for (uint32_t night = 0; night < NIGHTS; night++) {
        play(SEED + night);
        check_night(test);
    }
    fprintf(stderr, "receipts %" PRIu32 ", closes sent %" PRIu32 "\n", g_tally.printed, g_tally.closes);
    for (uint32_t fault = 1; fault < TILLSIM_FAULTS; fault++) CHECK(test, g_tally.faults[fault] > NIGHTS / 4);
    CHECK(test, g_tally.printed > NIGHTS * 10);
    CHECK(test, g_tally.closes > g_tally.printed);
}

CTEST_SUITE("tillsim_book", {"every_receipt_of_a_bad_night_is_one_bill_and_every_cent_agrees",
                             t_every_receipt_of_a_bad_night_is_one_bill_and_every_cent_agrees})
