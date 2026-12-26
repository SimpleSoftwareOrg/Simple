#include <string.h>

#include "lib/base/core/str.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/guardhost/tests/guardhost.h"

enum { READ_BYTES = 2 * RAWFILE_MAX_RECORD_BYTES + 4 * 65536 };

static void note_many(guardhost_log *log, const rawfile_record *record) {
    log->many++;
    log->many_cause = record->head.cause;
    log->refused_before_many = log->refused;
    memcpy(&log->last_many, record->payload, sizeof log->last_many);
}

static bool note_record(void *context, const rawfile_record *record) {
    guardhost_log *log = context;
    uint16_t kind = record->head.kind;
    if (record->type != RAWFILE_EVENT) return true;
    if (kind == EV_KIND_STARTED) log->started++;
    if (kind == EV_KIND_STARTED) log->start_seq = record->head.seq;
    if (kind == EV_KIND_STEP_REFUSED) log->refused++;
    if (kind == GUARDHOST_QUIET) log->quiet++;
    if (kind == GUARDHOST_MANY) note_many(log, record);
    return true;
}

bool guardhost_read(guardhost_log *log) {
    static _Alignas(8) unsigned char buffer[READ_BYTES];
    rawfile file;
    rawfile_guard guard = {.poisoned = false};
    rawfile_opened opened;
    const rawfile_open_args args = {.files = guardhost_files(), .name = core_str_from_cstr("events"), .guard = &guard,
                                    .read_only = true, .buffer = buffer, .buffer_bytes = sizeof buffer,
                                    .visit = note_record, .context = log};
    memset(log, 0, sizeof *log);
    if (rawfile_open(&file, &args, &opened) != RAWFILE_OK) return false;
    rawfile_close(&file);
    return true;
}

bool guardhost_replay_is_same(void) {
    static evreplay replay;
    static guardhost_room room;
    static stepguard_state kept;
    rawfile_guard guard = {.poisoned = false};
    evreplay_report report;
    const evreplay_config config = {
        .application = &guardhost_application, .files = guardhost_files(), .file_name = core_str_from_cstr("events"),
        .guard = &guard, .tables = guardhost_tables(&room), .memory = room.memory, .memory_bytes = sizeof room.memory,
        .scratch = room.scratch, .scratch_bytes = sizeof room.scratch, .group_bytes = GUARDHOST_GROUP_BYTES,
        .window_bytes = GUARDHOST_WINDOW_BYTES};
    kept = guardhost_guard;
    memset(&guardhost_guard, 0, sizeof guardhost_guard);
    return evreplay_run(&replay, &config, &report) == EVREPLAY_SAME && report.steps > 0 &&
           memcmp(&kept, &guardhost_guard, sizeof kept) == 0;
}
