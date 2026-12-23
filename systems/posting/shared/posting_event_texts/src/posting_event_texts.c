#include "systems/posting/shared/posting_event_texts/posting_event_texts.h"

#include <string.h>

static bool texts_all_zero(const uint8_t *bytes, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

posting_event_texts_head posting_event_texts_head_of(const void *event_40_bytes) {
    posting_event_texts_head head;
    memcpy(&head, event_40_bytes, sizeof head);
    return head;
}

bool posting_event_texts_valid(const posting_event_texts_head *head, const posting_event_texts_room rooms[POSTING_EVENT_TEXTS_COUNT],
                               uint32_t tail_bytes) {
    uint32_t sum = 0;
    if (texts_all_zero(head->event_id, sizeof head->event_id)) return false;
    for (size_t index = 0; index < POSTING_EVENT_TEXTS_COUNT; index++) {
        if (head->bytes[index] > rooms[index].cap) return false;
        sum += head->bytes[index];
    }
    if (((uint32_t)head->cut_fields & ~(uint32_t)POSTING_EVENT_TEXTS_CUT_MASK) != 0u) return false;
    return sum == tail_bytes && texts_all_zero(head->reserved, sizeof head->reserved);
}

void posting_event_texts_put(const posting_event_texts_head *head, const posting_event_texts_room rooms[POSTING_EVENT_TEXTS_COUNT],
                             const unsigned char *tail) {
    size_t offset = 0;
    for (size_t index = 0; index < POSTING_EVENT_TEXTS_COUNT; index++) {
        memset(rooms[index].text, 0, rooms[index].cap);
        if (head->bytes[index] > 0 && tail != NULL) memcpy(rooms[index].text, tail + offset, head->bytes[index]);
        offset += head->bytes[index];
    }
}
