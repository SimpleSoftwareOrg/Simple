#ifndef SYSTEMS_DESK_WORK_PAGE_RUN_SRC_PAGE_RUN_INTERNAL_H
#define SYSTEMS_DESK_WORK_PAGE_RUN_SRC_PAGE_RUN_INTERNAL_H

#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/pageread/catalog/pageread_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/work/page_run/page_run.h"
#include "systems/desk/work/run/run.h"
#include "systems/desk/work/run_yes/run_yes.h"
#include "systems/desk/work/site_rest/site_rest.h"

enum {
    PAGE_RUN_SLOT_CONSOLE_LOCKED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    PAGE_RUN_SLOT_MONITOR_DOWN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    PAGE_RUN_SLOT_VM_EVENT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2,
    PAGE_RUN_SLOT_CLOCK_TICK = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 3,
    PAGE_RUN_SLOT_CLOCK_WAKE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 4,
    PAGE_RUN_SLOT_INPUT_DONE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 5,
    PAGE_RUN_SLOT_INPUT_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 6,
    PAGE_RUN_SLOT_KEY_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 7,
    PAGE_RUN_SLOT_CLICK_WANTED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 8
};

enum { PAGE_RUN_BUTTON_LEFT = 1 };

typedef enum page_run_verb {
    PAGE_RUN_NOTHING = 0,
    PAGE_RUN_WAIT,
    PAGE_RUN_ASK,
    PAGE_RUN_PAUSE,
    PAGE_RUN_LET_GO,
    PAGE_RUN_WRITE_LINK,
    PAGE_RUN_PRESS_START,
    PAGE_RUN_CLICK,
    PAGE_RUN_ASK_YES,
    PAGE_RUN_SETTLED,
    PAGE_RUN_STOP,
    PAGE_RUN_FINISH
} page_run_verb;

typedef struct page_run_next {
    page_run_verb verb;
    uint32_t step_index;
    uint8_t page_state;
    uint8_t part;
    uint8_t why;
    uint8_t outcome;
    uint32_t first_diff;
    page_run_spot spot;
} page_run_next;

typedef struct page_run_who {
    const page_run_state *state;
    const uint8_t *plan_hash;
    const uint8_t *site_hash;
    int64_t time_us;
    uint32_t run_id;
    uint16_t site_id;
    uint8_t job_id[WORK_JOB_ID_BYTES];
    uint8_t pub_id[WORK_PUB_ID_BYTES];
} page_run_who;

bool page_run_plan_runnable(const page_run_state *state);
bool page_run_released(const page_run_state *state, const site_rest_state *rest, uint16_t site_id);
page_run_next page_run_after_answer(const page_run_state *state, const pageread_done *done);
page_run_next page_run_after_tick(const page_run_state *state, uint32_t delta);
page_run_next page_run_after_spot_answer(const page_run_state *state, const pageread_done *done);
page_run_next page_run_after_spot_pause(const page_run_state *state);
page_run_next page_run_after_yes_answer(const page_run_state *state, const work_yes_answered *event);
page_run_next page_run_next_step(const page_run_state *state);
bool page_run_acts(const page_run_state *state);
bool page_run_may_click(const page_run_who *who, uint8_t page_state);
uint8_t page_run_before(uint8_t page_state);
uint8_t page_run_yes_problem(const ev_view *view, const page_run_state *state, const ev_head *head, const work_site_start_allowed *event);
page_run_next page_run_after_release(const page_run_state *state, const work_page_released *event);
page_run_next page_run_after_link(const page_run_state *state, const work_page_link_written *event);
page_run_next page_run_after_act(const page_run_state *state);
page_run_next page_run_go(page_run_verb verb, uint8_t page_state, const page_run_state *state);
page_run_next page_run_first(void);
page_run_next page_run_stop_for(uint8_t why);
page_run_next page_run_stop_with(uint8_t why, uint8_t outcome);
bool page_run_time_over(const page_run_state *state);
bool page_run_is_act(uint8_t page_state);
uint8_t page_run_question(uint8_t page_state);
bool page_run_wants_wake(const page_run_next *next);
uint8_t page_run_stop_reason(const page_run_next *next);

