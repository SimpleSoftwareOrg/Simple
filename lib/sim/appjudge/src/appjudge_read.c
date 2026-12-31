#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/mod/ui/catalog/ui_catalog.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/sim/appjudge/src/appjudge_internal.h"

static const char FILE_NAME[] = "events.raw";

static bool of_the_clock(const ev_entry *entry) {
    return entry == &clock_tick_entry || entry == &clock_wake_entry;
}

static bool of_a_window(const ev_entry *entry) {
    return entry == &ui_opened_entry || entry == &ui_viewer_entry;
}

static bool of_the_socket(const ev_entry *entry) {
    return of_a_window(entry) || entry == &ui_closed_entry;
}

static bool of_the_screen(const ev_entry *entry) {
    return entry == &ui_action_entry || of_the_socket(entry);
}

static bool of_a_coming(const ev_entry *entry) {
    return of_a_window(entry) || entry == &http_received_entry || entry == &http_refused_entry;
}

static bool of_a_leaving(const ev_entry *entry) {
    return entry == &ui_closed_entry || entry == &http_closed_entry;
}

static void press_see(appjudge *judge, const rawfile_record *record) {
    appjudge_press *press;
    ui_action action;
    if (record->type != RAWFILE_EVENT || record->head.len < sizeof action) return;
    if (judge->press_count >= APPJUDGE_PRESSES) {
        appjudge_pass_over(judge, APPJUDGE_NO_END, NULL);
        return;
    }
    memcpy(&action, record->payload, sizeof action);
    press = &judge->presses[judge->press_count];
    judge->press_count++;
    *press = (appjudge_press){.seq = record->head.seq, .conn = action.conn, .system = record->system - 1u};
}

static void step_see(appjudge *judge, const rawfile_record *record, const ev_entry *entry) {
    if (!judge->counting) return;
    judge->records++;
    if (record->head.kind == EV_KIND_STARTED) judge->cut = true;
    if (entry == &ui_action_entry) press_see(judge, record);
    if (!of_the_clock(entry) && !of_the_screen(entry)) judge->others++;
}

static void visitor_see(appjudge *judge, const rawfile_record *record, const ev_entry *entry) {
    bool on_socket = of_the_socket(entry);
    uint64_t conn = 0;
    if (record->head.len >= sizeof conn) memcpy(&conn, record->payload, sizeof conn);
    if (judge->visitors > 0 && of_a_leaving(entry) && conn == judge->visitor && on_socket == judge->on_socket) return;
    judge->visitors++;
    judge->visitor = conn;
    judge->on_socket = on_socket;
}

static void origin_see(appjudge *judge, const rawfile_record *record, const ev_entry *entry) {
    if (record->head.cause != 0) return;
    judge->origin = APPJUDGE_BY_OTHER;
    if (!of_a_coming(entry) && !of_a_leaving(entry)) return;
    judge->origin = APPJUDGE_BY_VISITOR;
    visitor_see(judge, record, entry);
}

static void note_see(appjudge *judge, const rawfile_record *record, const ev_entry *entry) {
    appjudge_note *note = &judge->note;
    uint16_t system = record->system;
    system--;
    if (record->head.kind == EV_KIND_STARTED) {
        judge->visiting = false;
        note->started = true;
        note->calls_open = note->calls_open || judge->call_count > 0;
    }
    if (judge->visiting || note->held) appjudge_states_touch(judge, system, entry);
}

static void see(appjudge *judge, const rawfile_record *record) {
    const ev_entry *entry;
    uint16_t system = record->system;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return;
    system--;
    entry = evwire_kind_entry(judge->application, system, record->head.kind);
    origin_see(judge, record, entry);
    note_see(judge, record, entry);
    step_see(judge, record, entry);
    appjudge_call_see(judge, record, entry);
}

static bool fill(appjudge *judge, const ports_kfs_t *files, uint64_t offset) {
    core_str_t name = {FILE_NAME, sizeof FILE_NAME - 1u};
    size_t held = 0;
    judge->window_at = offset;
    judge->window_held = 0;
    if (files->ops->read_at(files->ctx, name, (ports_kfs_window_t){offset, judge->window, sizeof judge->window}, &held) != PORTS_KFS_OK) {
        return false;
    }
    judge->window_held = held;
    return true;
}

static bool held_record(const appjudge *judge, uint64_t offset, rawfile_record *record) {
    uint64_t skip = offset - judge->window_at;
    uint32_t left;
    if (offset < judge->window_at || skip >= judge->window_held) return false;
    left = core_at_most_u32(judge->window_held - skip, sizeof judge->window);
    return rawfile_parse(judge->window + skip, left, offset, record);
}

static bool record_at(appjudge *judge, const ports_kfs_t *files, uint64_t offset, rawfile_record *record) {
    return held_record(judge, offset, record) ||
           (fill(judge, files, offset) && held_record(judge, offset, record));
}

static uint64_t group_end(appjudge *judge, const ports_kfs_t *files) {
    uint64_t offset = judge->offset;
    rawfile_record record;
    while (record_at(judge, files, offset, &record)) {
        offset += record.size;
        if (record.type == RAWFILE_COMMIT) return offset;
    }
    return judge->offset;
}

static void group_see(appjudge *judge, const ports_kfs_t *files, uint64_t end) {
    rawfile_record record;
    while (judge->offset < end && record_at(judge, files, judge->offset, &record)) {
        judge->offset += record.size;
        see(judge, &record);
    }
}

bool appjudge_read(appjudge *judge, hostsim *sim) {
    ports_kfs_t files = hostsim_files(sim, HOSTSIM_PLACE_DATA);
    uint64_t end;
    if (files.ops == NULL || !fill(judge, &files, judge->offset)) return false;
    end = group_end(judge, &files);
    while (end > judge->offset) {
        group_see(judge, &files, end);
        end = group_end(judge, &files);
    }
    return true;
}
