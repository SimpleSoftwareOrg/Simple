#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/work/accounts/src/accounts_glue.h"

typedef uint8_t (*accounts_step)(const accounts_turn *turn, const accounts_request *request);

static const accounts_step steps[CREW_ASK_BIND_NEXT + 1] = {
    [CREW_ASK_GOAL] = accounts_change,       [CREW_ASK_RESERVE] = accounts_change, [CREW_ASK_RUNS] = accounts_change,
    [CREW_ASK_WORD] = accounts_change,       [CREW_ASK_CLOSE] = accounts_change,   [CREW_ASK_LEND] = accounts_lend,
    [CREW_ASK_TAKE_BACK] = accounts_take_back, [CREW_ASK_BIND] = accounts_bind,    [CREW_ASK_BIND_NEXT] = accounts_bind,
};

static clockwake_need need_of_view(const ev_view *view, int64_t time_us) {
    const accounts_book *book = accounts_read_book(view);
    return book == NULL ? (clockwake_need){.seconds = 0} : accounts_need(book, time_us);
}

const clockwake_probe accounts_clock_probe = {
    .selector = "work.accounts", .wake_offset = offsetof(accounts_book, wake_s), .need = need_of_view};

static bool begin(const ev_view *view, const ev_head *head, ev_out *out, accounts_turn *turn) {
    uint32_t bytes = 0;
    *turn = (accounts_turn){.before = accounts_read_book(view), .head = head, .out = out};
    turn->after = ev_scratch(out, &bytes);
    if (turn->before == NULL || turn->after == NULL || bytes < sizeof *turn->after) return false;
    memcpy(turn->after, turn->before, sizeof *turn->after);
    return true;
}

static void end_step(const accounts_turn *turn) {
    clockwake_need need = accounts_need(turn->after, turn->head->time_us);
    (void)clockwake_after_step(turn->out, CREW_KIND_CLOCK_WAKE, need, turn->before->wake_s);
}

static uint8_t change_of_owner(const accounts_turn *turn, accounts_request *request) {
    const crew_asked *asked = request->asked;
    request->row = accounts_find(turn->before, asked->about);
    if (request->row == NULL || request->row->person != asked->person) return CREW_NOT_YOURS;
    if (asked->caller != CREW_CALLER_PERSON) return CREW_NOT_AGREED;
    if (request->row->is_closed != 0) return CREW_NOT_FOUND;
    return steps[asked->what](turn, request);
}

static uint8_t result_of(const accounts_turn *turn, accounts_request *request) {
    if (request->asked->what == CREW_ASK_ACCOUNT) return accounts_add(turn, request);
    if (request->asked->what == CREW_ASK_VENDOR_RULE) return accounts_set_rule(turn, request);
    return change_of_owner(turn, request);
}

void accounts_on_asked(const ev_view *view, const ev_head *head, const crew_asked *event, ev_out *out) {
    accounts_turn turn;
    accounts_request request = {.asked = event};
    crew_answered answered = {.asked = head->seq};
    if (!begin(view, head, out, &turn)) return;
    request.text.bytes = ev_view_tail(view, &request.text.len);
    if (event->what <= CREW_ASK_VENDOR_RULE) {
        answered.result = result_of(&turn, &request);
        if (event->what == CREW_ASK_ACCOUNT && answered.result == CREW_DONE) answered.made = head->seq;
        (void)accounts_emit_answered(out, &answered);
    }
    end_step(&turn);
}

static void bind_next(const accounts_turn *turn, const accounts_binding *next, uint64_t goal) {
    crew_account_bound bound = {.goal = goal, .account = next->account, .person = next->person, .vendor = next->vendor};
    if (accounts_emit_bound(turn->out, &bound)) accounts_book_on_bound(turn->after, turn->head, &bound);
}

void accounts_on_seat_asked(const ev_view *view, const ev_head *head, const crew_seat_asked *event, ev_out *out) {
    accounts_turn turn;
    if (!begin(view, head, out, &turn)) return;
    accounts_book_on_seat_asked(turn.after, head, event);
    for (uint32_t index = 0; index < ACCOUNTS_BINDINGS; index++) {
        const accounts_binding *next = &turn.before->bindings[index];
        if (accounts_next_goes(turn.before, next, event)) bind_next(&turn, next, event->goal);
    }
    end_step(&turn);
}

static void end_loan(const accounts_turn *turn, const accounts_loan *loan) {
    const accounts_row *row = accounts_find(turn->before, loan->account);
    crew_account_lent over = {.account = loan->account, .person = loan->person, .goal = loan->goal,
                              .until_us = loan->until_us, .state = CREW_LOAN_OVER};
    if (row == NULL) return;
    over.owner = row->person;
    accounts_send_lent(turn, &over);
}

void accounts_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    accounts_turn turn;
    uint32_t ended = 0;
    if (!begin(view, head, out, &turn)) return;
    for (uint32_t index = 0; index < ACCOUNTS_LOANS && ended < ACCOUNTS_ENDS_MOST; index++) {
        const accounts_loan *loan = &turn.before->loans[index];
        if (loan->account == 0 || !ev_time_known(head) || accounts_loan_holds(loan, head->time_us)) continue;
        end_loan(&turn, loan);
        ended++;
    }
    (void)clockwake_after_tick(out, CREW_KIND_CLOCK_WAKE, accounts_need(turn.after, head->time_us), event);
}

void accounts_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const accounts_book *book = accounts_read_book(view);
    (void)event;
    if (book == NULL) return;
    (void)clockwake_after_start(out, CREW_KIND_CLOCK_WAKE, accounts_need(book, head->time_us));
}
