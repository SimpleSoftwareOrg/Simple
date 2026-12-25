#include "lib/sim/tillsim/tests/tillsim_seller.h"

#include <stddef.h>

enum { PATIENCE_MS = 5000, LOOK_EVERY_MS = 3000, UNKNOWN_AFTER_MS = 30000, PERSON_COMES_MS = 90000, SECOND_MS = 1000, TIP_PRODUCT = 999 };

static void tell(tillsim_seller *seller, const tillsim_job *job, billbook_step *step, int64_t now_ms) {
    billbook_answer answer = BILLBOOK_DONE;
    step->bill = job->bill;
    step->attempt = job->attempt;
    step->time_s = now_ms / SECOND_MS;
    answer = billbook_apply(&seller->book, step).answer;
    if (answer == BILLBOOK_IN_DISPUTE || answer == BILLBOOK_SECOND_RECEIPT) seller->in_dispute++;
}

static void end_clearly(tillsim_seller *seller, tillsim_job *job, billbook_problem problem, int64_t now_ms) {
    billbook_step step = {.kind = BILLBOOK_TROUBLE, .choice = (uint8_t)problem};
    tell(seller, job, &step, now_ms);
    *job = (tillsim_job){0};
}

static bool next_line(const tillsim_seller *seller, tillsim_job *job, tillsim_call *call) {
    const billbook_bill *bill = billbook_find(&seller->book, job->bill);
    if (bill == NULL) return false;
    for (; job->next_line < bill->lines; job->next_line++) {
        const billbook_line *line = &bill->line[job->next_line];
        if (line->sold.reason != BILLSUM_SOLD || line->taken >= line->sold.pieces) continue;
        call->product = line->product;
        call->price_cents = line->sold.price_cents;
        call->pieces = (uint16_t)(line->sold.pieces - line->taken);
        call->percent_off = line->sold.percent_off;
        return true;
    }
    if (job->next_line > bill->lines || bill->tip_cents == 0) return false;
    *call = (tillsim_call){.act = TILLSIM_ADD, .sale = job->sale, .product = TIP_PRODUCT, .price_cents = (int32_t)bill->tip_cents, .pieces = 1};
    return true;
}

static void ask_next(tillsim_seller *seller, tillsim_job *job, int64_t now_ms) {
    tillsim_call call = {.act = TILLSIM_OPEN, .seller = 1, .sale = job->sale, .way = job->way};
    if (job->stage == TILLSIM_STAGE_OPEN) call.reference = billbook_reference(job->bill, job->attempt);
    if (job->stage == TILLSIM_STAGE_LINES) {
        call.act = TILLSIM_ADD;
        if (!next_line(seller, job, &call)) job->stage = TILLSIM_STAGE_SUM;
    }
    if (job->stage == TILLSIM_STAGE_SUM || job->stage == TILLSIM_STAGE_LOOK) call.act = TILLSIM_LOOK;
    if (job->stage == TILLSIM_STAGE_CLOSE) call.act = TILLSIM_CLOSE;
    job->call = tillsim_ask(&seller->till, now_ms, &call);
    job->asked_ms = now_ms;
    if (job->stage == TILLSIM_STAGE_CLOSE && job->call != 0) seller->closes_sent++;
    if (job->call == 0 && job->stage != TILLSIM_STAGE_LOOK) end_clearly(seller, job, BILLBOOK_NOT_SENT, now_ms);
}

static void hear_look(tillsim_seller *seller, tillsim_job *job, const tillsim_answer *answer, int64_t now_ms) {
    billbook_step step = {.kind = BILLBOOK_CLOSED, .cents = answer->total_cents, .printed_s = answer->printed_ms / SECOND_MS,
                          .receipt = answer->receipt, .fiscal_device = answer->fiscal_device};
    if (answer->result != TILLSIM_DONE) return;
    if (answer->state == TILLSIM_DELETED) {
        end_clearly(seller, job, BILLBOOK_NOT_SENT, now_ms);
        return;
    }
    if (answer->printed_ms == 0) return;
    tell(seller, job, &step, now_ms);
    if (answer->receipt != 0) *job = (tillsim_job){0};
}

