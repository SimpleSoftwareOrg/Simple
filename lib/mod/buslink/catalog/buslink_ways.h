#ifndef LIB_MOD_BUSLINK_CATALOG_BUSLINK_WAYS_H
#define LIB_MOD_BUSLINK_CATALOG_BUSLINK_WAYS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/buslink/catalog/buslink_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum { BUSLINK_ROWS = 64, BUSLINK_WAYS = 32, BUSLINK_FIRST_SLOT = 3, BUSLINK_SLOTS = 16 };

typedef struct buslink_row {
    uint32_t list;
    uint16_t system;
    uint16_t kind;
    uint32_t fixed_bytes;
    uint32_t tail_bytes;
    uint32_t record_bytes;
    uint16_t into;
    uint16_t reserved;
} buslink_row;

typedef struct buslink_way {
    uint64_t last;
    uint32_t list;
    uint16_t system;
    uint8_t used;
    uint8_t hole_told;
} buslink_way;

typedef struct buslink_ways {
    buslink_row rows[BUSLINK_ROWS];
    buslink_way ways[BUSLINK_WAYS];
} buslink_ways;

typedef enum buslink_answer {
    BUSLINK_OLD = 0,
    BUSLINK_HOLE,
    BUSLINK_GIVEN_ON,
    BUSLINK_NO_ROW,
    BUSLINK_WRONG_LENGTH,
    BUSLINK_NO_PLACE
} buslink_answer;

typedef enum buslink_fault {
    BUSLINK_TABLE_GOOD = 0,
    BUSLINK_TABLE_MISSING,
    BUSLINK_TABLE_NOT_FRESH,
    BUSLINK_ROW_HALF_EMPTY,
    BUSLINK_ROW_TWICE,
    BUSLINK_ROW_NOT_BOUND,
    BUSLINK_ROW_OTHER_SIZE,
    BUSLINK_ROW_TOO_LARGE,
    BUSLINK_TABLE_TOO_MANY_WAYS
} buslink_fault;

typedef struct buslink_report {
    buslink_fault fault;
    uint16_t system;
    uint16_t row;
} buslink_report;

_Static_assert(sizeof(buslink_row) == 24, "buslink_row is 24 bytes");
_Static_assert(sizeof(buslink_way) == 16, "buslink_way is 16 bytes");
_Static_assert(sizeof(buslink_ways) == 2048, "buslink_ways is 2,048 bytes without padding");

__attribute__((warn_unused_result)) const buslink_row *buslink_row_of(const buslink_ways *state, const buslink_arrived *event);
__attribute__((warn_unused_result)) const buslink_way *buslink_way_of(const buslink_ways *state, uint32_t list, uint16_t system);
__attribute__((warn_unused_result)) uint64_t buslink_last(const buslink_ways *state, uint32_t list, uint16_t system);
__attribute__((warn_unused_result)) buslink_answer buslink_judge(const buslink_ways *state, const buslink_arrived *event);
void buslink_ways_on_arrived(buslink_ways *state, const ev_head *head, const buslink_arrived *event);

__attribute__((warn_unused_result)) buslink_report buslink_table_check(const ev_application *application);

#endif
