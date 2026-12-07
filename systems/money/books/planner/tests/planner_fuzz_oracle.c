#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/planner/tests/planner_fuzz.h"

enum { ORACLE_STEPS = 5 };

static const uint8_t oracle_steps[ORACLE_STEPS] = {PLANNER_FAIL_CLOSED, PLANNER_FAIL_HELD, PLANNER_FAIL_VOIDED,
                                                   PLANNER_FAIL_UNUSABLE, PLANNER_FAIL_OVER};

static rules_inputs oracle_reads(void) {
    rules_inputs reads = {.book = scene_book(), .matches = scene_matches(), .ledger = scene_ledger(),
                          .invoices = scene_invoices(), .bank = scene_bank(), .draft = NULL};
    return reads;
}

int64_t oracle_open(uint8_t kind, uint32_t ref) {
    rules_inputs reads = oracle_reads();
    return rules_open(&reads, kind, ref);
}

static uint32_t oracle_used(const rules_plan *plan) {
    return plan->count < RULES_PLAN_MAX ? plan->count : RULES_PLAN_MAX;
}

static oracle_failure oracle_fail(uint8_t kind, uint32_t member) {
    oracle_failure failure = {.kind = kind, .member = member};
    return failure;
}

static int64_t oracle_magnitude(int64_t value) {
    if (value == INT64_MIN) return INT64_MAX;
    return value < 0 ? -value : value;
}

static int64_t oracle_base(const rules_inputs *reads, uint8_t kind, uint32_t ref) {
    const money_bank_request *request;
    uint32_t invoice = 0;
    if (kind == BOOKS_MEMBER_LINE) return rules_line_euro(reads, ref);
    if (kind == BOOKS_MEMBER_CASH) return rules_cash_signed(reads, ref);
    if (kind == BOOKS_MEMBER_INVOICE) return money_invoices_gross_cents(reads->invoices, ref);
    if (kind != BOOKS_MEMBER_REQUEST) return 0;
    request = money_bank_request_of(reads->bank, ref);
    if (request == NULL || money_invoices_of_request(reads->invoices, ref, &invoice, 1) != 0u) return 0;
    return request->amount_cents;
}

static bool oracle_corrections_only(const rules_inputs *reads, const rules_plan *plan) {
    for (uint32_t member = 0; member < oracle_used(plan); member++) {
        const money_ledger_shared_record *entry = NULL;
        uint8_t kind = plan->members[member].kind;
        if (!rules_is_money(kind)) continue;
        if (kind == BOOKS_MEMBER_CASH) entry = money_ledger_shared_entry(reads->ledger, plan->members[member].ref);
        if (entry == NULL || entry->kind != LEDGER_SHARED_KIND_CORRECTION) return false;
    }
    return true;
}

static bool oracle_invoice_usable(const rules_inputs *reads, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
    if (record == NULL || money_invoices_state_of(reads->invoices, invoice) != INVOICES_READ) return false;
    return record->kind != INVOICES_KIND_PROFORMA && money_invoices_gross_cents(reads->invoices, invoice) != 0;
}

static uint8_t oracle_request_usable(const rules_inputs *reads, uint32_t request) {
    int32_t paid_day = 0;
    money_bank_request_status status = money_bank_request_state(reads->bank, request, &paid_day);
    return status == MONEY_BANK_REQUESTED || status == MONEY_BANK_PAID ? PLANNER_FAIL_NONE : PLANNER_FAIL_CANCELLED;
}

static uint8_t oracle_usable(const rules_inputs *reads, const rules_plan *plan, uint32_t member) {
    uint8_t kind = plan->members[member].kind;
    uint32_t ref = plan->members[member].ref;
    if (kind == BOOKS_MEMBER_LINE || kind == BOOKS_MEMBER_CASH) {
        return oracle_base(reads, kind, ref) != 0 ? PLANNER_FAIL_NONE : PLANNER_FAIL_UNUSABLE;
    }
    if (kind == BOOKS_MEMBER_INVOICE) return oracle_invoice_usable(reads, ref) ? PLANNER_FAIL_NONE : PLANNER_FAIL_UNUSABLE;
    if (kind == BOOKS_MEMBER_REQUEST) return oracle_request_usable(reads, ref);
    if (plan->reason != BOOKS_REASON_COUNT_DIFFERENCE || oracle_corrections_only(reads, plan)) return PLANNER_FAIL_NONE;
    return PLANNER_FAIL_UNUSABLE;
}

