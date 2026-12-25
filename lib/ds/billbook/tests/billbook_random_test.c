#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/billbook/tests/billbook_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { NIGHTS = 200, STEPS = 1000, SEED = 90421, DEVICES = 4, BILLS = STEPS + 1, BAG = 32, PRESSES = STEPS + 1 };
enum { MOST_LIVE = 6, ANY_KIND = 20, ONE_IN_THREE = 3, ONE_IN_FOUR = 4, ONE_IN_TEN = 10, LONGEST_WAIT_S = 30, LOOKBACK = 8 };

typedef struct shadow_line {
    int64_t price_cents;
    uint32_t pieces;
    uint32_t percent_off;
    uint32_t reason;
} shadow_line;

typedef struct shadow_bill {
    shadow_line line[BILLSUM_LINES];
    uint32_t lines;
    int64_t tip_cents;
    uint32_t receipts;
    bool ended_free;
    bool in_book;
} shadow_bill;

typedef struct shadow_sums {
    int64_t turnover_cents;
    int64_t tip_cents;
    uint32_t pieces[BILLSUM_REASONS];
    uint32_t bills;
} shadow_sums;

typedef struct night {
    simrng_t random;
    shadow_bill bills[BILLS];
    shadow_sums ended;
    billbook_step bag[BAG];
    uint32_t in_bag;
    uint32_t press[DEVICES];
    bool used[DEVICES][PRESSES];
    uint32_t last_bill;
    uint32_t receipt;
    uint32_t repeats;
    uint32_t wrong;
} night;

static night g_night;
static billbook g_before;

static uint32_t draw(uint32_t below) {
    return (uint32_t)simrng_below(&g_night.random, below);
}

static void expect(bool holds, const char *what) {
    if (holds) return;
    if (g_night.wrong == 0) fprintf(stderr, "not so: %s\n", what);
    g_night.wrong++;
}

static int64_t shadow_line_cents(const shadow_line *line) {
    int64_t hundredths = line->price_cents * line->pieces * (100 - line->percent_off);
    return hundredths / 100 + (hundredths % 100 >= 50 ? 1 : 0);
}

static shadow_sums shadow_total(const shadow_bill *bill) {
    shadow_sums sums = {.tip_cents = bill->tip_cents, .bills = 1};
    for (uint32_t index = 0; index < bill->lines; index++) {
        sums.turnover_cents += shadow_line_cents(&bill->line[index]);
        sums.pieces[bill->line[index].reason] += bill->line[index].pieces;
    }
    return sums;
}

static void end_shadow(shadow_bill *bill) {
    shadow_sums sums = shadow_total(bill);
    g_night.ended.turnover_cents += sums.turnover_cents;
    g_night.ended.tip_cents += sums.tip_cents;
    for (uint32_t reason = 0; reason < BILLSUM_REASONS; reason++) g_night.ended.pieces[reason] += sums.pieces[reason];
    g_night.ended.bills++;
    bill->in_book = true;
}

static void put_in_bag(const billbook_step *step) {
    if (g_night.in_bag >= BAG) return;
    g_night.bag[g_night.in_bag] = *step;
    g_night.in_bag++;
}

static void till_answers(const billbook_step *payment) {
    const billbook_bill *bill = billbook_find(&billbook_kit_book, payment->bill);
    billbook_step told = {.time_s = payment->time_s, .cents = payment->cents, .bill = payment->bill, .kind = BILLBOOK_TROUBLE};
    uint32_t fate = draw(ONE_IN_TEN);
    if (bill == NULL) return;
    told.attempt = bill->attempt;
    told.choice = fate < 2 ? BILLBOOK_REFUSED : BILLBOOK_NOT_SENT;
    if (fate >= ONE_IN_THREE) told.choice = BILLBOOK_UNKNOWN;
    if (fate < ONE_IN_THREE || fate % 2 == 0) put_in_bag(&told);
    if (fate < ONE_IN_THREE) return;
    told.kind = BILLBOOK_CLOSED;
    told.printed_s = payment->time_s + draw(LONGEST_WAIT_S);
    if (fate == ONE_IN_THREE) put_in_bag(&told);
    g_night.receipt++;
    told.receipt = g_night.receipt;
    told.fiscal_device = BILLBOOK_KIT_FISCAL;
    g_night.bills[payment->bill].receipts++;
    put_in_bag(&told);
}

static void shadow_fill(shadow_bill *bill, const billbook_step *step, uint32_t line_index) {
    if (step->kind == BILLBOOK_TIP) bill->tip_cents = step->cents;
    if (step->kind == BILLBOOK_TAKE_BACK) bill->line[line_index].pieces -= step->pieces;
    if (step->kind != BILLBOOK_LINE) return;
    expect(line_index == bill->lines, "a new line stands last");
    bill->line[bill->lines] = (shadow_line){.price_cents = step->line.price_cents, .pieces = step->line.pieces,
                                            .percent_off = step->line.percent_off, .reason = step->line.reason};
    bill->lines++;
}

