#ifndef SYSTEMS_POSTING_SHARED_POSTING_EVENT_TEXTS_POSTING_EVENT_TEXTS_H
#define SYSTEMS_POSTING_SHARED_POSTING_EVENT_TEXTS_POSTING_EVENT_TEXTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    POSTING_EVENT_TEXTS_ID_BYTES = 16,
    POSTING_EVENT_TEXTS_COUNT = 7,
    POSTING_EVENT_TEXTS_CUT_MASK = 0x7F,
    POSTING_EVENT_TEXTS_HEAD_BYTES = 40
};

typedef struct posting_event_texts_head {
    uint8_t event_id[POSTING_EVENT_TEXTS_ID_BYTES];
    uint16_t bytes[POSTING_EVENT_TEXTS_COUNT];
    uint16_t cut_fields;
    uint8_t reserved[8];
} posting_event_texts_head;

typedef struct posting_event_texts_room {
    char *text;
    size_t cap;
} posting_event_texts_room;

_Static_assert(sizeof(posting_event_texts_head) == POSTING_EVENT_TEXTS_HEAD_BYTES, "posting_event_texts_head is 40 bytes");

__attribute__((warn_unused_result)) posting_event_texts_head posting_event_texts_head_of(const void *event_40_bytes);
__attribute__((warn_unused_result)) bool posting_event_texts_valid(const posting_event_texts_head *head,
                                                                   const posting_event_texts_room rooms[POSTING_EVENT_TEXTS_COUNT], uint32_t tail_bytes);
void posting_event_texts_put(const posting_event_texts_head *head, const posting_event_texts_room rooms[POSTING_EVENT_TEXTS_COUNT],
                             const unsigned char *tail);

#endif