const page_run_state *page_run_read_state(const ev_view *view);
const run_state *page_run_read_run(const ev_view *view);
const site_rest_state *page_run_read_rest(const ev_view *view);
const run_yes_state *page_run_read_yes(const ev_view *view);
bool page_run_emit_work_rejected(ev_out *out, const work_rejected *event);
bool page_run_emit_work_page_run_started(ev_out *out, const work_page_run_started *event);
bool page_run_emit_work_run_started(ev_out *out, const work_run_started *event);
bool page_run_emit_work_page_asked(ev_out *out, const work_page_asked *event);
bool page_run_emit_work_page_moved(ev_out *out, const work_page_moved *event);
bool page_run_emit_work_page_stopped(ev_out *out, const work_page_stopped *event);
bool page_run_emit_work_run_ended(ev_out *out, const work_run_ended *event);
bool page_run_emit_work_page_release_wanted(ev_out *out, const work_page_release_wanted *event);
bool page_run_emit_work_page_link_wanted(ev_out *out, const work_page_link_wanted *event);
bool page_run_emit_work_yes_wanted(ev_out *out, const work_yes_wanted *event);
bool page_run_emit_guest_key_wanted(ev_out *out, const work_guest_key_wanted *event);
bool page_run_emit_guest_click_wanted(ev_out *out, const work_guest_click_wanted *event);
page_run_who page_run_who_runs(const page_run_state *state, int64_t time_us);
void page_run_carry_out(const page_run_who *who, const page_run_next *next, ev_out *out);
void page_run_halt(const ev_view *view, uint8_t why, ev_out *out);

void page_run_on_plan(const ev_view *view, const ev_head *head, const work_page_plan_loaded *event, ev_out *out);
void page_run_on_start_allowed(const ev_view *view, const ev_head *head, const work_site_start_allowed *event, ev_out *out);
void page_run_on_answer(const ev_view *view, const ev_head *head, const pageread_done *event, ev_out *out);
void page_run_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void page_run_on_stop_wanted(const ev_view *view, const ev_head *head, const work_run_stop_wanted *event, ev_out *out);
void page_run_on_console_locked(const ev_view *view, const ev_head *head, const work_guest_console_locked *event, ev_out *out);
void page_run_on_monitor_down(const ev_view *view, const ev_head *head, const work_guest_monitor_down *event, ev_out *out);
void page_run_on_vm_event(const ev_view *view, const ev_head *head, const work_guest_vm_event *event, ev_out *out);
void page_run_on_looking_set(const ev_view *view, const ev_head *head, const work_site_looking_set *event, ev_out *out);
void page_run_on_released(const ev_view *view, const ev_head *head, const work_page_released *event, ev_out *out);
void page_run_on_link_written(const ev_view *view, const ev_head *head, const work_page_link_written *event, ev_out *out);
void page_run_on_input_done(const ev_view *view, const ev_head *head, const work_guest_input_done *event, ev_out *out);
void page_run_on_input_refused(const ev_view *view, const ev_head *head, const work_guest_input_refused *event, ev_out *out);
void page_run_on_yes_set(const ev_view *view, const ev_head *head, const work_run_yes_set *event, ev_out *out);
void page_run_on_yes_answered(const ev_view *view, const ev_head *head, const work_yes_answered *event, ev_out *out);
void page_run_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

void page_run_state_on_plan(page_run_state *state, const ev_head *head, const work_page_plan_loaded *event, ev_bytes tail);
void page_run_state_on_page_started(page_run_state *state, const ev_head *head, const work_page_run_started *event);
void page_run_state_on_run_started(page_run_state *state, const ev_head *head, const work_run_started *event);
void page_run_state_on_moved(page_run_state *state, const ev_head *head, const work_page_moved *event);
void page_run_state_on_asked(page_run_state *state, const ev_head *head, const work_page_asked *event);
void page_run_state_on_answer(page_run_state *state, const ev_head *head, const pageread_done *event);
void page_run_state_on_run_ended(page_run_state *state, const ev_head *head, const work_run_ended *event);
void page_run_state_on_release_wanted(page_run_state *state, const ev_head *head, const work_page_release_wanted *event);
void page_run_state_on_link_wanted(page_run_state *state, const ev_head *head, const work_page_link_wanted *event);
void page_run_state_on_released(page_run_state *state, const ev_head *head, const work_page_released *event);
void page_run_state_on_link_written(page_run_state *state, const ev_head *head, const work_page_link_written *event);
void page_run_state_on_yes_wanted(page_run_state *state, const ev_head *head, const work_yes_wanted *event);
void page_run_state_on_yes_answered(page_run_state *state, const ev_head *head, const work_yes_answered *event);
void page_run_state_on_tick(page_run_state *state, const ev_head *head, const clock_tick *event);
void page_run_state_on_wake(page_run_state *state, const ev_head *head, const clock_wake *event);
void page_run_state_on_restart(page_run_state *state, const ev_head *head, const ev_started *event);

#endif
