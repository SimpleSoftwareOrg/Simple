#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "tools/measure/file/tests/measurekit.h"

enum { KIT_NUMBERS = 65536, KIT_KNOWN = 256 };

typedef struct kit_reading {
    measurekit_tally tally;
    uint32_t known[KIT_KNOWN];
    uint32_t known_count;
    uint64_t last[MEASUREFILE_OWN + 1];
    uint64_t records;
    bool closed;
    ports_kfs_dirent_t entry;
} kit_reading;

static kit_reading reading;
static bool kit_seen[KIT_NUMBERS];
static _Alignas(EV_ALIGN) unsigned char kit_window[RAWFILE_MIN_GROUP_BYTES + RAWFILE_COMMIT_BYTES];

static const ev_entry *entry_of(const rawfile_record *record) {
    uint32_t index = (uint32_t)record->head.kind - MEASUREFILE_FIRST_KIND;
    return index < measure_library.entry_count ? measure_library.entries[index] : NULL;
}

static bool source_is_known(const ev_entry *entry, const rawfile_record *record) {
    uint32_t source;
    memcpy(&source, record->payload, sizeof source);
    if (entry == &measure_source_entry && reading.known_count < KIT_KNOWN) reading.known[reading.known_count++] = source;
    for (uint32_t index = 0; index < reading.known_count; index++) {
        if (reading.known[index] == source) return true;
    }
    return false;
}

static bool is_right(const ev_entry *entry, const rawfile_record *record) {
    if (entry == NULL || record->type != RAWFILE_EVENT || record->system > MEASUREFILE_OWN || reading.closed) return false;
    if (evcat_layout(entry, record->payload, record->head.len) != EVCAT_VALID) return false;
    if (evcat_values(entry, record->payload, record->head.len) != EVCAT_VALID) return false;
    return record->head.seq > reading.last[record->system] && source_is_known(entry, record);
}

static void read_own(const ev_entry *entry, const rawfile_record *record) {
    measure_lost lost;
    measure_closed closed;
    if (entry == &measure_lost_entry) {
        memcpy(&lost, record->payload, sizeof lost);
        reading.tally.dropped += lost.dropped;
        reading.tally.total = lost.total;
        reading.tally.wrong += lost.stage != MEASURE_LOST_BY_FILE;
        return;
    }
    memcpy(&closed, record->payload, sizeof closed);
    reading.closed = true;
    reading.tally.closed++;
    reading.tally.wrong += entry != &measure_closed_entry || closed.records != reading.records;
}

static void read_said(const ev_entry *entry, const rawfile_record *record) {
    bool *seen = &kit_seen[record->head.seq % KIT_NUMBERS];
    bool source = entry == &measure_source_entry;
    reading.tally.sources += source ? 1u : 0u;
    reading.tally.said += source ? 0u : 1u;
    reading.tally.wrong += *seen && !source ? 1u : 0u;
    *seen = true;
}

static bool visit(void *context, const rawfile_record *record) {
    const ev_entry *entry = entry_of(record);
    uint32_t group = (uint32_t)(record->offset + record->size - record->group);
    (void)context;
    if (!is_right(entry, record)) {
        reading.tally.wrong++;
        return true;
    }
    if (record->system == MEASUREFILE_OWN) read_own(entry, record);
    else read_said(entry, record);
    reading.last[record->system] = record->head.seq;
    reading.records++;
    reading.tally.largest = group > reading.tally.largest ? group : reading.tally.largest;
    return true;
}

static void read_file(ports_kfs_t folder, core_str_t name) {
    rawfile raw;
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = {.files = folder, .name = name, .guard = &guard, .read_only = true, .buffer = kit_window,
                              .buffer_bytes = sizeof kit_window, .visit = visit};
    reading.known_count = 0;
    memset(reading.last, 0, sizeof reading.last);
    reading.records = 0;
    reading.closed = false;
    reading.tally.files++;
    reading.tally.wrong += rawfile_open(&raw, &args, &opened) != RAWFILE_OK;
    reading.tally.groups += opened.groups;
}

static uint32_t next_name(ports_kfs_t folder, core_str_t after, ports_kfs_dirent_t *entry, bool *more) {
    uint32_t count = 0;
    ports_kfs_err_t result = folder.ops->list(folder.ctx, after, (ports_kfs_page_t){entry, 1, &count, more});
    return result == PORTS_KFS_OK ? count : 0u;
}

measurekit_tally measurekit_read(ports_kfs_t folder, uint32_t start) {
    char last[PORTS_KFS_NAME_MAX];
    bool more = true;
    memset(&reading, 0, sizeof reading);
    reading.entry = (ports_kfs_dirent_t){.name = "m-", .name_len = 2};
    memset(kit_seen, 0, sizeof kit_seen);
    while (more) {
        core_str_t after = {last, reading.entry.name_len};
        int64_t at_ms = 0;
        uint32_t found = 0;
        memcpy(last, reading.entry.name, reading.entry.name_len);
        if (next_name(folder, after, &reading.entry, &more) == 0u) break;
        after = (core_str_t){reading.entry.name, reading.entry.name_len};
        if (measurefile_name_read(after, &at_ms, &found) && found == start) read_file(folder, after);
    }
    return reading.tally;
}

bool measurekit_balanced(const measurekit_run *run, ports_kfs_t folder) {
    measurekit_tally tally = measurekit_read(folder, run->file.start);
    if (tally.wrong > 0u || tally.dropped != run->file.lost_told) return false;
    return tally.said + run->file.lost + run->file.said == run->given;
}
