#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/money/books/view_match/tests/view_match_model.h"

typedef struct pick_t {
    rules_item item;
    rules_plan plan;
    planner_outcome outcome;
    bool fits;
    uint8_t reserved[3];
} pick_t;

static rules_inputs inputs_of(const model_state *state) {
    rules_inputs inputs = {.book = state->book, .matches = state->matches, .ledger = state->ledger,
                           .invoices = state->invoices, .bank = state->bank, .draft = NULL};
    return inputs;
}

static pick_t scratch_pick;

static bool pick_of(const model_state *state, core_str_t tail, uint32_t index, pick_t *pick) {
    rules_inputs inputs = inputs_of(state);
    uint32_t item_word = 0;
    uint32_t outcome_word = 0;
    if (!planner_apply_line(tail, index, &item_word, &outcome_word)) return false;
    pick->outcome = planner_outcome_of(outcome_word);
    if (!planner_item_of(state->book, item_word, &pick->item)) return false;
    pick->fits = rules_plan_of(&inputs, &pick->item, &pick->item.candidates[0], &pick->plan);
    return true;
}

static bool made(const pick_t *pick) {
    return pick->outcome.failure == PLANNER_FAIL_NONE;
}

static bool not_made(const pick_t *pick) {
    return pick->outcome.failure != PLANNER_FAIL_NONE && pick->outcome.failure != PLANNER_FAIL_SKIPPED;
}

static uint32_t invoices_paid(const money_invoices_slice *invoices, uint8_t paid_by, uint32_t reference) {
    uint32_t count = 0;
    for (uint32_t place = 0; reference != 0u && place < invoices->n_records; place++) {
        if (invoices->records[place].paid_by == paid_by && invoices->records[place].paid_ref == reference) count++;
    }
    return count;
}

static uint32_t invoices_wanted(const money_invoices_slice *invoices, const rules_item *item) {
    const rules_candidate *candidate = &item->candidates[0];
    if (candidate->kind == BOOKS_MEMBER_REQUEST) return invoices_paid(invoices, INVOICES_PAID_BY_REQUEST, candidate->refs[0]);
    return candidate->rule == RULES_LINKED_INVOICES ? invoices_paid(invoices, INVOICES_PAID_BY_LEDGER, item->item) : 0u;
}

static void left_out_text(const money_invoices_slice *invoices, const pick_t *pick) {
    uint32_t left = invoices_wanted(invoices, &pick->item);
    for (uint32_t member = 0; member < pick->plan.count && member < RULES_PLAN_MAX; member++) {
        if (left > 0u && pick->plan.members[member].kind == BOOKS_MEMBER_INVOICE) left--;
    }
    if (left == 0u) return;
    match_model_put(", ");
    match_model_count(left, "more invoice", "more invoices");
}

static void plan_items(const model_state *state, const pick_t *pick) {
    model_why why = {pick->plan.reason, pick->plan.undocumented, pick->plan.night, 0};
    const rules_candidate *candidate = &pick->item.candidates[0];
    for (uint32_t member = 0; member < pick->plan.count && member < RULES_PLAN_MAX; member++) {
        if (member > 0u) match_model_put(", ");
        model_listed(state, &pick->plan.members[member], &why);
    }
    if (pick->fits) return;
    if (candidate->kind == BOOKS_MEMBER_REQUEST) {
        match_model_put(", ");
        model_item(candidate->kind, candidate->refs[0]);
    }
    left_out_text(state->invoices, pick);
}

typedef struct apply_counts {
    uint32_t made;
    uint32_t failed;
} apply_counts;

static apply_counts count_apply_picks(const model_state *state, const books_answered *answered, const model_call *call) {
    apply_counts counts = {0, 0};
    pick_t *pick = &scratch_pick;
    core_str_t tail = {(const char *)call->tail, call->tail_bytes};
    for (uint32_t index = 0; index < answered->item; index++) {
        if (!pick_of(state, tail, index, pick)) continue;
        if (made(pick)) counts.made++;
        if (not_made(pick)) counts.failed++;
    }
    return counts;
}

static void head_text(const model_state *state, const books_answered *answered, const model_call *call) {
    apply_counts counts = count_apply_picks(state, answered, call);
    match_model_put(answered->count == 0u ? "No certain suggestions for " : "Applied certain suggestions for ");
    match_model_month(answered->month_day);
    model_of_label(state->book, answered->account);
    if (answered->count == 0u) {
        match_model_put(".\n");
        return;
    }
    match_model_put(": ");
    match_model_count(counts.made, "match", "matches");
    match_model_put(" made, ");
    match_model_u64(counts.failed);
    match_model_put(" not made.\n");
}

typedef struct day_facts {
    int32_t first_day;
    const recon_match *held;
} day_facts;

static day_facts facts_of(const model_state *state, const pick_t *pick) {
    rules_inputs inputs = inputs_of(state);
    day_facts facts = {0, pick->outcome.match == 0u ? NULL : recon_match_of(state->matches, pick->outcome.match)};
    for (uint32_t member = 0; member < pick->plan.count && member < RULES_PLAN_MAX; member++) {
        if (!rules_is_money(pick->plan.members[member].kind)) continue;
        facts.first_day = rules_money_day(&inputs, pick->plan.members[member].kind, pick->plan.members[member].ref);
        break;
    }
    return facts;
}

