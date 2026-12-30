#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evtake/src/evtake_internal.h"

static const char *const RESULT_NAMES[] = {
    "ok",
    "argument",
    "not-input",
    "input-invalid",
    "bound",
    "framing",
    "input-mismatch",
    "system",
    "type",
    "sequence",
    "cause",
    "time",
    "version",
    "kind",
    "not-emitted",
    "too-many",
    "layout",
    "values",
    "no-room",
};

static const char UNKNOWN_RESULT[] = "unknown-result";

_Static_assert(sizeof RESULT_NAMES / sizeof RESULT_NAMES[0] == EVTAKE_NO_ROOM + 1, "one name per result");

const char *evtake_result_name(evtake_rc result) {
    if ((uint32_t)result > (uint32_t)EVTAKE_NO_ROOM) return UNKNOWN_RESULT;
    return RESULT_NAMES[result];
}

void evtake_fail(evtake_work *work, evtake_rc result, uint32_t record, uint16_t kind) {
    work->report.result = result;
    work->report.record = record;
    work->report.kind = kind;
}

static evtake_rc check_emitted_head(const evtake_work *work, uint32_t index, const rawfile_record *record) {
    uint32_t own_system = (uint32_t)work->input->system + 1u;
    if (record->system != own_system) return EVTAKE_SYSTEM;
    if (record->type != RAWFILE_EVENT) return EVTAKE_TYPE;
    if (record->head.seq != work->input->head.seq + index) return EVTAKE_SEQUENCE;
    if (record->head.cause < work->input->head.seq || record->head.cause >= record->head.seq) return EVTAKE_CAUSE;
    if (record->head.time_us != work->input->head.time_us) return EVTAKE_TIME;
    if (record->head.reserved != 0) return EVTAKE_VERSION;
    return EVTAKE_OK;
}

static evtake_rc check_emitted_payload(evtake_work *work, uint32_t offset, const rawfile_record *record) {
    const evplan_kind *row = evplan_kind_of(work->plan, work->input->system, record->head.kind);
    evtake_rc emitted;
    if (row == NULL) return EVTAKE_KIND;
    if ((row->flags & EVPLAN_EMITTED) == 0) return EVTAKE_NOT_EMITTED;
    emitted = evtake_check_emit(work, offset, record);
    if (emitted != EVTAKE_OK) return emitted;
    if (evcat_layout(row->entry, record->payload, record->head.len) != EVCAT_VALID) return EVTAKE_LAYOUT;
    if (evcat_values(row->entry, record->payload, record->head.len) != EVCAT_VALID) return EVTAKE_VALUES;
    return EVTAKE_OK;
}

static uint16_t record_kind(const rawfile_record *record) {
    if (record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED) return record->head.kind;
    return EV_NO_KIND;
}

static bool check_record(evtake_work *work, uint32_t offset, uint32_t index, rawfile_record *record) {
    evtake_rc reason;
    if (!rawfile_parse(work->bytes + offset, work->bytes_len - offset, offset, record)) {
        evtake_fail(work, EVTAKE_FRAMING, index, EV_NO_KIND);
        return false;
    }
    if (index == 0) {
        if (evtake_input_matches(work->input, work->bytes, record)) return true;
        evtake_fail(work, EVTAKE_INPUT_MISMATCH, 0, record_kind(record));
        return false;
    }
    reason = check_emitted_head(work, index, record);
    if (reason == EVTAKE_OK) reason = check_emitted_payload(work, offset, record);
    if (reason != EVTAKE_OK) {
        evtake_fail(work, reason, index, record_kind(record));
        return false;
    }
    return true;
}

static bool check_all_records(evtake_work *work, uint32_t *count) {
    uint32_t offset = 0;
    uint32_t index = 0;
    if (work->bytes_len == 0 || work->bytes_len % EV_ALIGN != 0) {
        evtake_fail(work, EVTAKE_FRAMING, 0, EV_NO_KIND);
        return false;
    }
    while (offset < work->bytes_len) {
        rawfile_record record;
        if (!check_record(work, offset, index, &record)) return false;
        offset += record.size;
        index++;
    }
    *count = index;
    return true;
}

static void fold_all_records(const evplan *plan, uint16_t system, const unsigned char *start, uint32_t bytes_len) {
    uint32_t offset = 0;
    while (offset < bytes_len) {
        rawfile_record record;
        ev_head head;
        if (!rawfile_parse(start + offset, bytes_len - offset, offset, &record)) return;
        head = evstep_head_of(&record);
        evstep_fold(plan, system, &head, record.payload);
        offset += record.size;
    }
}

static evtake_rc finish_report(evtake_report *target, const evtake_work *work) {
    if (target != NULL) *target = work->report;
    return work->report.result;
}

static void init_work(evtake_work *work, const evtake_args *args) {
    memset(work, 0, sizeof *work);
    work->plan = args->plan;
    work->input = args->input;
    work->bytes = args->bytes;
    work->bytes_len = args->bytes_len;
    work->area = args->area;
    evtake_fail(work, EVTAKE_OK, EVTAKE_NO_RECORD, EV_NO_KIND);
}

static void commit_and_fold(evtake_work *work, uint32_t records) {
    uint32_t start = work->area->used;
    fold_all_records(work->plan, work->input->system, work->bytes, work->bytes_len);
    memmove(work->area->bytes + start, work->bytes, work->bytes_len);
    work->area->used = start + work->bytes_len;
    work->report.start = start;
    work->report.bytes = work->bytes_len;
    work->report.records = records;
    work->report.next_seq = work->input->head.seq + records;
}

static evtake_rc fail_null_args(evtake_report *report) {
    if (report != NULL) {
        *report = (evtake_report){.result = EVTAKE_ARG, .record = EVTAKE_NO_RECORD, .kind = EV_NO_KIND};
    }
    return EVTAKE_ARG;
}

evtake_rc evtake_take(const evtake_args *args, evtake_report *report) {
    evtake_work work;
    evtake_rc entry_rc;
    uint32_t records = 0;
    if (args == NULL) return fail_null_args(report);
    init_work(&work, args);
    entry_rc = evtake_check_entry(&work);
    if (entry_rc != EVTAKE_OK) {
        evtake_fail(&work, entry_rc, EVTAKE_NO_RECORD, EV_NO_KIND);
        return finish_report(report, &work);
    }
    if (!check_all_records(&work, &records)) return finish_report(report, &work);
    if ((uint64_t)work.area->cap - work.area->used < work.bytes_len) {
        evtake_fail(&work, EVTAKE_NO_ROOM, EVTAKE_NO_RECORD, EV_NO_KIND);
        return finish_report(report, &work);
    }
    commit_and_fold(&work, records);
    return finish_report(report, &work);
}
