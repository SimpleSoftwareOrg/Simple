#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/fleet/app/fleet_app.h"
#include "apps/fleet/list/fleetlist.h"

static bool is_own_event(const fleetlist *list, const rawfile_record *record) {
    return record->type == RAWFILE_EVENT && record->system == FLEET_HEAD + 1 && evlink_starts(&list->links) > 0;
}

static fleetlist_rc print_record(const fleetlist *list, const rawfile_record *record) {
    char line[FLEETLIST_LINE_BYTES];
    size_t length;
    if (!is_own_event(list, record) || !fleetlist_line(&record->head, record->payload, line)) return FLEETLIST_FOREIGN;
    length = strlen(line);
    if (length > 0 && !list->args.write(list->args.context, line, length)) return FLEETLIST_OUTPUT;
    return FLEETLIST_OK;
}

static bool visit_record(void *context, const rawfile_record *record) {
    fleetlist *list = context;
    if (evlink_apply(&list->links, record) != EVLINK_OK) list->result = FLEETLIST_FOREIGN;
    else if (record->type != RAWFILE_OPEN) list->result = print_record(list, record);
    return list->result == FLEETLIST_OK;
}

static bool prepare(fleetlist *list, uint32_t buffer_bytes) {
    evwire_report report;
    evplan_args plan = {.application = &fleet_application, .mode = EVWIRE_STRICT, .tables = fleet_host.tables};
    evlink_args links = {.plan = &list->plan, .file = &list->file, .windows = fleet_host.memory.bytes + buffer_bytes,
                         .window_bytes = fleet_host.window_bytes, .replay = true};
    return evplan_build(&list->plan, &plan, &report) == EVPLAN_OK && evlink_init(&list->links, &links);
}

static fleetlist_rc result_of(const fleetlist *list, rawfile_rc opened) {
    if (list->result != FLEETLIST_OK || opened == RAWFILE_OK) return list->result;
    if (opened == RAWFILE_MISSING) return FLEETLIST_MISSING;
    return opened == RAWFILE_CORRUPT || opened == RAWFILE_ARG ? FLEETLIST_FOREIGN : FLEETLIST_READ;
}

fleetlist_rc fleetlist_run(fleetlist *list, const fleetlist_args *args) {
    uint32_t buffer_bytes = fleet_host.group_bytes + RAWFILE_COMMIT_BYTES;
    rawfile_open_args open = {.files = args->files, .name = fleet_host.file_name, .guard = &list->guard, .read_only = true,
                              .buffer = fleet_host.memory.bytes, .buffer_bytes = buffer_bytes, .visit = visit_record,
                              .context = list};
    rawfile_rc opened;
    memset(list, 0, sizeof *list);
    list->args = *args;
    if (!prepare(list, buffer_bytes)) return FLEETLIST_READ;
    opened = rawfile_open(&list->file, &open, &list->opened);
    rawfile_close(&list->file);
    return result_of(list, opened);
}
