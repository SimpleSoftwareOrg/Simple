#include "lib/rt/evhost/seat/evseat.h"

#include <string.h>

#include "lib/rt/evhost/seat/src/evseat_internal.h"

static const char *const result_names[] = {"ok",     "arg",  "not whole", "memory given", "graft", "route",
                                           "states", "tables", "plan",      "host memory",  "scratch", "heads"};

const char *evseat_result_name(evseat_rc result) {
    size_t index = (size_t)result;
    return index < sizeof result_names / sizeof result_names[0] ? result_names[index] : "unknown";
}

evseat_rc evseat_fail(evseat_report *report, evseat_rc result, uint16_t system) {
    report->result = result;
    report->system = system;
    return result;
}

evseat_rc evseat_fits(evseat_report *report, evseat_rc result, evseat_size size) {
    if (size.needed <= size.room) return EVSEAT_OK;
    report->needed = size.needed;
    report->room = size.room;
    return evseat_fail(report, result, EVGRAFT_NONE);
}

static bool listed(const void *rows, uint32_t count, uint32_t most) {
    return count <= most && (count == 0 || rows != NULL);
}

static bool is_whole(const ev_application *application) {
    if (application == NULL || application->name == NULL || application->system_count == 0) return false;
    if (!listed(application->systems, application->system_count, EV_MAX_SYSTEMS)) return false;
    if (!listed(application->routes, application->route_count, EV_MAX_ROUTES)) return false;
    if (!listed(application->retired, application->retired_count, EV_MAX_ROUTES)) return false;
    for (uint16_t index = 0; index < application->system_count; index++) {
        if (application->systems[index] == NULL) return false;
    }
    return true;
}

static bool brings_memory(const evhost_config *foreign) {
    const evplan_tables *plan = &foreign->tables;
    if (foreign->memory.bytes != NULL || foreign->scratch != NULL || foreign->head_rows != NULL) return true;
    return plan->kinds != NULL || plan->refs != NULL || plan->instances != NULL;
}

static bool brings_ports(const evhost_config *foreign) {
    if (foreign->files.ops != NULL || foreign->lock.ops != NULL || foreign->wall.ops != NULL) return true;
    if (foreign->random.ops != NULL || foreign->outlet.deliver != NULL) return true;
    return foreign->guard != NULL || foreign->resume != NULL || foreign->codes != NULL;
}

static bool is_aligned(const void *bytes) {
    uintptr_t place = 0;
    memcpy(&place, &bytes, sizeof place);
    return place != 0 && place % EV_ALIGN == 0;
}

static bool room_is_sound(const evseat_room *room) {
    return is_aligned(room->states) && is_aligned(room->tables);
}

static evseat_rc copy_routes(evseat *seat, evseat_report *report) {
    const ev_application *foreign = seat->foreign->application;
    size_t bytes = ((size_t)foreign->route_count + foreign->retired_count) * sizeof(ev_route);
    ev_route *routes = seat->room.tables;
    evseat_size size = {.needed = bytes, .room = seat->room.table_bytes};
    if (evseat_fits(report, EVSEAT_TABLES, size) != EVSEAT_OK) return EVSEAT_TABLES;
    if (foreign->route_count > 0) memcpy(routes, foreign->routes, foreign->route_count * sizeof *routes);
    if (foreign->retired_count > 0) {
        memcpy(routes + foreign->route_count, foreign->retired, foreign->retired_count * sizeof *routes);
    }
    seat->application.routes = foreign->route_count > 0 ? routes : NULL;
    seat->application.retired = foreign->retired_count > 0 ? routes + foreign->route_count : NULL;
    seat->tables_used = bytes;
    return EVSEAT_OK;
}

static bool is_asked(const evseat *seat, const evseat_args *args) {
    return seat != NULL && args != NULL && args->foreign != NULL && args->known != NULL && args->room != NULL;
}

evseat_rc evseat_begin(evseat *seat, const evseat_args *args, evseat_report *report) {
    if (report == NULL) return EVSEAT_ARG;
    memset(report, 0, sizeof *report);
    if (!is_asked(seat, args)) return evseat_fail(report, EVSEAT_ARG, EVGRAFT_NONE);
    memset(seat, 0, sizeof *seat);
    if (!room_is_sound(args->room)) return evseat_fail(report, EVSEAT_ARG, EVGRAFT_NONE);
    if (!is_whole(args->foreign->application)) return evseat_fail(report, EVSEAT_NOT_WHOLE, EVGRAFT_NONE);
    if (brings_memory(args->foreign) || brings_ports(args->foreign)) {
        return evseat_fail(report, EVSEAT_MEMORY_GIVEN, EVGRAFT_NONE);
    }
    seat->foreign = args->foreign;
    seat->room = *args->room;
    seat->application = *args->foreign->application;
    seat->application.systems = &seat->apps[1];
    seat->apps[0] = args->known;
    return copy_routes(seat, report);
}
