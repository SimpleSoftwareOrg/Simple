#ifndef SYSTEMS_FACTORY_CREW_WORK_ACCOUNTS_SRC_ACCOUNTS_GLUE_H
#define SYSTEMS_FACTORY_CREW_WORK_ACCOUNTS_SRC_ACCOUNTS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/work/accounts/accounts.h"
#include "systems/factory_crew/work/catalog/crew_work_catalog.h"

enum { ACCOUNTS_ADDED_BYTES = 40 };

_Static_assert(sizeof(crew_account_added) == ACCOUNTS_ADDED_BYTES, "crew_account_added is 40 bytes");

typedef struct accounts_turn {
    const accounts_book *before;
    accounts_book *after;
    const ev_head *head;
    ev_out *out;
} accounts_turn;

typedef struct accounts_request {
    const crew_asked *asked;
    const accounts_row *row;
    ev_bytes text;
} accounts_request;

__attribute__((warn_unused_result)) const accounts_loan *accounts_find_loan(const accounts_book *book, const crew_account_lent *lent);
__attribute__((warn_unused_result)) accounts_row *accounts_row_place(accounts_book *book);
__attribute__((warn_unused_result)) accounts_loan *accounts_loan_place(accounts_book *book, const crew_account_lent *lent);
__attribute__((warn_unused_result)) accounts_binding *accounts_binding_place(accounts_book *book, const accounts_wish *wish, int64_t now_us);
__attribute__((warn_unused_result)) crew_vendor_rule *accounts_rule_place(accounts_book *book, uint8_t vendor);
__attribute__((warn_unused_result)) bool accounts_rule_allows(const accounts_book *book, uint64_t goal, const accounts_row *row);
__attribute__((warn_unused_result)) bool accounts_knows_goal(const accounts_book *book, uint64_t number);
__attribute__((warn_unused_result)) bool accounts_next_goes(const accounts_book *book, const accounts_binding *next, const crew_seat_asked *seat);

__attribute__((warn_unused_result)) const accounts_book *accounts_read_book(const ev_view *view);
__attribute__((warn_unused_result)) unsigned char *accounts_emit_added(ev_out *out, const crew_account_added *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool accounts_emit_changed(ev_out *out, const crew_account_changed *event);
__attribute__((warn_unused_result)) bool accounts_emit_lent(ev_out *out, const crew_account_lent *event);
__attribute__((warn_unused_result)) bool accounts_emit_bound(ev_out *out, const crew_account_bound *event);
__attribute__((warn_unused_result)) bool accounts_emit_ruled(ev_out *out, const crew_vendor_rule *event);
__attribute__((warn_unused_result)) bool accounts_emit_answered(ev_out *out, const crew_answered *event);

__attribute__((warn_unused_result)) uint8_t accounts_add(const accounts_turn *turn, const accounts_request *request);
__attribute__((warn_unused_result)) uint8_t accounts_set_rule(const accounts_turn *turn, const accounts_request *request);
__attribute__((warn_unused_result)) uint8_t accounts_change(const accounts_turn *turn, const accounts_request *request);
__attribute__((warn_unused_result)) uint8_t accounts_lend(const accounts_turn *turn, const accounts_request *request);
__attribute__((warn_unused_result)) uint8_t accounts_take_back(const accounts_turn *turn, const accounts_request *request);
__attribute__((warn_unused_result)) uint8_t accounts_bind(const accounts_turn *turn, const accounts_request *request);
void accounts_send_lent(const accounts_turn *turn, const crew_account_lent *lent);
__attribute__((warn_unused_result)) bool accounts_is_ahead(int64_t until_us, const ev_head *head);

void accounts_on_asked(const ev_view *view, const ev_head *head, const crew_asked *event, ev_out *out);
void accounts_on_seat_asked(const ev_view *view, const ev_head *head, const crew_seat_asked *event, ev_out *out);
void accounts_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void accounts_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void accounts_book_on_added(accounts_book *book, const ev_head *head, const crew_account_added *event, ev_bytes tail);
void accounts_book_on_changed(accounts_book *book, const ev_head *head, const crew_account_changed *event);
void accounts_book_on_lent(accounts_book *book, const ev_head *head, const crew_account_lent *event);
void accounts_book_on_bound(accounts_book *book, const ev_head *head, const crew_account_bound *event);
void accounts_book_on_ruled(accounts_book *book, const ev_head *head, const crew_vendor_rule *event);
void accounts_book_on_seat_asked(accounts_book *book, const ev_head *head, const crew_seat_asked *event);
void accounts_book_on_tick(accounts_book *book, const ev_head *head, const clock_tick *event);
void accounts_book_on_wake(accounts_book *book, const ev_head *head, const clock_wake *event);
void accounts_book_on_started(accounts_book *book, const ev_head *head, const ev_started *event);

#endif
