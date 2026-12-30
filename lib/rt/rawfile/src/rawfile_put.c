#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/rt/rawfile/src/rawfile_internal.h"

static unsigned char type_byte(rawfile_type type) {
    switch (type) {
    case RAWFILE_EVENT: return RAWFILE_EVENT;
    case RAWFILE_RECEIVED: return RAWFILE_RECEIVED;
    case RAWFILE_OPEN: return RAWFILE_OPEN;
    case RAWFILE_COMMIT: return RAWFILE_COMMIT;
    case RAWFILE_IMPORT: return RAWFILE_IMPORT;
    default: return 0;
    }
}

static void put_frame(unsigned char *record, uint32_t size, uint16_t system, rawfile_type type) {
    core_store_le32(record, 0);
    core_store_le32(record + RAWFILE_SIZE_AT, size);
    core_store_le16(record + RAWFILE_SYSTEM_AT, system);
    record[RAWFILE_TYPE_AT] = type_byte(type);
    record[RAWFILE_ZERO_AT] = 0;
}

static void put_head(unsigned char *into, const ev_head *head) {
    uint64_t time_bits;
    memcpy(&time_bits, &head->time_us, sizeof time_bits);
    core_store_le32(into, head->len);
    core_store_le16(into + RAWFILE_HEAD_KIND_AT, head->kind);
    core_store_le16(into + RAWFILE_HEAD_RESERVED_AT, head->reserved);
    core_store_le64(into + RAWFILE_HEAD_SEQ_AT, head->seq);
    core_store_le64(into + RAWFILE_HEAD_CAUSE_AT, head->cause);
    core_store_le64(into + RAWFILE_HEAD_TIME_AT, time_bits);
}

static bool event_is_storable(const rawfile_event *event) {
    if (event->system == 0 || event->head.reserved != 0) return false;
    if (event->origin == NULL) return true;
    return event->origin->system != 0 && event->origin->system != event->system;
}

uint32_t rawfile_event_bytes(rawfile_type type, uint32_t len) {
    uint32_t padded;
    if (len > EV_MAX_PAYLOAD_BYTES) return 0;
    padded = core_at_most_u32(rawfile_round8(len), UINT32_MAX);
    if (type == RAWFILE_EVENT) return RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES + padded;
    if (type == RAWFILE_RECEIVED) return RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES + padded;
    return 0;
}

uint32_t rawfile_put_event(unsigned char *place, uint32_t cap, const rawfile_event *event) {
    rawfile_type type;
    uint32_t size;
    if (!rawfile_aligned(place) || event == NULL || !event_is_storable(event)) return 0;
    type = event->origin == NULL ? RAWFILE_EVENT : RAWFILE_RECEIVED;
    size = rawfile_event_bytes(type, event->head.len);
    if (size == 0 || size > cap) return 0;
    memset(place, 0, size);
    put_frame(place, size, event->system, type);
    if (event->origin == NULL) {
        put_head(place + RAWFILE_EVENT_HEAD_AT, &event->head);
        return size;
    }
    core_store_le32(place + RAWFILE_DETAIL_AT, event->origin->system);
    core_store_le64(place + RAWFILE_ORIGIN_SEQ_AT, event->origin->seq);
    core_store_le64(place + RAWFILE_ORIGIN_OFFSET_AT, event->origin->offset);
    put_head(place + RAWFILE_RECEIVED_HEAD_AT, &event->head);
    return size;
}

uint32_t rawfile_put_body(unsigned char *place, uint32_t cap, rawfile_type type, ev_bytes body) {
    uint64_t size = RAWFILE_BODY_AT + rawfile_round8(body.len);
    if (type != RAWFILE_OPEN && type != RAWFILE_IMPORT) return 0;
    if (!rawfile_aligned(place) || body.len > RAWFILE_MAX_BODY_BYTES || size > cap) return 0;
    if (body.bytes == NULL && body.len > 0) return 0;
    if (body.len > 0) memmove(place + RAWFILE_BODY_AT, body.bytes, body.len);
    memset(place + RAWFILE_BODY_AT + body.len, 0, (size_t)(size - RAWFILE_BODY_AT - body.len));
    put_frame(place, core_at_most_u32(size, cap), 0, type);
    core_store_le32(place + RAWFILE_DETAIL_AT, body.len);
    if (!rawfile_seal(place, cap)) return 0;
    return core_at_most_u32(size, cap);
}

bool rawfile_seal(unsigned char *record, uint32_t cap) {
    uint32_t size;
    if (!rawfile_aligned(record) || cap < RAWFILE_FRAME_BYTES) return false;
    size = core_load_le32(record + RAWFILE_SIZE_AT);
    if (size < RAWFILE_FRAME_BYTES || size % RAWFILE_ALIGN != 0 || size > cap) return false;
    core_store_le32(record, rawfile_crc32c(record + RAWFILE_SIZE_AT, size - RAWFILE_SIZE_AT));
    return true;
}

void rawfile_put_commit(unsigned char *record, const rawfile_commit_fields *fields) {
    put_frame(record, RAWFILE_COMMIT_BYTES, 0, RAWFILE_COMMIT);
    core_store_le32(record + RAWFILE_DETAIL_AT, 0);
    core_store_le32(record + RAWFILE_GROUP_BYTES_AT, fields->group_bytes);
    core_store_le32(record + RAWFILE_RECORDS_AT, fields->records);
    core_store_le64(record + RAWFILE_GROUP_NUMBER_AT, fields->group_number);
    core_store_le64(record + RAWFILE_COMMIT_VALUE_AT, fields->file_value);
    core_store_le32(record, rawfile_crc32c(record + RAWFILE_SIZE_AT, RAWFILE_COMMIT_BYTES - RAWFILE_SIZE_AT));
}