static uint8_t oracle_sign(const rules_inputs *reads, const rules_plan *plan, uint32_t member) {
    int64_t allocation = 0, sign = rules_reason_sign(plan->reason);
    if (!rules_allocation(reads, plan, member, &allocation)) return PLANNER_FAIL_NONE;
    return (sign > 0 && allocation < 0) || (sign < 0 && allocation > 0) ? PLANNER_FAIL_SIGN : PLANNER_FAIL_NONE;
}

static uint8_t oracle_over(const rules_inputs *reads, const rules_plan *plan, uint32_t member) {
    uint8_t kind = plan->members[member].kind;
    int64_t given = 0, open;
    if (kind == BOOKS_MEMBER_REASON) return oracle_sign(reads, plan, member);
    if (!rules_given(plan, member, &given)) return PLANNER_FAIL_NONE;
    open = rules_open(reads, kind, plan->members[member].ref);
    if (kind == BOOKS_MEMBER_REQUEST && open == 0) return PLANNER_FAIL_NONE;
    return given > oracle_magnitude(open) ? PLANNER_FAIL_OVER : PLANNER_FAIL_NONE;
}

static uint8_t oracle_state(const rules_inputs *reads, const rules_plan *plan, uint32_t member, uint8_t step) {
    uint8_t kind = plan->members[member].kind;
    uint32_t ref = plan->members[member].ref;
    bool money = rules_is_money(kind);
    if (step == PLANNER_FAIL_CLOSED) {
        return money && monthend_month_closed(scene_months(), rules_money_day(reads, kind, ref)) ? step : PLANNER_FAIL_NONE;
    }
    if (step == PLANNER_FAIL_HELD) {
        return oracle_base(reads, kind, ref) != 0 && rules_open(reads, kind, ref) == 0 ? step : PLANNER_FAIL_NONE;
    }
    if (step == PLANNER_FAIL_VOIDED) return rules_voided(reads, kind, ref) ? step : PLANNER_FAIL_NONE;
    if (step == PLANNER_FAIL_UNUSABLE) return oracle_usable(reads, plan, member);
    return oracle_over(reads, plan, member);
}

static oracle_failure oracle_members(const rules_inputs *reads, const rules_plan *plan) {
    for (uint32_t step = 0; step < ORACLE_STEPS; step++) {
        for (uint32_t member = 0; member < oracle_used(plan); member++) {
            uint8_t found = oracle_state(reads, plan, member, oracle_steps[step]);
            if (found != PLANNER_FAIL_NONE) return oracle_fail(found, member);
        }
    }
    return oracle_fail(PLANNER_FAIL_NONE, 0);
}

int32_t oracle_month(const rules_plan *plan) {
    rules_inputs reads = oracle_reads();
    for (uint32_t member = 0; member < oracle_used(plan); member++) {
        const books_match_member *held = &plan->members[member];
        if (rules_is_money(held->kind)) return eutime_month_first(rules_money_day(&reads, held->kind, held->ref));
    }
    return 0;
}

static oracle_failure oracle_span(const rules_inputs *reads, const rules_plan *plan) {
    int32_t month = oracle_month(plan);
    for (uint32_t member = 0; member < oracle_used(plan); member++) {
        const books_match_member *held = &plan->members[member];
        int32_t own;
        if (!rules_is_money(held->kind)) continue;
        own = eutime_month_first(rules_money_day(reads, held->kind, held->ref));
        if (own != month && own != eutime_month_next(month)) return oracle_fail(PLANNER_FAIL_SPAN, member);
    }
    return oracle_fail(PLANNER_FAIL_NONE, 0);
}

