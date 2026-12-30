#include <string.h>

#include "lib/rt/evhost/seat/src/evseat_internal.h"

static evseat_rc graft_failed(evseat *seat, evseat_report *report) {
    evgraft_need_args asked = {.foreign = seat->foreign->application->systems[seat->seated], .apps = seat->apps,
                               .app_count = seat->seated + 1};
    evgraft_need_bytes need;
    evseat_size states = {.room = seat->room.state_bytes};
    evseat_size tables = {.room = seat->room.table_bytes};
    if (report->graft.result != EVGRAFT_MEMORY) return evseat_fail(report, EVSEAT_GRAFT, seat->seated);
    if (evgraft_need(&asked, &need, &report->graft) != EVGRAFT_OK) return evseat_fail(report, EVSEAT_GRAFT, seat->seated);
    states.needed = seat->states_used + need.state_bytes;
    tables.needed = seat->tables_used + need.table_bytes;
    if (evseat_fits(report, EVSEAT_STATES, states) != EVSEAT_OK) return EVSEAT_STATES;
    return evseat_fits(report, EVSEAT_TABLES, tables);
}

static evseat_rc seat_one(evseat *seat, evseat_report *report) {
    ev_system *into = &seat->systems[seat->seated];
    evgraft_need_args asked = {.foreign = seat->foreign->application->systems[seat->seated], .apps = seat->apps,
                               .app_count = seat->seated + 1};
    evgraft_args args = {.foreign = asked.foreign, .apps = asked.apps, .app_count = asked.app_count,
                         .table_mem = (unsigned char *)seat->room.tables + seat->tables_used,
                         .table_bytes = seat->room.table_bytes - seat->tables_used,
                         .state_mem = (unsigned char *)seat->room.states + seat->states_used,
                         .state_bytes = seat->room.state_bytes - seat->states_used,
                         .state_is_zero = seat->room.states_are_zero};
    evgraft_need_bytes need;
    if (evgraft_graft(into, &args, &report->graft) != EVGRAFT_OK) return graft_failed(seat, report);
    if (evgraft_need(&asked, &need, &report->graft) != EVGRAFT_OK) return evseat_fail(report, EVSEAT_GRAFT, seat->seated);
    seat->tables_used += need.table_bytes;
    seat->states_used += need.state_bytes;
    seat->seated++;
    seat->apps[seat->seated] = into;
    return EVSEAT_OK;
}

evseat_rc evseat_turn(evseat *seat, evseat_report *report) {
    if (report == NULL) return EVSEAT_ARG;
    memset(report, 0, sizeof *report);
    if (seat == NULL || seat->foreign == NULL || seat->done) return evseat_fail(report, EVSEAT_ARG, EVGRAFT_NONE);
    if (seat->seated < seat->application.system_count) return seat_one(seat, report);
    return evseat_rest(seat, report);
}
