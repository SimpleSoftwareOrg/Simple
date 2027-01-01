#ifndef LIB_DRV_PAGESERVE_RATE_PAGESERVE_RATE_H
#define LIB_DRV_PAGESERVE_RATE_PAGESERVE_RATE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    PAGESERVE_WINDOW_MS = 60000,
    PAGESERVE_PERSONS = 32,
    PAGESERVE_LOOKS = 120,
    PAGESERVE_AHEAD = 30,
    PAGESERVE_CHANGES = 90,
    PAGESERVE_RECEIPTS = 60,
    PAGESERVE_PICTURES = 200
};

typedef enum pageserve_kind {
    PAGESERVE_KIND_LOOK = 0,
    PAGESERVE_KIND_AHEAD,
    PAGESERVE_KIND_CHANGE,
    PAGESERVE_KIND_RECEIPT,
    PAGESERVE_KIND_PICTURE,
    PAGESERVE_KINDS
} pageserve_kind;

typedef struct pageserve_counter {
    uint32_t number;
    bool used;
    uint16_t first[PAGESERVE_KINDS];
    uint16_t count[PAGESERVE_KINDS];
    uint64_t stamps[PAGESERVE_LOOKS + PAGESERVE_AHEAD + PAGESERVE_CHANGES + PAGESERVE_RECEIPTS + PAGESERVE_PICTURES];
} pageserve_counter;

typedef struct pageserve_counters {
    pageserve_counter persons[PAGESERVE_PERSONS];
} pageserve_counters;

__attribute__((warn_unused_result)) bool pageserve_rate_take(pageserve_counters *counters, uint32_t number, pageserve_kind kind, uint64_t now);

#endif
