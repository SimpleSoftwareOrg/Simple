#include "lib/rt/evhost/seat/src/evseat_internal.h"

evseat_rc evseat_whole(evseat *seat, evseat_report *report) {
    evseat_size states = {.needed = seat->states_used, .room = seat->room.state_bytes};
    evseat_size tables = {.needed = seat->tables_used, .room = seat->room.table_bytes};
    for (uint16_t system = seat->seated; system < seat->application.system_count; system++) {
        evgraft_need_args asked = {.foreign = seat->foreign->application->systems[system], .apps = seat->apps, .app_count = system + 1};
        evgraft_need_bytes need;
        if (evgraft_need(&asked, &need, &report->graft) != EVGRAFT_OK) return evseat_fail(report, EVSEAT_GRAFT, system);
        states.needed += need.state_bytes;
        tables.needed += need.table_bytes;
        seat->apps[system + 1] = asked.foreign;
    }
    if (evseat_fits(report, EVSEAT_STATES, states) != EVSEAT_OK) return EVSEAT_STATES;
    return evseat_fits(report, EVSEAT_TABLES, tables);
}
