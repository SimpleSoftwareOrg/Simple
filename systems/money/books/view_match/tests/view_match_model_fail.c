#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/money/books/view_match/tests/view_match_model.h"

static const char usable_words[] = " cannot take money (voided, not read, a proforma, no euro amount, or a cancelled request)";

static void fill_failure_held(const model_state *state, const books_answered *answered, model_failure *failure) {
    const recon_match *held = recon_match_of(state->matches, answered->match);
    if (held == NULL) return;
    failure->held = held->n_members;
    if (failure->match_day == 0) failure->match_day = held->month_day;
    if (answered->call.ticket.tool == 8u && failure->kind == PLANNER_FAIL_REJECTED) failure->day = held->month_day;
}

void model_failure_of(const model_state *state, const books_answered *answered, model_failure *failure) {
    memset(failure, 0, sizeof *failure);
    failure->kind = answered->refusal;
    failure->reject = core_at_most_u8(answered->reopens, UINT8_MAX);
    failure->member_kind = answered->item_kind;
    failure->plan_reason = answered->reason;
    failure->member_ref = answered->subject;
    failure->match = answered->match;
    failure->members = answered->count;
    failure->day = answered->month_day;
    failure->match_day = answered->from_day;
    failure->money = answered->money_cents;
    failure->explained = answered->explained_cents;
    failure->open = answered->amount_cents;
    fill_failure_held(state, answered, failure);
}

static void member_words(const model_failure *failure) {
    core_str_t name;
    if (failure->member_kind != BOOKS_MEMBER_REASON) {
        model_item(failure->member_kind, failure->member_ref);
        return;
    }
    name = recon_reason_name(failure->plan_reason);
    match_model_put("reason ");
    model_put_bytes(name.ptr, name.len);
}

static void closed_words(int32_t day) {
    match_model_month(day);
    match_model_put(" is closed; reopen it first");
}

static void span_words(const model_failure *failure) {
    member_words(failure);
    match_model_put(" is of ");
    match_model_month(failure->day);
    match_model_put(", not of the match's month ");
    match_model_month(failure->match_day);
    match_model_put(" or the next");
}

static void over_words(const model_failure *failure) {
    member_words(failure);
    match_model_put(" has only ");
    model_eur(failure->open);
    match_model_put(" open");
}

static void unbalanced_words(const model_failure *failure) {
    match_model_put("the match does not balance: money ");
    model_eur(failure->money);
    match_model_put(", explained ");
    model_eur(failure->explained);
    match_model_put(", difference ");
    model_eur(match_model_add(failure->money, failure->explained));
    match_model_put(". Give amounts, add a reason, or add the missing item");
}

static void needs_words(const model_failure *failure, const char *what) {
    core_str_t name = recon_reason_name(failure->plan_reason);
    match_model_put("reason ");
    model_put_bytes(name.ptr, name.len);
    match_model_put(what);
}

static const char *fixed_words(uint8_t reason) {
    switch (reason) {
    case BOOKS_RECON_REJECT_BAD_FIELD: return "the match is not valid (a field outside its limits)";
    case BOOKS_RECON_REJECT_FULL: return "the matches are full (16384 matches, 40960 items, or 255 matches on one item)";
    case BOOKS_RECON_REJECT_TEXTS_FULL: return "the text store of the matches is full";
    case BOOKS_RECON_REJECT_TEXT_ORDER: return "a text part came out of order";
    case BOOKS_RECON_REJECT_TEXT_DONE: return "the text is already complete with other content";
    case BOOKS_RECON_REJECT_NO_MONEY: return "a match starts with a bank line or a cash entry";
    default: return NULL;
    }
}

static void put_match_note(uint32_t match, const char *suffix) {
    match_model_put("match ");
    match_model_u64(match);
    match_model_put(suffix);
}

static bool matched_words(const model_failure *failure) {
    if (failure->reject == BOOKS_RECON_REJECT_UNKNOWN) {
        put_match_note(failure->match, failure->member_kind != 0u ? " or " : " is not known");
        if (failure->member_kind == 0u) return true;
        member_words(failure);
        match_model_put(" is not known");
    } else if (failure->reject == BOOKS_RECON_REJECT_DISSOLVED) {
        put_match_note(failure->match, " is dissolved");
    } else if (failure->reject == BOOKS_RECON_REJECT_MATCH_FULL) {
        put_match_note(failure->match, " already holds 32 items");
    } else if (failure->reject == BOOKS_RECON_REJECT_CLOSED) closed_words(failure->day);
    else if (failure->reject == BOOKS_RECON_REJECT_SPAN) span_words(failure);
    else return false;
    return true;
}