static void member_fields(const model_state *state, const pick_t *pick, const day_facts *facts, model_failure *failure) {
    rules_inputs inputs = inputs_of(state);
    const books_match_member *member;
    failure->day = facts->held != NULL ? facts->held->month_day : facts->first_day;
    if (pick->outcome.member >= failure->members) return;
    member = &pick->plan.members[pick->outcome.member];
    failure->member_kind = member->kind;
    failure->member_ref = member->ref;
    if (failure->kind == PLANNER_FAIL_HELD) failure->match = rules_first_match_of(&inputs, member->kind, member->ref);
    if (failure->kind == PLANNER_FAIL_OVER) failure->open = model_magnitude(rules_open(&inputs, member->kind, member->ref));
    if (rules_is_money(member->kind)) failure->day = rules_money_day(&inputs, member->kind, member->ref);
}

static void sum_fields(const rules_inputs *inputs, const rules_plan *plan, model_failure *failure) {
    if (rules_money_sum(inputs, plan, &failure->money) && rules_explained_sum(inputs, plan, &failure->explained)) return;
    failure->money = 0;
    failure->explained = 0;
}

static void failure_words(const model_state *state, const pick_t *pick) {
    rules_inputs inputs = inputs_of(state);
    const planner_outcome *outcome = &pick->outcome;
    day_facts facts = facts_of(state, pick);
    model_failure failure;
    memset(&failure, 0, sizeof failure);
    failure.kind = outcome->failure;
    failure.plan_reason = pick->plan.reason;
    failure.match = outcome->match;
    failure.members = pick->plan.count < RULES_PLAN_MAX ? pick->plan.count : RULES_PLAN_MAX;
    if (outcome->failure == PLANNER_FAIL_REJECTED) failure.reject = core_at_most_u8(outcome->aux, UINT8_MAX);
    if (facts.held != NULL) failure.held = facts.held->n_members;
    member_fields(state, pick, &facts, &failure);
    sum_fields(&inputs, &pick->plan, &failure);
    failure.match_day = facts.held != NULL ? facts.held->month_day : facts.first_day;
    model_failure_words(&failure);
}

static void rule_text(const model_state *state, const pick_t *pick) {
    rules_inputs inputs = inputs_of(state);
    core_str_t words = rules_words(&inputs, &pick->item, &pick->item.candidates[0]);
    match_model_put("R");
    match_model_u64(pick->item.candidates[0].rule);
    match_model_put(" ");
    model_put_bytes(words.ptr, words.len);
}

static void made_line(const model_state *state, const pick_t *pick) {
    match_model_put("Match ");
    match_model_u64(pick->outcome.match);
    match_model_put(": ");
    model_match_items(state, pick->outcome.match);
    match_model_put(" (");
    rule_text(state, pick);
    match_model_put(")\n");
}

static void not_made_line(const model_state *state, const pick_t *pick) {
    match_model_put("Not made: ");
    plan_items(state, pick);
    match_model_put(": ");
    if (!pick->fits) {
        match_model_put("it needs more than the 32 items that one match can hold");
    } else {
        failure_words(state, pick);
    }
    match_model_put(".\n");
}

static void pass_pick_text(const model_state *state, const pick_t *pick, int pass) {
    if (pass == 1 && not_made(pick)) not_made_line(state, pick);
    if (!made(pick)) return;
    if (pass == 0) made_line(state, pick);
    if (pass == 2) model_note(&pick->plan, pick->outcome.member, pick->outcome.note, pick->outcome.match);
    if (pass == 3) model_warning(&pick->plan, pick->outcome.member, pick->outcome.note, pick->outcome.code);
}

static void one_pass(const model_state *state, const model_call *call, int pass) {
    core_str_t tail = {(const char *)call->tail, call->tail_bytes};
    pick_t *pick = &scratch_pick;
    for (uint32_t index = 0; index < call->answered->item; index++) {
        if (pick_of(state, tail, index, pick)) pass_pick_text(state, pick, pass);
    }
}

static bool all_open(const model_state *state, int32_t month, recon_open *open) {
    rules_inputs inputs = inputs_of(state);
    if (!recon_open_cash(state->matches, state->ledger, month, open)) return false;
    for (uint32_t line = 1; line <= state->book->n_lines && line <= BOOKS_LINES_MAX; line++) {
        recon_line facts = rules_line_facts(&inputs, line);
        if (!recon_open_line(state->matches, &facts, open)) return false;
    }
    return true;
}

static void put_open_totals(const recon_open *open) {
    match_model_put(": ");
    match_model_count(open->lines, "bank line", "bank lines");
    match_model_put(", ");
    model_eur(open->lines_cents);
    match_model_put("; ");
    match_model_count(open->entries, "cash entry", "cash entries");
    match_model_put(", ");
    model_eur(open->entries_cents);
    match_model_put(".\n");
}

static void still_open(const model_state *state, int32_t month) {
    recon_open open;
    bool added = all_open(state, month, &open);
    match_model_put("Still unmatched in ");
    match_model_month(month);
    if (!added) {
        match_model_put(": could not be added up.\n");
        return;
    }
    put_open_totals(&open);
}

void match_model_apply(const model_state *state, const model_call *call) {
    const books_answered *answered = call->answered;
    head_text(state, answered, call);
    for (int pass = 0; pass < 4; pass++) one_pass(state, call, pass);
    still_open(state, answered->month_day);
    if (answered->item >= answered->count) return;
    match_model_count((uint64_t)answered->count - answered->item, "more certain suggestion", "more certain suggestions");
    match_model_put("; call again for the rest.\n");
}

void model_apply_closed(const books_answered *answered) {
    match_model_put("Refused: ");
    match_model_month(answered->month_day);
    match_model_put(" is closed; reopen it first. Nothing changed.\n");
}
