#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdry/src/evdry_internal.h"

static bool origin_valid(const evdry *dry, const rawfile_record *record) {
    if (record->type != RAWFILE_RECEIVED) return true;
    return record->origin.system != 0 && record->origin.system != (uint32_t)dry->system_index + 1u;
}

static bool seq_matches(const evdry *dry, uint64_t seq) {
    if (dry->next_seq == 0 || dry->next_seq == UINT64_MAX) return false;
    return seq == dry->next_seq;
}

static evdry_rc check_frame(const evdry *dry, const rawfile_record *record) {
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return EVDRY_RECORD_TYPE;
    if (record->system != (uint32_t)dry->system_index + 1u) return EVDRY_SYSTEM;
    return origin_valid(dry, record) ? EVDRY_OK : EVDRY_ARG;
}

static evdry_rc check_payload(const evdry *dry, const rawfile_record *record) {
    const evplan_kind *row;
    if (record->head.len > EV_MAX_PAYLOAD_BYTES) return EVDRY_INVALID;
    if (record->payload == NULL && record->head.len > 0) return EVDRY_INVALID;
    row = evplan_kind_of(&dry->true_plan, dry->system_index, record->head.kind);
    if (row == NULL || row->entry == NULL) return EVDRY_UNKNOWN_KIND;
    if (evcat_layout(row->entry, record->payload, record->head.len) != EVCAT_VALID) return EVDRY_INVALID;
    return EVDRY_OK;
}

static evdry_rc check_numbered(const evdry *dry, const rawfile_record *record) {
    evdry_rc frame;
    if (dry == NULL || !dry->open || record == NULL) return EVDRY_ARG;
    frame = check_frame(dry, record);
    if (frame != EVDRY_OK) return frame;
    return seq_matches(dry, record->head.seq) ? EVDRY_OK : EVDRY_SEQUENCE;
}

static void fold_record(const evdry *dry, const rawfile_record *record) {
    ev_head head = evstep_head_of(record);
    evstep_fold(&dry->true_plan, dry->system_index, &head, record->payload);
}

evdry_rc evdry_take(evdry *dry, const rawfile_record *record) {
    evdry_rc checked = check_numbered(dry, record);
    if (checked == EVDRY_OK) checked = check_payload(dry, record);
    if (checked != EVDRY_OK) return checked;
    fold_record(dry, record);
    dry->next_seq += 1u;
    return EVDRY_OK;
}

evdry_rc evdry_skip(evdry *dry, const rawfile_record *record) {
    evdry_rc checked = check_numbered(dry, record);
    if (checked == EVDRY_OK) dry->next_seq += 1u;
    return checked;
}

evdry_rc evdry_add(evdry *dry, const rawfile_record *record) {
    evdry_rc checked;
    if (dry == NULL || !dry->open || record == NULL) return EVDRY_ARG;
    checked = check_frame(dry, record);
    if (checked == EVDRY_OK) checked = check_payload(dry, record);
    if (checked == EVDRY_OK) fold_record(dry, record);
    return checked;
}