static void hear(tillsim_seller *seller, tillsim_job *job, const tillsim_answer *answer, int64_t now_ms) {
    job->call = 0;
    if (job->stage == TILLSIM_STAGE_LOOK) {
        hear_look(seller, job, answer, now_ms);
        return;
    }
    if (answer->result != TILLSIM_DONE || (job->stage == TILLSIM_STAGE_SUM && answer->total_cents != job->due_cents)) {
        end_clearly(seller, job, BILLBOOK_REFUSED, now_ms);
        return;
    }
    if (job->stage == TILLSIM_STAGE_OPEN) job->sale = answer->sale;
    if (job->stage == TILLSIM_STAGE_LINES) {
        job->next_line++;
    } else {
        job->stage++;
    }
    if (job->stage != TILLSIM_STAGE_LOOK) ask_next(seller, job, now_ms);
}

static void wait_for_print(tillsim_seller *seller, tillsim_job *job, int64_t now_ms) {
    billbook_step step = {.kind = BILLBOOK_TROUBLE, .choice = BILLBOOK_UNKNOWN};
    const tillsim_sale *sale = tillsim_find(&seller->till, job->sale);
    if (now_ms - job->began_ms > UNKNOWN_AFTER_MS && !job->told_unknown) {
        job->told_unknown = true;
        tell(seller, job, &step, now_ms);
    }
    if (now_ms - job->began_ms > PERSON_COMES_MS && sale != NULL) {
        if (sale->hides_number) seller->till.sales[job->sale - 1].hides_number = false;
        if (sale->state == TILLSIM_TEMP) (void)tillsim_set_state(&seller->till, job->sale, TILLSIM_DELETED);
    }
    if (now_ms - job->asked_ms > LOOK_EVERY_MS) ask_next(seller, job, now_ms);
}

static void wait_on(tillsim_seller *seller, tillsim_job *job, int64_t now_ms) {
    if (job->stage == TILLSIM_STAGE_NONE) return;
    if (job->stage == TILLSIM_STAGE_LOOK) {
        wait_for_print(seller, job, now_ms);
        return;
    }
    if (now_ms - job->asked_ms <= PATIENCE_MS) return;
    if (job->stage != TILLSIM_STAGE_CLOSE) {
        end_clearly(seller, job, BILLBOOK_NOT_SENT, now_ms);
        return;
    }
    job->stage = TILLSIM_STAGE_LOOK;
    job->call = 0;
}

bool tillsim_seller_take(tillsim_seller *seller, uint32_t bill, int64_t now_ms) {
    const billbook_bill *found = billbook_find(&seller->book, bill);
    if (found == NULL) return false;
    for (uint32_t index = 0; index < TILLSIM_SELLER_JOBS; index++) {
        if (seller->jobs[index].stage != TILLSIM_STAGE_NONE) continue;
        seller->jobs[index] = (tillsim_job){.began_ms = now_ms, .due_cents = found->due_cents, .bill = bill, .attempt = found->attempt,
                                            .stage = TILLSIM_STAGE_OPEN, .way = found->way};
        ask_next(seller, &seller->jobs[index], now_ms);
        return true;
    }
    return false;
}

void tillsim_seller_tick(tillsim_seller *seller, int64_t now_ms) {
    tillsim_answer answer = {0};
    while (tillsim_take(&seller->till, now_ms, &answer)) {
        for (uint32_t index = 0; index < TILLSIM_SELLER_JOBS; index++) {
            tillsim_job *job = &seller->jobs[index];
            if (job->stage == TILLSIM_STAGE_NONE || job->call != answer.call) continue;
            hear(seller, job, &answer, now_ms);
            break;
        }
    }
    for (uint32_t index = 0; index < TILLSIM_SELLER_JOBS; index++) wait_on(seller, &seller->jobs[index], now_ms);
}
