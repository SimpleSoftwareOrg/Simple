#include "lib/drv/measureout/measureframe.h"

#include <string.h>

#include "lib/rt/evcat/evcat.h"

typedef struct frame_head {
    uint32_t length;
    uint16_t entry;
    uint16_t zero;
    int64_t time_us;
} frame_head;

_Static_assert(sizeof(frame_head) == MEASUREFRAME_HEAD_BYTES, "a frame's head is 16 bytes");

static uint16_t place_of(const ev_entry *entry) {
    uint16_t place = 0;
    while (place < measure_library.entry_count && measure_library.entries[place] != entry) place++;
    return place;
}

static measureframe_rc judge(uint16_t place, const unsigned char *bytes, uint32_t len) {
    const ev_entry *entry;
    if (place >= measure_library.entry_count) return MEASUREFRAME_ENTRY;
    entry = measure_library.entries[place];
    if (evcat_layout(entry, bytes, len) != EVCAT_VALID) return MEASUREFRAME_BODY;
    return evcat_values(entry, bytes, len) == EVCAT_VALID ? MEASUREFRAME_OK : MEASUREFRAME_BODY;
}

measureframe_rc measureframe_write(unsigned char frame[MEASUREFRAME_MOST_BYTES], uint32_t *len, const measureframe_record *record) {
    frame_head head = {.entry = place_of(record->entry), .time_us = record->time_us};
    measureframe_rc judged = judge(head.entry, record->bytes, record->len);
    *len = 0;
    if (judged != MEASUREFRAME_OK) return judged;
    head.length = MEASUREFRAME_HEAD_BYTES + record->len;
    memcpy(frame, &head, sizeof head);
    memcpy(frame + sizeof head, record->bytes, record->len);
    *len = head.length;
    return MEASUREFRAME_OK;
}

static measureframe_rc open_head(const unsigned char *frame, uint32_t len, frame_head *head) {
    if (len < MEASUREFRAME_HEAD_BYTES || len > MEASUREFRAME_MOST_BYTES) return MEASUREFRAME_LENGTH;
    memcpy(head, frame, sizeof *head);
    if (head->length != len) return MEASUREFRAME_LENGTH;
    return head->zero == 0u ? MEASUREFRAME_OK : MEASUREFRAME_ZERO;
}

measureframe_rc measureframe_read(const unsigned char *frame, uint32_t len, measureframe_record *record) {
    frame_head head = {0};
    measureframe_rc judged = open_head(frame, len, &head);
    *record = (measureframe_record){0};
    if (judged != MEASUREFRAME_OK) return judged;
    judged = judge(head.entry, frame + sizeof head, len - MEASUREFRAME_HEAD_BYTES);
    if (judged != MEASUREFRAME_OK) return judged;
    record->entry = measure_library.entries[head.entry];
    record->bytes = frame + sizeof head;
    record->time_us = head.time_us;
    record->len = len - MEASUREFRAME_HEAD_BYTES;
    return MEASUREFRAME_OK;
}
