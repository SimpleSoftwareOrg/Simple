#include "lib/rt/evgraft/tests/evgraft_kit.h"

#include <string.h>

#include "lib/rt/evgraft/tests/evgraft_demo_app.h"
#include "lib/rt/evgraft/tests/evgraft_demo_twin.h"

void evgraft_kit_fill(evgraft_kit_buf *buf) {
    memset(&buf->system, EVGRAFT_KIT_SENTINEL, sizeof buf->system);
    memset(buf->table, EVGRAFT_KIT_SENTINEL, sizeof buf->table);
    memset(buf->state, EVGRAFT_KIT_SENTINEL, sizeof buf->state);
}

static bool all_sentinel(const unsigned char *bytes, size_t len) {
    for (size_t idx = 0; idx < len; idx++) {
        if (bytes[idx] != EVGRAFT_KIT_SENTINEL) return false;
    }
    return true;
}

bool evgraft_kit_untouched(const evgraft_kit_buf *buf) {
    return all_sentinel((const unsigned char *)&buf->system, sizeof buf->system) &&
           all_sentinel(buf->table, sizeof buf->table) && all_sentinel(buf->state, sizeof buf->state);
}

evgraft_rc evgraft_kit_graft(evgraft_kit_buf *buf, const ev_system *foreign, evgraft_report *report) {
    evgraft_args args = {.foreign = foreign, .apps = evgraft_app_systems, .app_count = 2,
                         .table_mem = buf->table, .table_bytes = sizeof buf->table,
                         .state_mem = buf->state, .state_bytes = sizeof buf->state};
    evgraft_kit_fill(buf);
    return evgraft_graft(&buf->system, &args, report);
}

evgraft_rc evgraft_kit_graft_twin(evgraft_kit_buf *buf, evgraft_report *report) {
    return evgraft_kit_graft(buf, &evgraft_twin_bundle.kiosk, report);
}

evplan_rc evgraft_kit_build_plan(evgraft_kit_plan *box, const ev_application *app, evwire_report *report) {
    evplan_counts need;
    evplan_args args = {.application = app, .mode = EVWIRE_STRICT};
    if (!evplan_need(app, &need)) return EVPLAN_ARG;
    if (need.kinds > 64 || need.refs > 64 || need.instances > 16) return EVPLAN_MEMORY;
    args.tables = (evplan_tables){.kinds = box->kinds, .kind_cap = 64, .refs = box->refs, .ref_cap = 64,
                                  .instances = box->instances, .instance_cap = 16};
    return evplan_build(&box->plan, &args, report);
}

size_t evgraft_kit_align8(size_t bytes) {
    size_t rem = bytes % EV_ALIGN;
    return rem == 0 ? bytes : bytes + (EV_ALIGN - rem);
}
