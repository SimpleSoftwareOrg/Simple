#ifndef LIB_DS_OUTBOOK_TESTS_OUTBOOK_PLAIN_H
#define LIB_DS_OUTBOOK_TESTS_OUTBOOK_PLAIN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/outbook/outbook.h"

enum { OUTBOOK_PLAIN_OUTPUTS = 40 };

typedef enum outbook_action {
    OUTBOOK_PLAIN_PUT,
    OUTBOOK_PLAIN_USE,
    OUTBOOK_PLAIN_PIN,
    OUTBOOK_PLAIN_UNPIN,
    OUTBOOK_PLAIN_DONE,
    OUTBOOK_PLAIN_LOSE,
    OUTBOOK_PLAIN_NEXT,
    OUTBOOK_PLAIN_CARRY,
    OUTBOOK_PLAIN_ACTIONS
} outbook_action;

typedef struct outbook_step {
    outbook_action action;
    uint32_t number;
    uint64_t size;
    uint64_t workspace;
    uint64_t now_s;
    outbook_place place;
} outbook_step;

typedef struct outbook_plain_row {
    uint64_t size;
    uint64_t workspace;
    uint64_t used_s;
    uint32_t pins;
    outbook_place place;
    bool there;
    bool going;
} outbook_plain_row;

typedef struct outbook_plain {
    outbook book;
    outbook_plain_row rows[OUTBOOK_PLAIN_OUTPUTS];
    uint32_t moves;
    uint32_t drops;
    uint32_t fulls;
} outbook_plain;

void outbook_plain_begin(outbook_plain *plain, uint32_t rows, uint64_t memory, uint64_t disk);
__attribute__((warn_unused_result)) bool outbook_plain_step(outbook_plain *plain, const outbook_step *step);

#endif
