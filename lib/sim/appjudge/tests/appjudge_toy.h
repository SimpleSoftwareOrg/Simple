#ifndef LIB_SIM_APPJUDGE_TESTS_APPJUDGE_TOY_H
#define LIB_SIM_APPJUDGE_TESTS_APPJUDGE_TOY_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/uistream/uistream.h"
#include "lib/sim/appjudge/appjudge.h"
#include "lib/sim/hostsim/hostsim_unix.h"

enum {
    JUDGETOY_TICK = EV_SCOPE_KINDS,
    JUDGETOY_WAKE,
    JUDGETOY_RECEIVED,
    JUDGETOY_REFUSED,
    JUDGETOY_CLOSED,
    JUDGETOY_ISSUER,
    JUDGETOY_UI_OPENED,
    JUDGETOY_UI_ACTION,
    JUDGETOY_UI_CLOSED,
    JUDGETOY_GO,
    JUDGETOY_RESULT,
    JUDGETOY_DONE,
    JUDGETOY_ADDED,
    JUDGETOY_CHAIN,
    JUDGETOY_LINK,
    JUDGETOY_DUE,
    JUDGETOY_LOST,
    JUDGETOY_NOT_KNOWN,
    JUDGETOY_SEND,
    JUDGETOY_UI_VIEWER
};

enum {
    JUDGETOY_CALL_BUDGET_MS = 5000,
    JUDGETOY_SCREEN_BYTES = 4096,
    JUDGETOY_GROWTH_MOST = 1024,
    JUDGETOY_LINKS = 50,
    JUDGETOY_CHAINS = 45
};

typedef struct judgetoy_plan {
    uint32_t owed_s;
    uint32_t chains;
    uint32_t wake_s;
    uint32_t answer_after_s;
    int64_t deadline_us;
    int64_t due_us;
    bool spins;
    bool grows;
    bool odd_record;
    bool odd_state;
    bool odd_screen;
    bool lost_call;
    bool ends_by_done;
    bool deaf;
    bool start_loses;
    bool forgets;
    bool counts_visits;
    bool shows_guests;
    bool hides_nothing;
    bool names_person;
} judgetoy_plan;

typedef struct judgetoy_view {
    uint64_t count;
    uint64_t away;
    uint64_t trips;
    uint64_t odd;
    uint64_t due;
    uint64_t go_seq;
    int64_t answer_us;
    int64_t answered_us;
} judgetoy_view;

typedef struct judgetoy_guests {
    uint64_t here;
    uint64_t came;
} judgetoy_guests;

typedef struct judgetoy_shown {
    const judgetoy_view *view;
    const judgetoy_guests *guests;
    const uint64_t *served;
} judgetoy_shown;

extern hostsim judgetoy_sim;
extern hostsim_unix judgetoy_unix;
extern appjudge judgetoy_judge;
extern judgetoy_plan judgetoy_given;

__attribute__((warn_unused_result)) const ev_application *judgetoy_application(void);
__attribute__((warn_unused_result)) const evhost_config *judgetoy_hosting(void);
void judgetoy_process_began(void);
void judgetoy_app_reset(void);
__attribute__((warn_unused_result)) bool judgetoy_draw(const judgetoy_shown *seen, core_buf_t *text);

__attribute__((warn_unused_result)) bool judgetoy_open(const judgetoy_plan *plan, const appjudge_limit *limits, uint32_t limit_count);
__attribute__((warn_unused_result)) const judgetoy_view *judgetoy_view_of(void);
void judgetoy_send(const char *lines);
__attribute__((warn_unused_result)) core_str_t judgetoy_press(const char *lines);
__attribute__((warn_unused_result)) core_str_t judgetoy_drawn(void);
__attribute__((warn_unused_result)) core_str_t judgetoy_visit(void);
__attribute__((warn_unused_result)) core_str_t judgetoy_ask(void);
__attribute__((warn_unused_result)) uint32_t judgetoy_guest_comes(void);
void judgetoy_guest_leaves(uint32_t guest);
__attribute__((warn_unused_result)) bool judgetoy_note(void);
__attribute__((warn_unused_result)) bool judgetoy_back(core_str_t (*visit)(void));
__attribute__((warn_unused_result)) int32_t judgetoy_step(const char *line);
__attribute__((warn_unused_result)) bool judgetoy_step_answered(const char *line);
__attribute__((warn_unused_result)) bool judgetoy_crash(void);
__attribute__((warn_unused_result)) bool judgetoy_stop(void);
__attribute__((warn_unused_result)) bool judgetoy_start(void);
__attribute__((warn_unused_result)) const appjudge_row *judgetoy_row(appjudge_rule rule);
__attribute__((warn_unused_result)) bool judgetoy_restart(bool crash);
__attribute__((warn_unused_result)) bool judgetoy_rounds(uint32_t rounds);
__attribute__((warn_unused_result)) bool judgetoy_session(const judgetoy_plan *plan);

#endif
