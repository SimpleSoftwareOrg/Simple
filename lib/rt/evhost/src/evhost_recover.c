#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evhost/src/evhost_internal.h"

static const evhost_rc FILE_RESULTS[] = {
    [RAWFILE_OK] = EVHOST_OK,          [RAWFILE_END] = EVHOST_IO,       [RAWFILE_ARG] = EVHOST_GROUP,
    [RAWFILE_MISSING] = EVHOST_IO,     [RAWFILE_IO] = EVHOST_IO,        [RAWFILE_NO_SPACE] = EVHOST_NO_SPACE,
    [RAWFILE_CORRUPT] = EVHOST_CORRUPT, [RAWFILE_REFUSED] = EVHOST_IO,  [RAWFILE_CLOSED] = EVHOST_IO,
    [RAWFILE_POISONED] = EVHOST_POISONED, [RAWFILE_DAMAGED] = EVHOST_DAMAGED, [RAWFILE_UNSAVED] = EVHOST_UNSAVED,
    [RAWFILE_PLACE] = EVHOST_PLACE,
};

static const evhost_rc LINK_RESULTS[] = {
    [EVLINK_OK] = EVHOST_OK,           [EVLINK_END] = EVHOST_LINKS,     [EVLINK_ARG] = EVHOST_LINKS,
    [EVLINK_IO] = EVHOST_IO,           [EVLINK_CORRUPT] = EVHOST_CORRUPT, [EVLINK_CATALOG] = EVHOST_CATALOG,
    [EVLINK_SYSTEMS] = EVHOST_SYSTEMS, [EVLINK_ORDER] = EVHOST_LINKS,   [EVLINK_BACKFILL] = EVHOST_LINKS,
    [EVLINK_SKIPPED] = EVHOST_LINKS,   [EVLINK_MISMATCH] = EVHOST_LINKS, [EVLINK_IMPORT] = EVHOST_LINKS,
    [EVLINK_DROPPED] = EVHOST_LINKS,   [EVLINK_UNSAFE] = EVHOST_LINKS, [EVLINK_ROUTES_FULL] = EVHOST_LINKS,
    [EVLINK_LATER] = EVHOST_LINKS,
};

evhost_rc evhost_file_failure(rawfile_rc result) {
    if ((uint32_t)result >= sizeof FILE_RESULTS / sizeof FILE_RESULTS[0]) return EVHOST_IO;
    return FILE_RESULTS[result];
}

evhost_rc evhost_link_failure(evlink_rc result) {
    if ((uint32_t)result >= sizeof LINK_RESULTS / sizeof LINK_RESULTS[0]) return EVHOST_LINKS;
    return LINK_RESULTS[result];
}

static evhost_rc apply_link(evhost_walk *walk, const rawfile_record *record) {
    evlink_rc result = evlink_apply(&walk->host->links, record);
    walk->report->links = result;
    return evhost_link_failure(result);
}

static evhost_rc check_known(const evhost *host, const rawfile_record *record, uint16_t system, bool *skip) {
    const evplan_kind *kind = evplan_kind_of(&host->plan, system, record->head.kind);
    if (kind == NULL && evlink_ahead_covers(&host->links, system, record->head.kind)) {
        *skip = true;
        return EVHOST_OK;
    }
    if (kind == NULL || kind->entry == NULL) return EVHOST_SEQUENCE;
    if (evcat_layout(kind->entry, record->payload, record->head.len) != EVCAT_VALID) return EVHOST_SEQUENCE;
    return EVHOST_OK;
}

static evhost_rc check_event(const evhost *host, const rawfile_record *record, bool *skip) {
    uint16_t system = ev_system_place(record->system);
    evhost_rc result = EVHOST_OK;
    *skip = false;
    if (record->system == 0) return EVHOST_SYSTEMS;
    if (system < evplan_system_count(&host->plan)) result = check_known(host, record, system, skip);
    else if (evlink_is_future(&host->links, system)) *skip = true;
    else return EVHOST_SYSTEMS;
    if (result != EVHOST_OK) return result;
    return record->head.seq == host->next_seq[system] ? EVHOST_OK : EVHOST_SEQUENCE;
}