static bool oracle_balanced(const rules_inputs *reads, const rules_plan *plan) {
    int64_t money = 0, explained = 0;
    if (!rules_money_sum(reads, plan, &money) || !rules_explained_sum(reads, plan, &explained)) return false;
    if ((explained > 0 && money > INT64_MAX - explained) || (explained < 0 && money < INT64_MIN - explained)) return false;
    return money + explained == 0;
}

static oracle_failure oracle_balance(const rules_inputs *reads, const rules_plan *plan) {
    int64_t allocation = 0;
    for (uint32_t member = 0; member < oracle_used(plan); member++) {
        if (plan->members[member].kind != BOOKS_MEMBER_REASON) continue;
        if (!rules_allocation(reads, plan, member, &allocation)) return oracle_fail(PLANNER_FAIL_UNBALANCED, 0);
        if (allocation == 0) return oracle_fail(PLANNER_FAIL_NOTHING_TO_BALANCE, member);
    }
    return oracle_fail(oracle_balanced(reads, plan) ? PLANNER_FAIL_NONE : PLANNER_FAIL_UNBALANCED, 0);
}

static oracle_failure oracle_needs(const rules_plan *plan, uint8_t note_len) {
    bool shift_pay = plan->reason == BOOKS_REASON_UNDOCUMENTED && plan->undocumented == BOOKS_UNDOCUMENTED_SHIFT_PAY;
    if ((plan->reason == BOOKS_REASON_CARD_INCOME || shift_pay) && plan->night == 0) return oracle_fail(PLANNER_FAIL_NIGHT, 0);
    if (shift_pay && plan->payee == 0u) return oracle_fail(PLANNER_FAIL_PAYEE, 0);
    if (plan->reason == BOOKS_REASON_OTHER && note_len == 0u) return oracle_fail(PLANNER_FAIL_NOTE, 0);
    return oracle_fail(PLANNER_FAIL_NONE, 0);
}

oracle_failure oracle_check(const rules_plan *plan, uint8_t note_len) {
    rules_inputs reads = oracle_reads();
    oracle_failure failure = oracle_members(&reads, plan);
    if (failure.kind == PLANNER_FAIL_NONE) failure = oracle_span(&reads, plan);
    if (failure.kind == PLANNER_FAIL_NONE) failure = oracle_balance(&reads, plan);
    if (failure.kind == PLANNER_FAIL_NONE) failure = oracle_needs(plan, note_len);
    return failure;
}

static void oracle_plan_of(const books_match *event, const unsigned char *tail, rules_plan *plan) {
    rules_plan_clear(plan);
    plan->reason = event->reason;
    plan->undocumented = event->undocumented;
    plan->night = event->night;
    plan->payee = event->payee;
    for (uint32_t member = 0; member < event->member_count && plan->count < RULES_PLAN_MAX; member++) {
        memcpy(&plan->members[plan->count], tail + (size_t)member * sizeof(books_match_member), sizeof(books_match_member));
        plan->count++;
    }
    if (event->reason == 0u || plan->count >= RULES_PLAN_MAX) return;
    memset(&plan->members[plan->count], 0, sizeof plan->members[0]);
    plan->members[plan->count].kind = BOOKS_MEMBER_REASON;
    plan->members[plan->count].amount_cents = event->reason_cents_given != 0u ? event->reason_cents : 0;
    plan->members[plan->count].amount_given = event->reason_cents_given;
    plan->count++;
}

static void oracle_each_plan(const rules_plan *whole, uint32_t position, rules_plan *plan) {
    uint32_t seen = 0;
    *plan = *whole;
    plan->count = 0;
    for (uint32_t member = 0; member < oracle_used(whole); member++) {
        if (!rules_is_money(whole->members[member].kind)) continue;
        if (seen == position) plan->members[plan->count] = whole->members[member];
        if (seen == position) plan->count++;
        seen++;
    }
    for (uint32_t member = 0; member < oracle_used(whole); member++) {
        if (whole->members[member].kind != BOOKS_MEMBER_REASON || plan->count >= 2u) continue;
        plan->members[plan->count] = whole->members[member];
        plan->count++;
    }
}

static uint32_t oracle_money_count(const rules_plan *plan) {
    uint32_t count = 0;
    for (uint32_t member = 0; member < oracle_used(plan); member++) {
        if (rules_is_money(plan->members[member].kind)) count++;
    }
    return count;
}