static void shadow_done(const billbook_step *step, const billbook_result *result) {
    shadow_bill *bill = &g_night.bills[result->bill];
    if (step->kind == BILLBOOK_OPEN) {
        g_night.last_bill++;
        expect(result->bill == g_night.last_bill, "numbers run on by one");
        return;
    }
    if (step->kind == BILLBOOK_CLOSED && step->receipt != 0) end_shadow(bill);
    if (step->kind == BILLBOOK_PAY && step->choice == BILLBOOK_NOTHING) {
        bill->ended_free = true;
        end_shadow(bill);
    }
    if (step->kind == BILLBOOK_PAY && step->choice != BILLBOOK_NOTHING) till_answers(step);
    if (step->kind < BILLBOOK_PAY) shadow_fill(bill, step, result->line_index);
}

static bool adds_up(void) {
    const billbook_sums *sums = &billbook_kit_book.sums;
    int64_t tips = sums->tip_cents[BILLBOOK_CARD] + sums->tip_cents[BILLBOOK_CASH];
    int64_t paid = sums->paid_cents[BILLBOOK_CARD] + sums->paid_cents[BILLBOOK_CASH];
    return sums->turnover_cents == g_night.ended.turnover_cents && tips == g_night.ended.tip_cents && paid == sums->turnover_cents + tips &&
           sums->paid_cents[BILLBOOK_NOTHING] == 0 && sums->printed + sums->without_payment == g_night.ended.bills &&
           memcmp(sums->pieces, g_night.ended.pieces, sizeof sums->pieces) == 0;
}

static bool bill_adds_up(uint32_t number) {
    const billbook_bill *bill = billbook_find(&billbook_kit_book, number);
    shadow_sums wanted = shadow_total(&g_night.bills[number]);
    billsum_total total = {0};
    if (bill == NULL) return number == 0 || number > g_night.last_bill || g_night.bills[number].in_book;
    total = billbook_total(bill);
    return total.turnover_cents == wanted.turnover_cents && total.tip_cents == wanted.tip_cents &&
           total.due_cents == wanted.turnover_cents + wanted.tip_cents && memcmp(total.pieces, wanted.pieces, sizeof total.pieces) == 0;
}

static void deliver_again(const billbook_step *step) {
    bool looks = draw(LOOKBACK) == 0;
    billbook_answer answer = BILLBOOK_DONE;
    if (looks) g_before = billbook_kit_book;
    answer = billbook_apply(&billbook_kit_book, step).answer;
    g_night.repeats++;
    expect(answer == BILLBOOK_REPEATED || answer == BILLBOOK_PRESS_OLD, "a press that came before is a repeat");
    if (looks) expect(memcmp(&g_before, &billbook_kit_book, sizeof g_before) == 0, "a repeat changes no byte");
}

static void deliver(const billbook_step *step) {
    bool pressed = step->kind < BILLBOOK_CLOSED;
    billbook_result result = {0};
    if (pressed && g_night.used[step->device][step->press]) {
        deliver_again(step);
        return;
    }
    result = billbook_apply(&billbook_kit_book, step);
    if (pressed && result.answer != BILLBOOK_PRESS_OLD) g_night.used[step->device][step->press] = true;
    if (result.answer == BILLBOOK_DONE) shadow_done(step, &result);
    expect(result.answer != BILLBOOK_SECOND_RECEIPT && result.answer != BILLBOOK_IN_DISPUTE, "an honest till makes no dispute");
    expect(adds_up(), "sums of the book");
    expect(bill_adds_up(result.bill), "sum of the bill");
}

static void deliver_from_bag(uint32_t place) {
    billbook_step step = g_night.bag[place];
    bool comes_again = draw(ONE_IN_FOUR) == 0;
    if (!comes_again) {
        g_night.in_bag--;
        g_night.bag[place] = g_night.bag[g_night.in_bag];
    }
    step.time_s = billbook_kit_now_s;
    deliver(&step);
}

static billbook_step any_line(billbook_step step) {
    step.product = 1 + draw(40);
    step.line = (billsum_line){.pieces = (uint16_t)draw(5), .price_cents = (int32_t)draw(2000)};
    if (draw(ONE_IN_THREE) == 0) step.line.percent_off = (uint8_t)draw(100);
    if (draw(ONE_IN_FOUR) == 0) step.line = (billsum_line){.pieces = (uint16_t)draw(5), .reason = (uint8_t)draw(6)};
    return step;
}

