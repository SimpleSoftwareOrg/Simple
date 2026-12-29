#ifndef LIB_DS_LEVELRULE_LEVELRULE_H
#define LIB_DS_LEVELRULE_LEVELRULE_H

#include <stdbool.h>
#include <stdint.h>

enum { LEVELRULE_LIFT_MS = 14400000 };

typedef enum { LEVELRULE_NOW = 1, LEVELRULE_HIGH, LEVELRULE_USUAL, LEVELRULE_LATER } levelrule_level;

typedef struct levelrule_job {
    levelrule_level level;
    uint32_t place;
    uint32_t wait_ms;
    uint32_t number;
} levelrule_job;

typedef bool levelrule_own(const void *context, uint32_t left, uint32_t right);

typedef struct levelrule_order {
    levelrule_own *before;
    const void *context;
} levelrule_order;

__attribute__((warn_unused_result)) bool levelrule_before(const levelrule_job *left, const levelrule_job *right, const levelrule_order *own);

#endif
