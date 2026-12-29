#ifndef LIB_DS_COSTBOOK_COSTBOOK_H
#define LIB_DS_COSTBOOK_COSTBOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/demand/demand.h"

enum { COSTBOOK_VALUES = 16, COSTBOOK_SLOTS = 8, COSTBOOK_ENOUGH = 3, COSTBOOK_MARGIN_KIB = 32768 };

enum {
    COSTBOOK_RUN = 0,
    COSTBOOK_PROCESSOR,
    COSTBOOK_MEMORY,
    COSTBOOK_SPACE,
    COSTBOOK_DISK_OPERATIONS,
    COSTBOOK_DISK_SIZE,
    COSTBOOK_NETWORK,
    COSTBOOK_FIGURES,
    COSTBOOK_SAFE_MEMORY = COSTBOOK_FIGURES,
    COSTBOOK_SAFE_SPACE,
    COSTBOOK_ANSWERS
};

typedef struct costbook_row {
    uint64_t key;
    uint32_t type;
    uint32_t used_at;
    uint32_t values[COSTBOOK_FIGURES][COSTBOOK_VALUES];
} costbook_row;

_Static_assert(sizeof(costbook_row) == 464, "a row is 464 bytes");

typedef enum { COSTBOOK_NOT_STOPPED = 0, COSTBOOK_STOPPED_FOR_MEMORY, COSTBOOK_STOPPED_FOR_SPACE } costbook_stop;

typedef struct costbook_end {
    uint64_t kind;
    uint32_t job_class;
    uint32_t speed_milli;
    uint32_t ended_at;
    costbook_stop stop;
    demand used;
} costbook_end;

typedef struct costbook_question {
    uint64_t kind;
    uint32_t job_class;
    uint32_t stopped_at_memory_kib;
    uint32_t stopped_at_space_kib;
    uint32_t largest_memory_kib;
    uint32_t largest_space_kib;
    demand first;
} costbook_question;

typedef enum {
    COSTBOOK_FROM_NOTHING = 0,
    COSTBOOK_FROM_KIND,
    COSTBOOK_FROM_CLASS,
    COSTBOOK_FROM_FIRST,
    COSTBOOK_FROM_STOP
} costbook_from;

typedef struct costbook_source {
    costbook_from of[COSTBOOK_ANSWERS];
} costbook_source;

__attribute__((warn_unused_result)) bool costbook_add(costbook_row *rows, uint32_t capacity, const costbook_end *end);
__attribute__((warn_unused_result)) costbook_source costbook_expect(const costbook_row *rows, uint32_t capacity, const costbook_question *question,
                                                                    demand *answer);

#endif
