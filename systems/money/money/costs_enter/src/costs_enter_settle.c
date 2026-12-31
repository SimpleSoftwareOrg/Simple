#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/money/costs_enter/src/costs_enter_part.h"

void costs_enter_entry_name(core_buf_t *text, uint32_t fact) {
    costs_words_text(text, "entry ");
    costs_words_number(text, fact);
}

void costs_enter_amount(core_buf_t *text, int64_t cents) {
    costs_words_cents(text, cents);
}

const char *costs_enter_why_words(uint8_t why) {
    static const char *const words[] = {
        [COSTS_ENTRY_NOT_NUMBERED] = "the book of the costs is full for this.",
        [COSTS_ENTRY_NO_LINE] = "there is no such cost line.",
        [COSTS_ENTRY_BAD_FIGURES] = "a figure is outside its limit.",
        [COSTS_ENTRY_BAD_DAY] = "the night is outside 2000 to 2099.",
        [COSTS_ENTRY_EVENT_MISSING] = "this line is per event: the entry needs one.",
        [COSTS_ENTRY_EVENT_UNWANTED] = "event is only for a line per person and event.",
        [COSTS_ENTRY_NOT_MONTH_START] = "a month starts on its first day.",
        [COSTS_ENTRY_BACK_WITH_FIGURES] = "a taking back names an entry and no figures.",
        [COSTS_ENTRY_NOT_LIVING] = "the entry to replace no longer stands.",
        [COSTS_ENTRY_BACK_ELSEWHERE] = "a taking back stands where its entry stands.",
        [COSTS_ENTRY_PLACE_TAKEN] = "another entry stands there already. Take it back first.",
        [COSTS_ENTRY_BILLED] = "a bill covers this night and part. A new entry there is not taken.",
        [COSTS_ENTRY_FULL] = "the book of the costs is full for this."};
    return words[why < sizeof words / sizeof words[0] ? why : 0];
}

void costs_enter_refused(costs_enter_call *call, uint8_t why) {
    costs_ask_refuse(&call->work, costs_enter_why_words(why));
    costs_words_text(call->work.text, " Nothing changed.");
}

static int64_t seen_of(const costs_enter_call *call) {
    const costs_book *book = call->work.input->book;
    return (int64_t)book->line[call->line - 1].fact + costs_entry_newest(book, call->line);
}

static void put_events_to_name(costs_enter_call *call) {
    if (call->how != MONEY_COSTS_PER_PERSON_EVENT) return;
    costs_words_text(call->work.text, "event ");
    costs_enter_digits(call->work.text, call->said.event);
    costs_words_text(call->work.text, ", ");
    if (!call->moved) return;
    costs_words_text(call->work.text, "moved_event ");
    costs_enter_digits(call->work.text, call->old->said.event);
    costs_words_text(call->work.text, ", ");
}

static void note_look(costs_enter_call *call) {
    costs_ask_look *noted = &call->work.plan->look;
    core_buf_t event;
    call->work.plan->entry = call->said;
    *noted = (costs_ask_look){.seen = seen_of(call), .said_bytes = core_buf_len(call->work.text), .stands = true};
    core_buf_start(&event, noted->event, sizeof noted->event);
    if (call->how == MONEY_COSTS_PER_PERSON_EVENT) costs_enter_digits(&event, call->said.event);
}

static void look(costs_enter_call *call) {
    call->work.plan->outcome = MONEY_OUTCOME_READ;
    note_look(call);
    costs_words_text(call->work.text, "\nNothing is changed yet. To do it, call again with confirm true, ");
    put_events_to_name(call);
    costs_words_text(call->work.text, "seen ");
    costs_words_number(call->work.text, (uint64_t)seen_of(call));
    if (!call->work.back) {
        costs_words_text(call->work.text, " and amount ");
        costs_enter_amount(call->work.text, call->said.amount_cents);
    }
    costs_words_text(call->work.text, ".");
}

static void newer(costs_enter_call *call) {
    const costs_book *book = call->work.input->book;
    uint32_t newest = costs_entry_newest(book, call->line);
    costs_ask_refuse(&call->work, "not the newest state. Meanwhile ");
    if (newest != 0) {
        costs_enter_entry_name(call->work.text, newest);
        costs_words_text(call->work.text, " is the newest entry of this line, and of the line ");
    } else {
        costs_words_text(call->work.text, "no entry was made; of the line ");
    }
    costs_words_change(call->work.text, book, book->line[call->line - 1].fact);
    costs_words_text(call->work.text, " is the newest change. Look again without confirm. Nothing changed.");
}

static void write_entry(costs_enter_call *call) {
    costs_ask_plan *plan = call->work.plan;
    plan->outcome = MONEY_OUTCOME_CHANGED;
    plan->kind = MONEY_COSTS_ENTRY_SET;
    plan->count = 1;
    plan->tail = call->reason;
    plan->entry = call->said;
    plan->entries[0] = call->said;
    costs_words_text(call->work.text, "\nDone: it is ");
    costs_enter_entry_name(call->work.text, call->said.fact);
    costs_words_text(call->work.text, ".");
}

void costs_enter_settle(costs_enter_call *call) {
    if (!call->work.confirmed) {
        look(call);
    } else if (!call->work.has_seen) {
        costs_ask_refuse(&call->work, "confirm needs seen, the number the look before gave. Nothing changed.");
    } else if (call->work.seen != seen_of(call)) {
        newer(call);
    } else if (costs_enter_sure(call)) {
        write_entry(call);
    }
}
