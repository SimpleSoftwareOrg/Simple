#ifndef LIB_RT_EVHANDBACK_TESTS_EVHANDBACK_APP_H
#define LIB_RT_EVHANDBACK_TESTS_EVHANDBACK_APP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    HB_SYSTEM = 0,
    HB_ASK_KIND = EV_SCOPE_KINDS,
    HB_ACK_KIND = EV_SCOPE_KINDS + 1,
    HB_NOTE_KIND = 2 * EV_SCOPE_KINDS,
    HB_NOTE_KIND_TWO = 2 * EV_SCOPE_KINDS + 1,
    HB_STEP_BYTES = 4096,
    HB_INBOX_BYTES = 1024,
    HB_INBOX_INPUTS = 16,
    HB_MAX_EMIT_NOTES = 16
};

typedef struct evhandback_ask {
    uint64_t value;
} evhandback_ask;

typedef struct evhandback_note {
    uint64_t value;
} evhandback_note;

typedef struct evhandback_desk_state {
    uint64_t last_value;
    uint64_t asks;
    uint64_t starts;
    uint64_t refusals;
} evhandback_desk_state;

extern uint32_t evhandback_app_emit_notes;
extern uint32_t evhandback_app_emit_notes_two;

__attribute__((warn_unused_result)) const ev_application *evhandback_app_old(void);
__attribute__((warn_unused_result)) const ev_application *evhandback_app_new(void);
__attribute__((warn_unused_result)) evhandback_desk_state *evhandback_app_old_state(void);
__attribute__((warn_unused_result)) evhandback_desk_state *evhandback_app_new_state(void);
void evhandback_app_reset(void);

#endif
