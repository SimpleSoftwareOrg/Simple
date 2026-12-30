#ifndef SYSTEMS_FACTORY_CREW_TALK_WAITS_SRC_WAITS_GLUE_H
#define SYSTEMS_FACTORY_CREW_TALK_WAITS_SRC_WAITS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/factory_crew/talk/catalog/crew_talk_catalog.h"
#include "systems/factory_crew/talk/waits/waits.h"

static const int64_t WAITS_SECOND_US = 1000000;

typedef struct waits_turn {
    const waits_book *before;
    waits_book *after;
    const ev_head *head;
    ev_out *out;
    uint32_t sent;
} waits_turn;

typedef struct waits_match {
    const waits_run *entry;
    const waits_slot *slot;
    uint64_t result;
} waits_match;

__attribute__((warn_unused_result)) waits_run *waits_run_mut(waits_book *book, uint64_t run);
__attribute__((warn_unused_result)) waits_run *waits_ensure_run(waits_book *book, uint64_t run);
__attribute__((warn_unused_result)) waits_slot *waits_find_key(waits_run *entry, uint64_t key);
__attribute__((warn_unused_result)) bool waits_asked_before(const waits_book *book, uint64_t run, uint64_t key);
__attribute__((warn_unused_result)) const waits_happened *waits_find_match(const waits_book *book, const waits_run *entry, const waits_slot *slot);
__attribute__((warn_unused_result)) bool waits_find_open_match(const waits_book *book, waits_match *found);
__attribute__((warn_unused_result)) bool waits_find_earliest_due(const waits_book *book, int64_t now_us, waits_match *found);
__attribute__((warn_unused_result)) bool waits_matches_place(const waits_book *book, const waits_run *entry, const waits_slot *slot, uint32_t place);
__attribute__((warn_unused_result)) uint32_t waits_place_of(const waits_book *book, uint64_t seq);
__attribute__((warn_unused_result)) int64_t waits_add_seconds(int64_t base_us, uint32_t seconds);
__attribute__((warn_unused_result)) uint32_t waits_elapsed_seconds(int64_t start_us, int64_t now_us);
__attribute__((warn_unused_result)) waitrule_answer waits_ask_rule(const waits_slot *slot, int64_t now_us);
__attribute__((warn_unused_result)) bool waits_has_ready_match(const waits_book *book);
__attribute__((warn_unused_result)) bool waits_answer_holds(const crew_talk_answered *event);

__attribute__((warn_unused_result)) const waits_book *waits_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool waits_emit_over(ev_out *out, const crew_wait_over *event);

void waits_on_asked(const ev_view *view, const ev_head *head, const crew_wait_asked *event, ev_out *out);
void waits_on_said(const ev_view *view, const ev_head *head, const crew_talk_said *event, ev_out *out);
void waits_on_given(const ev_view *view, const ev_head *head, const crew_talk_given *event, ev_out *out);
void waits_on_answered(const ev_view *view, const ev_head *head, const crew_talk_answered *event, ev_out *out);
void waits_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void waits_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void waits_book_on_asked(waits_book *book, const ev_head *head, const crew_wait_asked *event);
void waits_book_on_over(waits_book *book, const ev_head *head, const crew_wait_over *event);
void waits_book_on_said(waits_book *book, const ev_head *head, const crew_talk_said *event);
void waits_book_on_given(waits_book *book, const ev_head *head, const crew_talk_given *event);
void waits_book_on_answered(waits_book *book, const ev_head *head, const crew_talk_answered *event);
void waits_book_on_tick(waits_book *book, const ev_head *head, const clock_tick *event);
void waits_book_on_wake(waits_book *book, const ev_head *head, const clock_wake *event);
void waits_book_on_started(waits_book *book, const ev_head *head, const ev_started *event);

#endif
