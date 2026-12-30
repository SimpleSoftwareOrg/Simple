#ifndef LIB_DS_ITEMORDER_ITEMORDER_H
#define LIB_DS_ITEMORDER_ITEMORDER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { ITEMORDER_NO_LEVEL = 0, ITEMORDER_NOW, ITEMORDER_HIGH, ITEMORDER_USUAL, ITEMORDER_LATER } itemorder_level;

typedef enum { ITEMORDER_OTHER_STEP = 0, ITEMORDER_BUILDING } itemorder_stage;

typedef enum { ITEMORDER_RISK_UNKNOWN = 0, ITEMORDER_RISK_LOW, ITEMORDER_RISK_HIGH } itemorder_risk;

typedef enum {
    ITEMORDER_READY = 0,
    ITEMORDER_NO_ITEM,
    ITEMORDER_WAITS_FOR_PERSON,
    ITEMORDER_WAITS_FOR_ITEM,
    ITEMORDER_FOLDERS_HELD,
    ITEMORDER_CHILDREN_OPEN,
    ITEMORDER_DESIGN_UNREAD
} itemorder_reason;

typedef struct itemorder_row {
    uint64_t number;
    uint64_t tree;
    uint64_t age_ms;
    uint32_t place;
    uint32_t frees;
    uint32_t open_children;
    itemorder_level person_level;
    itemorder_level agent_level;
    itemorder_stage stage;
    itemorder_risk risk;
    bool waits_for_person;
    bool waits_for_item;
    bool folders_held;
    bool last_level;
    bool design_read;
    bool early;
} itemorder_row;

_Static_assert(sizeof(itemorder_row) == 64, "a row is 64 bytes");

__attribute__((warn_unused_result)) itemorder_reason itemorder_ready(const itemorder_row *row);
__attribute__((warn_unused_result)) bool itemorder_before(const itemorder_row *left, const itemorder_row *right);
__attribute__((warn_unused_result)) const itemorder_row *itemorder_early(const itemorder_row *rows, uint32_t count, uint64_t tree);
__attribute__((warn_unused_result)) const itemorder_row *itemorder_next(const itemorder_row *rows, uint32_t count, const bool *taken);

#endif
