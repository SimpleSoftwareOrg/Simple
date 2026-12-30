#ifndef LIB_RT_EVLINK_TESTS_LINK_APPS_H
#define LIB_RT_EVLINK_TESTS_LINK_APPS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    APP_SUBSYSTEM = EV_SCOPE_KINDS,
    APP_FOREIGN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
    ALPHA = 0,
    BETA = 1,
    GAMMA = 2,
    DELTA = 3,
    ALPHA_NOTE = APP_SUBSYSTEM + 0,
    ALPHA_MARK = APP_SUBSYSTEM + 1,
    ALPHA_EXTRA = APP_SUBSYSTEM + 2,
    BETA_TICK = APP_SUBSYSTEM + 0,
    BETA_NOTE = APP_FOREIGN + 0,
    BETA_MARK = APP_FOREIGN + 1,
    BETA_EXTRA = APP_FOREIGN + 2,
    GAMMA_PING = APP_SUBSYSTEM + 0,
    GAMMA_NOTE = APP_FOREIGN + 0,
    DELTA_NOTE = APP_FOREIGN + 0,
    DELTA_MARK = APP_FOREIGN + 1,
    WIDE_SYSTEMS = 16,
    WIDE_SUBSYSTEMS = 5,
    WIDE_OUTLETS = 256,
    WIDE_ROUTES = 512,
    WIDE_EARLIER_ROUTES = 256,
    WIDE_NAME_BYTES = 47
};

extern const ev_application evlink_pair_application;
extern const ev_application pair_retiring_application;
extern const ev_application pair_marked_application;
extern const ev_application pair_mark_backfill_application;
extern const ev_application pair_both_backfill_application;
extern const ev_application pair_note_retired_application;
extern const ev_application pair_routeless_application;
extern const ev_application pair_noted_application;
extern const ev_application pair_grown_application;
extern const ev_application evlink_pair_forked_application;
extern const ev_application evlink_pair_renamed_application;
extern const ev_application pair_bare_application;
extern const ev_application solo_application;
extern const ev_application trio_application;
extern const ev_application trio_less_application;
extern const ev_application evlink_trio_backfill_application;
extern const ev_application trio_alone_application;
extern const ev_application trio_moved_application;
extern const ev_application evlink_after_application;
extern const ev_application evlink_quad_first_application;
extern const ev_application evlink_quad_second_application;
extern const ev_application after_unsafe_application;
extern const ev_application empty_application;
extern const ev_application shape_application;

extern const ev_entry src_note_entry;
extern const ev_entry src_mark_entry;

__attribute__((warn_unused_result)) const ev_application *evlink_wide_application(void);
__attribute__((warn_unused_result)) const ev_application *wide_earlier_application(void);
__attribute__((warn_unused_result)) const ev_application *wide_history_application(uint16_t routes, uint16_t flagged);
__attribute__((warn_unused_result)) const ev_application *wide_bare_application(void);
__attribute__((warn_unused_result)) const ev_application *wide_fewer_application(bool extra);
__attribute__((warn_unused_result)) const char *wide_system_name(uint16_t system);

#endif
