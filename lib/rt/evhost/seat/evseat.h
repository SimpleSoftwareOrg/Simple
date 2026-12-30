#ifndef LIB_RT_EVHOST_SEAT_EVSEAT_H
#define LIB_RT_EVHOST_SEAT_EVSEAT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evhost/evhost.h"

typedef enum {
    EVSEAT_OK = 0,
    EVSEAT_ARG,
    EVSEAT_NOT_WHOLE,
    EVSEAT_MEMORY_GIVEN,
    EVSEAT_GRAFT,
    EVSEAT_ROUTE,
    EVSEAT_STATES,
    EVSEAT_TABLES,
    EVSEAT_PLAN,
    EVSEAT_HOST,
    EVSEAT_SCRATCH,
    EVSEAT_HEADS
} evseat_rc;

typedef struct evseat_room {
    void *states;
    size_t state_bytes;
    void *tables;
    size_t table_bytes;
    evplan_tables plan;
    evhost_memory memory;
    void *scratch;
    evlink_head *heads;
    uint32_t scratch_bytes;
    uint32_t head_cap;
    bool states_are_zero;
} evseat_room;

typedef struct evseat_args {
    const evhost_config *foreign;
    const ev_system *known;
    const evseat_room *room;
} evseat_args;

typedef struct evseat_report {
    evgraft_report graft;
    uint64_t needed;
    uint64_t room;
    evseat_rc result;
    uint16_t system;
} evseat_report;

typedef struct evseat {
    evhost_config hosting;
    ev_application application;
    evseat_room room;
    const evhost_config *foreign;
    const ev_system *apps[EV_MAX_SYSTEMS + 1];
    ev_system systems[EV_MAX_SYSTEMS];
    size_t tables_used;
    size_t states_used;
    uint16_t seated;
    bool done;
} evseat;

__attribute__((warn_unused_result)) evseat_rc evseat_begin(evseat *seat, const evseat_args *args, evseat_report *report);
__attribute__((warn_unused_result)) evseat_rc evseat_turn(evseat *seat, evseat_report *report);
__attribute__((warn_unused_result)) const char *evseat_result_name(evseat_rc result);

#endif