static void put_member_twice(const model_failure *failure) {
    member_words(failure);
    match_model_put(" is already in match ");
    match_model_u64(failure->match);
}

static bool item_words(const model_failure *failure) {
    if (failure->member_kind == 0u) return false;
    if (failure->reject == BOOKS_RECON_REJECT_TWICE) put_member_twice(failure);
    else if (failure->reject == BOOKS_RECON_REJECT_OVER) over_words(failure);
    else if (failure->reject == BOOKS_RECON_REJECT_NOT_USABLE || failure->reject == BOOKS_RECON_REJECT_SIGN) {
        member_words(failure);
        match_model_put(failure->reject == BOOKS_RECON_REJECT_NOT_USABLE ? usable_words : " has the wrong sign for this match");
    } else return false;
    return true;
}

static void rejected_words(const model_failure *failure) {
    const char *fixed = fixed_words(failure->reject);
    if (fixed != NULL) {
        match_model_put(fixed);
    } else if (!matched_words(failure) && !item_words(failure)) {
        match_model_put("the change is not valid (reason ");
        match_model_u64(failure->reject);
        match_model_put(")");
    }
}

static const char *after_of(const model_failure *failure) {
    switch (failure->kind) {
    case PLANNER_FAIL_VOIDED: return " is voided";
    case PLANNER_FAIL_CANCELLED: return " is cancelled";
    case PLANNER_FAIL_SIGN: return " has the wrong sign for this match";
    case PLANNER_FAIL_UNUSABLE:
        return failure->member_kind == BOOKS_MEMBER_INVOICE ? " cannot take money (not read, a proforma, or no euro amount)" : usable_words;
    default: return NULL;
    }
}

static const char *needs_suffix(uint8_t kind) {
    if (kind == PLANNER_FAIL_NIGHT) return " needs night";
    if (kind == PLANNER_FAIL_PAYEE) return " needs payee";
    if (kind == PLANNER_FAIL_NOTE) return " needs note";
    if (kind == PLANNER_FAIL_NOTHING_TO_BALANCE) return " has nothing to balance";
    return NULL;
}

static bool plan_words(const model_failure *failure) {
    const char *suffix = needs_suffix(failure->kind);
    if (suffix != NULL) needs_words(failure, suffix);
    else if (failure->kind == PLANNER_FAIL_CLOSED) closed_words(failure->day);
    else if (failure->kind == PLANNER_FAIL_SPAN) span_words(failure);
    else if (failure->kind == PLANNER_FAIL_UNBALANCED) unbalanced_words(failure);
    else return false;
    return true;
}

static void put_incomplete_words(const model_failure *failure) {
    match_model_put("match ");
    match_model_u64(failure->match);
    match_model_put(" holds ");
    match_model_u64(failure->held);
    match_model_put(" of ");
    match_model_u64(failure->members);
    match_model_put(" members and does not balance; dissolve it with unmatch and match again");
}

static void put_held_words(const model_failure *failure) {
    member_words(failure);
    match_model_put(" is already matched (match ");
    match_model_u64(failure->match);
    match_model_put(")");
}

void model_failure_words(const model_failure *failure) {
    const char *after = after_of(failure);
    if (after != NULL) {
        member_words(failure);
        match_model_put(after);
    } else if (plan_words(failure)) {
        return;
    } else if (failure->kind == PLANNER_FAIL_HELD) put_held_words(failure);
    else if (failure->kind == PLANNER_FAIL_OVER) over_words(failure);
    else if (failure->kind == PLANNER_FAIL_REJECTED) rejected_words(failure);
    else if (failure->kind == PLANNER_FAIL_INCOMPLETE) put_incomplete_words(failure);
    else match_model_put("the change could not be recorded");
}

void match_model_refusal(const model_failure *failure) {
    bool full_stop = failure->kind == PLANNER_FAIL_UNBALANCED || failure->kind == PLANNER_FAIL_CLOSED ||
                     (failure->kind == PLANNER_FAIL_REJECTED && failure->reject == BOOKS_RECON_REJECT_CLOSED);
    if (failure->kind == PLANNER_FAIL_INCOMPLETE) {
        match_model_put("Not matched completely: ");
        model_failure_words(failure);
        match_model_put(".\n");
        return;
    }
    match_model_put("Refused: ");
    model_failure_words(failure);
    match_model_put(full_stop ? ". Nothing changed.\n" : "; nothing changed.\n");
}
