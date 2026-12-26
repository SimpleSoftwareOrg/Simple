#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhandback/src/evhandback_internal.h"

typedef struct evhandback_scan {
    evhandback_report *report;
    uint16_t max_reason;
    uint64_t records;
    bool malformed;
    bool noted_place;
} evhandback_scan;

static uint16_t read_reason(const unsigned char *payload) {
    ev_step_refused refused;
    memcpy(&refused, payload, sizeof refused);
    return refused.reason;
}

static uint16_t record_system(const rawfile_record *record) {
    uint16_t system = record->system;
    if (system == 0) return EVHOST_NONE;
    system--;
    return system;
}

static void note_first_place(evhandback_scan *scan, const rawfile_record *record) {
    if (scan->noted_place) return;
    scan->noted_place = true;
    scan->report->system = record_system(record);
    scan->report->seq = record->head.seq;
    scan->report->offset = record->offset;
}

static evhandback_unknown_reason *find_reason(evhandback_report *report, uint16_t reason) {
    for (uint16_t index = 0; index < report->unknown_reason_count; index++) {
        if (report->unknown_reasons[index].reason == reason) return &report->unknown_reasons[index];
    }
    return NULL;
}

static void note_reason(evhandback_scan *scan, const rawfile_record *record, uint16_t reason) {
    evhandback_report *report = scan->report;
    evhandback_unknown_reason *row = find_reason(report, reason);
    uint16_t slot = report->unknown_reason_count;
    note_first_place(scan, record);
    report->unknown_refusals++;
    if (row != NULL) {
        row->count++;
        return;
    }
    if (slot >= EVHANDBACK_MAX_UNKNOWN_REASONS) {
        report->more_unknown_reasons = true;
        return;
    }
    report->unknown_reasons[slot] = (evhandback_unknown_reason){.reason = reason, .count = 1};
    report->unknown_reason_count = slot + 1u;
}

static bool inspect_refusal(evhandback_scan *scan, const rawfile_record *record) {
    uint16_t reason;
    if (record->payload == NULL || record->head.len != sizeof(ev_step_refused)) {
        scan->malformed = true;
        scan->report->malformed_refusal = true;
        scan->report->file_result = RAWFILE_CORRUPT;
        note_first_place(scan, record);
        return false;
    }
    reason = read_reason(record->payload);
    if (reason == 0 || reason > scan->max_reason) note_reason(scan, record, reason);
    return true;
}

static bool visit_record(void *context, const rawfile_record *record) {
    evhandback_scan *scan = context;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return true;
    scan->records++;
    if (record->head.kind == EV_KIND_STEP_REFUSED) return inspect_refusal(scan, record);
    return true;
}

static evhandback_verdict finish_scan(const evhandback_scan *scan, rawfile_rc result, bool poisoned,
                                      evhandback_report *report) {
    if (scan->malformed) return EVHANDBACK_IO;
    if (result != RAWFILE_OK) {
        report->file_result = result;
        return result == RAWFILE_ARG ? EVHANDBACK_ARG : EVHANDBACK_IO;
    }
    if (poisoned) {
        report->file_result = RAWFILE_POISONED;
        return EVHANDBACK_IO;
    }
    return report->unknown_refusals > 0 ? EVHANDBACK_CANNOT_READ : EVHANDBACK_CAN_GO_BACK;
}

evhandback_verdict evhandback_scan_file(const evhandback_scan_args *scan_args, evhandback_report *report) {
    rawfile file;
    rawfile_guard guard = {.poisoned = false};
    rawfile_opened opened;
    evhandback_scan scan = {.report = report, .max_reason = scan_args->max_reason};
    rawfile_open_args args = {.files = scan_args->files, .name = scan_args->name, .guard = &guard,
                              .read_only = true, .buffer = scan_args->buffer,
                              .buffer_bytes = scan_args->buffer_bytes, .visit = visit_record, .context = &scan};
    rawfile_rc result = rawfile_open(&file, &args, &opened);
    if (result == RAWFILE_OK) rawfile_close(&file);
    *scan_args->record_count = scan.records;
    return finish_scan(&scan, result, opened.poisoned, report);
}
