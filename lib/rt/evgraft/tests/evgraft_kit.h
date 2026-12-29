#ifndef LIB_RT_EVGRAFT_TESTS_EVGRAFT_KIT_H
#define LIB_RT_EVGRAFT_TESTS_EVGRAFT_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evgraft/evgraft.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum { EVGRAFT_KIT_TABLE_CAP = 16384, EVGRAFT_KIT_STATE_CAP = 4096, EVGRAFT_KIT_SENTINEL = 0xA5 };

typedef struct evgraft_kit_buf {
    ev_system system;
    _Alignas(8) unsigned char table[EVGRAFT_KIT_TABLE_CAP];
    _Alignas(8) unsigned char state[EVGRAFT_KIT_STATE_CAP];
} evgraft_kit_buf;

typedef struct evgraft_kit_plan {
    evplan plan;
    evplan_kind kinds[64];
    evplan_ref refs[64];
    evplan_instance instances[16];
} evgraft_kit_plan;

void evgraft_kit_fill(evgraft_kit_buf *buf);
__attribute__((warn_unused_result)) bool evgraft_kit_untouched(const evgraft_kit_buf *buf);
__attribute__((warn_unused_result)) evgraft_rc evgraft_kit_graft(evgraft_kit_buf *buf, const ev_system *foreign, evgraft_report *report);
__attribute__((warn_unused_result)) evgraft_rc evgraft_kit_graft_twin(evgraft_kit_buf *buf, evgraft_report *report);
__attribute__((warn_unused_result)) evplan_rc evgraft_kit_build_plan(evgraft_kit_plan *box, const ev_application *app, evwire_report *report);
__attribute__((warn_unused_result)) size_t evgraft_kit_align8(size_t bytes);

#endif
