#ifndef LIB_DS_MEASURERING_MEASURERING_H
#define LIB_DS_MEASURERING_MEASURERING_H

#include <stdbool.h>
#include <stdint.h>

enum {
    MEASURERING_STORAGE_LEAST = 65536,
    MEASURERING_STORAGE_MOST = 67108864,
    MEASURERING_RECORD_MOST = 1024,
    MEASURERING_HEAD_BYTES = 16
};

typedef enum measurering_answer {
    MEASURERING_FOUND = 0,
    MEASURERING_END,
    MEASURERING_GONE,
    MEASURERING_NOT_GIVEN
} measurering_answer;

typedef struct measurering_record {
    uint64_t number;
    int64_t time_ms;
    const uint8_t *bytes;
    uint16_t kind;
    uint16_t count;
} measurering_record;

typedef struct measurering {
    uint8_t *storage;
    uint64_t size;
    uint64_t begin;
    uint64_t end;
    uint64_t oldest;
    uint64_t next;
} measurering;

typedef struct measurering_walk {
    uint64_t number;
    uint64_t place;
    uint64_t missed;
} measurering_walk;

__attribute__((warn_unused_result)) bool measurering_init(measurering *ring, uint8_t *storage, uint32_t size);
__attribute__((warn_unused_result)) uint64_t measurering_add(measurering *ring, const measurering_record *record);
__attribute__((warn_unused_result)) measurering_answer measurering_after(const measurering *ring, uint64_t number, measurering_walk *walk);
__attribute__((warn_unused_result)) measurering_answer measurering_since(const measurering *ring, int64_t time_ms, measurering_walk *walk);
__attribute__((warn_unused_result)) measurering_answer measurering_next(const measurering *ring, measurering_walk *walk, uint8_t bytes[MEASURERING_RECORD_MOST],
                                                                        measurering_record *record);

#endif
