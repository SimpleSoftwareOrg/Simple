#ifndef LIB_DS_ITEMUP_TESTS_ITEMUP_PLAIN_H
#define LIB_DS_ITEMUP_TESTS_ITEMUP_PLAIN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/itemup/itemup.h"

enum { ITEMUP_PLAIN_ITEMS = 64, ITEMUP_PLAIN_ROOM = ITEMUP_PLAIN_ITEMS + 1 };

typedef struct itemup_plain {
    uint32_t parent[ITEMUP_PLAIN_ROOM];
    itembook_how how[ITEMUP_PLAIN_ROOM];
    bool there[ITEMUP_PLAIN_ROOM];
    uint32_t name[ITEMUP_PLAIN_ROOM];
    bool other_events[ITEMUP_PLAIN_ROOM];
    bool left[ITEMUP_PLAIN_ROOM];
    bool on_changed[ITEMUP_PLAIN_ROOM];
    bool on_person[ITEMUP_PLAIN_ROOM];
    bool other_change;
    bool redesigned;
    uint32_t item;
    uint32_t level;
    uint32_t ups;
} itemup_plain;

__attribute__((warn_unused_result)) bool itemup_plain_in(const itemup_plain *plain, uint32_t seq, uint32_t branch);
__attribute__((warn_unused_result)) bool itemup_plain_left(const itemup_plain *plain, uint32_t seq);
__attribute__((warn_unused_result)) bool itemup_plain_touched(const itemup_plain *plain, uint32_t seq);
__attribute__((warn_unused_result)) const char *itemup_plain_compare(const itemup_plain *plain, const itemup_answer *answer);

#endif
