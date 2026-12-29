#ifndef LIB_DS_FILLRULE_FILLRULE_H
#define LIB_DS_FILLRULE_FILLRULE_H

#include <stdbool.h>
#include <stdint.h>

enum {
    FILLRULE_SAMPLES = 128,
    FILLRULE_CHANGES_LEAST = 3,
    FILLRULE_APART_S = 180,
    FILLRULE_AGAIN_S = 600,
    FILLRULE_SPAN_LEAST_S = 1800,
    FILLRULE_WINDOW_S = 21600,
    FILLRULE_NEAR_S = 43200,
    FILLRULE_FAR_S = 64800,
    FILLRULE_SHORT_S = 1800,
    FILLRULE_RUSH_S = 21600,
    FILLRULE_QUIET_S = 1800
};

static const uint64_t FILLRULE_FLOOR_MOST = 50000000000;

typedef enum { FILLRULE_UNKNOWN = 0, FILLRULE_FINE, FILLRULE_FILLS, FILLRULE_LOW } fillrule_verdict;

typedef struct fillrule_sample {
    uint64_t at_s;
    uint64_t free;
    uint64_t loss_per_s;
} fillrule_sample;

typedef struct fillrule {
    fillrule_sample samples[FILLRULE_SAMPLES];
    uint64_t entered;
    uint64_t size;
    uint64_t looked_s;
    uint64_t near_since_s;
    uint64_t rush_s;
    fillrule_verdict verdict;
    bool near;
    bool rush;
    bool rushed;
} fillrule;

_Static_assert(sizeof(fillrule) == 3120, "a disk is 3,120 bytes");

typedef struct fillrule_reading {
    uint64_t at_s;
    uint64_t free;
    uint64_t size;
    uint64_t floor;
} fillrule_reading;

typedef struct fillrule_answer {
    uint64_t full_s;
    fillrule_verdict verdict;
} fillrule_answer;

__attribute__((warn_unused_result)) uint64_t fillrule_usual_floor(uint64_t size);
__attribute__((warn_unused_result)) fillrule_answer fillrule_look(fillrule *disk, const fillrule_reading *reading);

#endif
