#ifndef SYSTEMS_DESK_WORK_CLUB_ASK_SRC_CLUB_ASK_INTERNAL_H
#define SYSTEMS_DESK_WORK_CLUB_ASK_SRC_CLUB_ASK_INTERNAL_H

#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/work/club_ask/club_ask.h"

enum {
    CLUB_ASK_SLOT_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    CLUB_ASK_SLOT_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    CLUB_ASK_SLOT_WANT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    CLUB_ASK_SLOT_GO = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    CLUB_ASK_SLOT_RESULT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    CLUB_ASK_SLOT_DONE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    CLUB_ASK_SLOT_REQUEST = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    CLUB_ASK_SLOT_ANSWERED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7
};

typedef struct club_ask_reply {
    const outcall_answered_headers *event;
    core_str_t body;
    unsigned char *room;
    int64_t time_us;
} club_ask_reply;

typedef struct club_ask_verdict {
    int64_t end_time_us;
    uint8_t why;
    uint8_t code;
} club_ask_verdict;

uint8_t club_ask_question_problem(const club_ask_state *state, const ev_head *head, const work_yes_wanted *question);
bool club_ask_over(const club_ask_state *state, uint32_t waited_s, int64_t time_us);
uint32_t club_ask_after_tick(const club_ask_state *state, const clock_tick *tick);
club_ask_verdict club_ask_judge(const club_ask_state *state, const club_ask_reply *reply);

void club_ask_on_question(const ev_view *view, const ev_head *head, const work_yes_wanted *event, ev_out *out);
void club_ask_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void club_ask_on_answered(const ev_view *view, const ev_head *head, const outcall_answered_headers *event, ev_out *out);
void club_ask_on_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);
void club_ask_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void club_ask_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void club_ask_state_on_config(club_ask_state *state, const work_club_config_set *event, ev_bytes tail);
void club_ask_state_on_job(club_ask_state *state, const work_club_job_content *event);
void club_ask_state_on_terms(club_ask_state *state, const work_club_terms *event);
void club_ask_state_on_question(club_ask_state *state, const ev_head *head, const work_yes_wanted *event);
void club_ask_state_on_want(club_ask_state *state, const outcall_want *event);
void club_ask_state_on_go(club_ask_state *state, const ev_head *head, const outcall_go *event);
void club_ask_state_on_answer(club_ask_state *state, const work_yes_answered *event);
void club_ask_state_on_run_ended(club_ask_state *state, const work_run_ended *event);
void club_ask_state_on_tick(club_ask_state *state, const clock_tick *event);
void club_ask_state_on_wake(club_ask_state *state, const clock_wake *event);
void club_ask_state_on_started(club_ask_state *state);

const club_ask_state *club_ask_read_state(const ev_view *view);
bool club_ask_emit(ev_out *out, uint16_t kind, ev_bytes fixed, ev_bytes tail);

#endif