static evhost_rc skip_event(evhost_walk *walk, uint16_t system, uint16_t kind) {
    walk->report->skipped++;
    evhost_skip_note(walk->host, system, kind);
    if (walk->counting || evhost_skip_allowed(&walk->host->config, system, kind)) return EVHOST_OK;
    return EVHOST_UNREAD;
}

static evhost_rc recover_event(evhost_walk *walk, const rawfile_record *record) {
    evhost *host = walk->host;
    uint16_t system = ev_system_place(record->system);
    ev_head head = evstep_head_of(record);
    bool skip = false;
    evhost_rc result = check_event(host, record, &skip);
    if (result == EVHOST_OK) result = apply_link(walk, record);
    if (result != EVHOST_OK) return result;
    if (!skip) evhost_version_note(host, record);
    if (!skip && !walk->counting) evstep_fold(&host->plan, system, &head, record->payload);
    host->next_seq[system] = record->head.seq + 1u;
    walk->report->records++;
    return skip ? skip_event(walk, system, record->head.kind) : EVHOST_OK;
}

bool evhost_walk_visit(void *context, const rawfile_record *record) {
    evhost_walk *walk = context;
    bool stepped = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    evhost_rc result = stepped ? recover_event(walk, record) : apply_link(walk, record);
    if (result == EVHOST_OK) return true;
    walk->result = result;
    walk->report->system = ev_system_place(record->system);
    walk->report->seq = stepped ? record->head.seq : 0;
    walk->report->offset = record->offset;
    return false;
}

static rawfile_open_args open_args(evhost *host, evhost_walk *walk) {
    const evhost_config *config = &host->config;
    rawfile_open_args args;
    memset(&args, 0, sizeof args);
    args.files = config->files;
    args.random = config->random;
    args.name = config->file_name;
    args.guard = config->guard;
    args.group_max = config->group_bytes;
    args.buffer = host->area;
    args.buffer_bytes = host->area_cap;
    args.visit = evhost_walk_visit;
    args.context = walk;
    if (config->resume != NULL) args.begin = config->resume->reader.place;
    return args;
}

static rawfile_rc count_unread(evhost_walk *walk, rawfile_open_args *args, rawfile_opened *opened) {
    evhost_report *report = walk->report;
    rawfile_rc result;
    if (!evhost_layout(walk->host)) return RAWFILE_ARG;
    evhost_skip_forget(walk->host);
    report->records = 0;
    report->skipped = 0;
    report->resumed = false;
    walk->result = EVHOST_OK;
    walk->counting = true;
    args->read_only = true;
    memset(&args->begin, 0, sizeof args->begin);
    result = rawfile_open(&walk->host->file, args, opened);
    if (result == RAWFILE_OK || result == RAWFILE_REFUSED) return result;
    report->system = EVHOST_NONE;
    report->seq = 0;
    report->offset = 0;
    return result;
}

void evhost_report_skipped(const evhost *host, evhost_report *report) {
    report->future_systems = evlink_future_systems(&host->links);
    report->ahead_catalogs = evlink_ahead_catalogs(&host->links);
    report->skipped_kinds = host->skipped_kinds;
    report->skipped_kind_count = host->skipped_kind_count;
    report->more_skipped_kinds = host->more_skipped_kinds;
}

evhost_rc evhost_recover(evhost *host, evhost_report *report) {
    evhost_walk walk = {.host = host, .report = report, .result = EVHOST_OK, .counting = false};
    rawfile_open_args args = open_args(host, &walk);
    rawfile_opened opened = {.records = 0, .groups = 0, .end = 0, .torn_bytes = 0, .created = false};
    rawfile_rc result = rawfile_open(&host->file, &args, &opened);
    bool unread = result == RAWFILE_REFUSED && walk.result == EVHOST_UNREAD;
    if (unread) result = count_unread(&walk, &args, &opened);
    report->file = result;
    report->torn_bytes = opened.torn_bytes;
    report->saved = opened.saved;
    report->saved_at = opened.saved_at;
    evhost_report_skipped(host, report);
    memset(host->area, 0, host->area_cap);
    if (result == RAWFILE_REFUSED) return walk.result;
    if (unread && result == RAWFILE_OK) return EVHOST_UNREAD;
    return evhost_file_failure(result);
}
