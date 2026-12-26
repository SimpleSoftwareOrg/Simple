#include "lib/ds/measurering/measurering.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

typedef struct ring_head {
    int64_t time_ms;
    uint16_t kind;
    uint16_t count;
    uint32_t reserved;
} ring_head;

_Static_assert(sizeof(ring_head) == MEASURERING_HEAD_BYTES, "a head has 16 bytes");

static void copy_in(measurering *ring, uint64_t place, const uint8_t *bytes, uint64_t count) {
    uint64_t start = place % ring->size;
    uint64_t room = ring->size - start;
    uint64_t first = count < room ? count : room;
    if (count == 0) return;
    memcpy(ring->storage + start, bytes, first);
    memcpy(ring->storage, bytes + first, count - first);
}

static void copy_out(const measurering *ring, uint64_t place, uint8_t *bytes, uint64_t count) {
    uint64_t start = place % ring->size;
    uint64_t room = ring->size - start;
    uint64_t first = count < room ? count : room;
    if (count == 0) return;
    memcpy(bytes, ring->storage + start, first);
    memcpy(bytes + first, ring->storage, count - first);
}

static ring_head head_at(const measurering *ring, uint64_t place) {
    ring_head head;
    copy_out(ring, place, (uint8_t *)&head, sizeof head);
    return head;
}

static void drop_oldest(measurering *ring) {
    ring->begin += UINT64_C(0) + MEASURERING_HEAD_BYTES + head_at(ring, ring->begin).count;
    ring->oldest++;
}

static void step_over(measurering_walk *walk, uint16_t count) {
    walk->place += UINT64_C(0) + MEASURERING_HEAD_BYTES + count;
    walk->number++;
}

static void stand_before(const measurering *ring, uint64_t number, measurering_walk *walk) {
    *walk = (measurering_walk){.number = ring->oldest, .place = ring->begin};
    while (walk->number < number) step_over(walk, head_at(ring, walk->place).count);
}

bool measurering_init(measurering *ring, uint8_t *storage, uint32_t size) {
    *ring = (measurering){.oldest = 1, .next = 1};
    if (size < MEASURERING_STORAGE_LEAST || size > MEASURERING_STORAGE_MOST) return false;
    ring->storage = storage;
    ring->size = size;
    return true;
}

uint64_t measurering_add(measurering *ring, const measurering_record *record) {
    ring_head head = {.time_ms = record->time_ms, .kind = record->kind, .count = record->count};
    uint64_t cost = UINT64_C(0) + MEASURERING_HEAD_BYTES + record->count;
    if (record->count > MEASURERING_RECORD_MOST || ring->size == 0) return 0;
    while (ring->size - (ring->end - ring->begin) < cost) drop_oldest(ring);
    copy_in(ring, ring->end, (const uint8_t *)&head, sizeof head);
    copy_in(ring, ring->end + sizeof head, record->bytes, record->count);
    ring->end += cost;
    ring->next++;
    return ring->next - 1;
}

measurering_answer measurering_after(const measurering *ring, uint64_t number, measurering_walk *walk) {
    if (number >= ring->next) {
        stand_before(ring, ring->next, walk);
        return MEASURERING_NOT_GIVEN;
    }
    if (number + 1 < ring->oldest) {
        stand_before(ring, ring->oldest, walk);
        walk->missed = ring->oldest - number - 1;
        return MEASURERING_GONE;
    }
    stand_before(ring, number + 1, walk);
    return walk->number < ring->next ? MEASURERING_FOUND : MEASURERING_END;
}

measurering_answer measurering_since(const measurering *ring, int64_t time_ms, measurering_walk *walk) {
    stand_before(ring, ring->oldest, walk);
    while (walk->number < ring->next) {
        ring_head head = head_at(ring, walk->place);
        if (head.time_ms >= time_ms) return MEASURERING_FOUND;
        step_over(walk, head.count);
    }
    return MEASURERING_END;
}

measurering_answer measurering_next(const measurering *ring, measurering_walk *walk, uint8_t bytes[MEASURERING_RECORD_MOST],
                                    measurering_record *record) {
    ring_head head;
    walk->missed = 0;
    if (walk->number >= ring->next) return MEASURERING_END;
    if (walk->number < ring->oldest) {
        *walk = (measurering_walk){.number = ring->oldest, .place = ring->begin, .missed = ring->oldest - walk->number};
        return MEASURERING_GONE;
    }
    head = head_at(ring, walk->place);
    copy_out(ring, walk->place + sizeof head, bytes, head.count);
    *record = (measurering_record){.number = walk->number, .time_ms = head.time_ms, .bytes = bytes, .kind = head.kind, .count = head.count};
    step_over(walk, head.count);
    return MEASURERING_FOUND;
}