static billbook_step any_payment(billbook_step step) {
    const billbook_bill *bill = billbook_find(&billbook_kit_book, step.bill);
    step.choice = (uint8_t)(1 + draw(2));
    if (bill == NULL) return step;
    step.version = bill->version;
    step.cents = billbook_total(bill).due_cents;
    if (step.cents == 0) step.choice = BILLBOOK_NOTHING;
    if (step.choice == BILLBOOK_CASH && draw(2) == 0) step.given_cents = step.cents + draw(5000);
    if (draw(ONE_IN_TEN) == 0) step.cents++;
    return step;
}

static billbook_step any_press(void) {
    uint32_t device = 1 + draw(DEVICES - 1);
    uint32_t back = draw(MOST_LIVE);
    uint32_t kind = draw(ANY_KIND);
    billbook_step step = {.time_s = billbook_kit_now_s, .device = device, .person = 1 + draw(ONE_IN_THREE), .kind = BILLBOOK_LINE};
    g_night.press[device]++;
    step.press = g_night.press[device];
    step.bill = g_night.last_bill > back ? g_night.last_bill - back : 0;
    if (kind >= 11) return any_line(step);
    if (kind >= 8) step.kind = BILLBOOK_OPEN;
    if (kind == 7) step.kind = BILLBOOK_TIP;
    if (kind >= 5 && kind < 7) step.kind = BILLBOOK_TAKE_BACK;
    if (step.kind == BILLBOOK_TIP) step.cents = draw(1000);
    if (step.kind == BILLBOOK_TAKE_BACK) {
        step.pieces = (uint16_t)draw(ONE_IN_THREE);
        step.line_index = (uint16_t)draw(LOOKBACK);
        step.choice = (uint8_t)draw(ONE_IN_FOUR);
    }
    if (kind >= 5) return step;
    step.kind = BILLBOOK_PAY;
    return any_payment(step);
}

static void book_one(void) {
    billbook_step step = {.time_s = billbook_kit_now_s, .kind = BILLBOOK_BOOKED};
    if (g_night.last_bill == 0) return;
    step.bill = 1 + draw(g_night.last_bill);
    deliver(&step);
}

static void play_step(void) {
    billbook_step step = any_press();
    billbook_kit_now_s += draw(LONGEST_WAIT_S);
    if (draw(ONE_IN_FOUR) != 0) deliver(&step);
    if (draw(ONE_IN_FOUR) == 0 && g_night.in_bag < BAG / 2) put_in_bag(&step);
    if (g_night.in_bag != 0 && draw(2) == 0) deliver_from_bag(draw(g_night.in_bag));
    if (draw(ONE_IN_TEN) == 0) book_one();
    while (g_night.in_bag > BAG - 8) deliver_from_bag(draw(g_night.in_bag));
}

static void play_night(uint64_t seed) {
    memset(&g_night, 0, sizeof g_night);
    simrng_seed(&g_night.random, seed);
    billbook_kit_begin();
    for (uint32_t count = 0; count < STEPS; count++) play_step();
    billbook_kit_now_s += BILLBOOK_KIT_START_S;
    for (uint32_t left = STEPS; left > 0 && g_night.in_bag != 0; left--) deliver_from_bag(draw(g_night.in_bag));
}

static void check_end(ctest_t *test) {
    uint32_t paid_wrong = 0;
    for (uint32_t number = 1; number <= g_night.last_bill; number++) {
        const shadow_bill *bill = &g_night.bills[number];
        if (bill->receipts > 1 || (bill->receipts == 1) != (bill->in_book && !bill->ended_free)) paid_wrong++;
        if (!bill_adds_up(number)) paid_wrong++;
    }
    CHECK_EQ_U64(test, g_night.in_bag, 0);
    CHECK_EQ_U64(test, g_night.wrong, 0);
    CHECK_EQ_U64(test, paid_wrong, 0);
    CHECK_EQ_U64(test, billbook_unclear(&billbook_kit_book), 0);
    CHECK_EQ_U64(test, billbook_kit_book.sums.printed, g_night.receipt);
}

static void t_after_any_1000_steps_with_repeats_and_losses_every_cent_adds_up(ctest_t *test) {
    uint32_t printed = 0;
    uint32_t repeats = 0;
    uint32_t free_ends = 0;
    for (uint32_t index = 0; index < NIGHTS; index++) {
        play_night(SEED + index);
        check_end(test);
        printed += billbook_kit_book.sums.printed;
        free_ends += billbook_kit_book.sums.without_payment;
        repeats += g_night.repeats;
    }
    fprintf(stderr, "printed %" PRIu32 ", ended without payment %" PRIu32 ", repeats %" PRIu32 "\n", printed, free_ends, repeats);
    CHECK(test, printed > 40 * NIGHTS);
    CHECK(test, free_ends > NIGHTS);
    CHECK(test, repeats > 100 * NIGHTS);
}

CTEST_SUITE("billbook_random", {"after_any_1000_steps_with_repeats_and_losses_every_cent_adds_up",
                                t_after_any_1000_steps_with_repeats_and_losses_every_cent_adds_up})
