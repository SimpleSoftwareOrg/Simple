#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evtake/src/evtake_internal.h"

_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "evtake expects little-endian records");

static void store16(unsigned char *place, uint16_t value) {
    memcpy(place, &value, sizeof value);
}

static void store32(unsigned char *place, uint32_t value) {
    memcpy(place, &value, sizeof value);
}

static void store64(unsigned char *place, uint64_t value) {
    memcpy(place, &value, sizeof value);
}

static bool origin_holds(const evstep_input *input) {
    uint32_t own_system = (uint32_t)input->system + 1u;
    if (input->origin == NULL) return true;
    return input->origin->system != 0 && input->origin->system != own_system;
}

static bool seq_and_head_hold(const evstep_input *input) {
    if (input->head.seq == 0 || input->head.seq > UINT64_MAX - EV_MAX_STEP_BYTES) return false;
    if (input->head.reserved != 0 || input->head.len > EV_MAX_PAYLOAD_BYTES) return false;
    if (input->payload == NULL && input->head.len > 0) return false;
    return origin_holds(input);
}

static bool input_args_hold(const evtake_work *work) {
    if (work->input == NULL || work->plan == NULL || work->area == NULL || work->bytes == NULL) return false;
    if (work->input->system >= evplan_system_count(work->plan)) return false;
    if (work->bytes_len > EV_MAX_STEP_BYTES) return false;
    return seq_and_head_hold(work->input);
}

static bool area_args_hold(const evtake_work *work) {
    const evstep_area *area = work->area;
    if (area->bytes == NULL) return false;
    return area->used % EV_ALIGN == 0 && area->used <= area->cap;
}

static bool is_input_kind(const evplan_kind *row, const evstep_input *input) {
    if (input->origin == NULL) return (row->flags & EVPLAN_INPUT) != 0;
    return (row->flags & EVPLAN_ROUTED_IN) != 0 || input->head.kind == EV_KIND_STEP_REFUSED;
}

static bool input_payload_valid(const ev_entry *entry, const evstep_input *input) {
    if (evcat_layout(entry, input->payload, input->head.len) != EVCAT_VALID) return false;
    return input->stored || evcat_values(entry, input->payload, input->head.len) == EVCAT_VALID;
}

evtake_rc evtake_check_entry(evtake_work *work) {
    const evplan_kind *row;
    bool routed;
    if (!input_args_hold(work) || !area_args_hold(work)) return EVTAKE_ARG;
    routed = work->input->origin != NULL;
    row = evplan_kind_of(work->plan, work->input->system, work->input->head.kind);
    work->bound = evplan_step_bound(work->plan, work->input->system, work->input->head.kind, routed);
    if (row == NULL || !is_input_kind(row, work->input)) return EVTAKE_NOT_INPUT;
    if (!input_payload_valid(row->entry, work->input)) return EVTAKE_INPUT_INVALID;
    if ((uint64_t)work->bytes_len > work->bound) return EVTAKE_BOUND;
    return EVTAKE_OK;
}

static void write_origin(const evstep_input *input, unsigned char *expected) {
    if (input->origin == NULL) {
        expected[RAWFILE_TYPE_AT] = RAWFILE_EVENT;
        return;
    }
    expected[RAWFILE_TYPE_AT] = RAWFILE_RECEIVED;
    store32(expected + RAWFILE_DETAIL_AT, input->origin->system);
    store64(expected + RAWFILE_ORIGIN_SEQ_AT, input->origin->seq);
    store64(expected + RAWFILE_ORIGIN_OFFSET_AT, input->origin->offset);
}

static uint32_t build_expected_head(const evstep_input *input, uint32_t size, unsigned char *expected) {
    uint16_t system_number = input->system;
    uint32_t head_at = input->origin == NULL ? RAWFILE_EVENT_HEAD_AT : RAWFILE_RECEIVED_HEAD_AT;
    uint64_t time_bits = 0;
    system_number++;
    memset(expected, 0, EVTAKE_RECEIVED_PAYLOAD_AT);
    store32(expected + RAWFILE_SIZE_AT, size);
    store16(expected + RAWFILE_SYSTEM_AT, system_number);
    write_origin(input, expected);
    store32(expected + head_at, input->head.len);
    store16(expected + head_at + RAWFILE_HEAD_KIND_AT, input->head.kind);
    store64(expected + head_at + RAWFILE_HEAD_SEQ_AT, input->head.seq);
    memcpy(&time_bits, &input->head.time_us, sizeof time_bits);
    store64(expected + head_at + RAWFILE_HEAD_TIME_AT, time_bits);
    return head_at + EV_HEAD_BYTES;
}

bool evtake_input_matches(const evstep_input *input, const unsigned char *bytes, const rawfile_record *record) {
    unsigned char expected[EVTAKE_RECEIVED_PAYLOAD_AT];
    rawfile_type type = input->origin == NULL ? RAWFILE_EVENT : RAWFILE_RECEIVED;
    uint32_t expected_size = rawfile_event_bytes(type, input->head.len);
    uint32_t payload_at;
    if (expected_size == 0 || record->size != expected_size) return false;
    payload_at = build_expected_head(input, expected_size, expected);
    if (memcmp(bytes + EVTAKE_CRC_BYTES, expected + EVTAKE_CRC_BYTES, payload_at - EVTAKE_CRC_BYTES) != 0) {
        return false;
    }
    if (input->head.len == 0) return true;
    return memcmp(bytes + payload_at, input->payload, input->head.len) == 0;
}