oracle_failure oracle_expect(const books_match *event, const unsigned char *tail, oracle_case *expected) {
    rules_plan *whole = &expected->whole;
    oracle_failure failure = oracle_fail(PLANNER_FAIL_NONE, 0);
    oracle_plan_of(event, tail, whole);
    expected->plan = *whole;
    if (event->each == 0u) return oracle_check(whole, event->note_len);
    for (uint32_t position = 0; position < oracle_money_count(whole) && failure.kind == PLANNER_FAIL_NONE; position++) {
        oracle_each_plan(whole, position, &expected->plan);
        failure = oracle_check(&expected->plan, event->note_len);
    }
    return failure;
}

static bool oracle_unchecked(const books_answered *answered) {
    if (answered->outcome == BOOKS_OUTCOME_DONE || answered->outcome == BOOKS_OUTCOME_BROKEN) return true;
    return answered->refusal == PLANNER_FAIL_REJECTED || answered->refusal == PLANNER_FAIL_INCOMPLETE;
}

static int32_t oracle_day(int32_t day) {
    return day >= 0 && day <= BOOKS_DAY_MAX ? day : 0;
}

static void oracle_require_days(const books_answered *answered, const rules_plan *plan, const oracle_failure *failure) {
    rules_inputs reads = oracle_reads();
    const books_match_member *held = &plan->members[failure->member];
    bool money_member = failure->member < oracle_used(plan) && rules_is_money(held->kind);
    int32_t day = money_member ? rules_money_day(&reads, held->kind, held->ref) : oracle_month(plan);
    bool dated = failure->kind == PLANNER_FAIL_CLOSED || failure->kind == PLANNER_FAIL_SPAN;
    planner_fuzz_require(answered->month_day == (dated ? oracle_day(day) : 0));
    planner_fuzz_require(answered->from_day == (failure->kind == PLANNER_FAIL_SPAN ? oracle_day(oracle_month(plan)) : 0));
}

static void oracle_require_sums(const books_answered *answered, const rules_plan *plan) {
    rules_inputs reads = oracle_reads();
    int64_t money = 0, explained = 0;
    if (!rules_money_sum(&reads, plan, &money) || !rules_explained_sum(&reads, plan, &explained)) {
        money = 0;
        explained = 0;
    }
    planner_fuzz_require(answered->money_cents == money && answered->explained_cents == explained);
}

static void oracle_require_details(const books_answered *answered, const rules_plan *plan, const oracle_failure *failure) {
    rules_inputs reads = oracle_reads();
    const books_match_member *held = &plan->members[failure->member];
    oracle_require_days(answered, plan, failure);
    if (failure->kind == PLANNER_FAIL_OVER) {
        planner_fuzz_require(answered->amount_cents == oracle_magnitude(rules_open(&reads, held->kind, held->ref)));
    }
    if (failure->kind == PLANNER_FAIL_HELD) planner_fuzz_require(answered->match == rules_first_match_of(&reads, held->kind, held->ref));
    if (failure->kind == PLANNER_FAIL_UNBALANCED) oracle_require_sums(answered, plan);
}

void oracle_require(const books_match *event, const oracle_case *expected, const oracle_failure *failure) {
    const books_answered *answered = direct_answer();
    const rules_plan *plan = &expected->plan;
    if (failure->kind == PLANNER_FAIL_NONE) {
        planner_fuzz_require(oracle_unchecked(answered));
        return;
    }
    planner_fuzz_require(answered->outcome == BOOKS_OUTCOME_REFUSED && answered->refusal == failure->kind);
    planner_fuzz_require(answered->item == failure->member && answered->reason == event->reason);
    if (failure->member >= oracle_used(plan)) return;
    planner_fuzz_require(answered->subject == plan->members[failure->member].ref);
    planner_fuzz_require(answered->item_kind == (plan->members[failure->member].kind <= BOOKS_MEMBER_REASON ? plan->members[failure->member].kind : 0u));
    oracle_require_details(answered, plan, failure);
}
