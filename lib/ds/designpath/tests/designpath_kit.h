#ifndef LIB_DS_DESIGNPATH_TESTS_DESIGNPATH_KIT_H
#define LIB_DS_DESIGNPATH_TESTS_DESIGNPATH_KIT_H

#include "lib/ds/designpath/designpath.h"
#include "lib/sim/simrng/simrng.h"

typedef enum designpath_kit_part {
    DOOR_CLUB = 0,
    DOOR_DOOR,
    DOOR_LIST,
    DOOR_ENTRY,
    DOOR_BOOK,
    DOOR_LOCK,
    DOOR_PARTS
} designpath_kit_part;

typedef enum designpath_kit_event {
    EVENT_SCAN = 1,
    EVENT_ASKED,
    EVENT_ANSWERED,
    EVENT_LET_IN,
    EVENT_REFUSED,
    EVENT_UNLOCK,
    EVENT_OPEN,
    EVENT_COUNTED,
    EVENT_OTHER,
    EVENT_FIRST_FREE
} designpath_kit_event;

enum { DESIGNPATH_KIT_NAMES = 900, DESIGNPATH_KIT_FIELDS = 8 };

typedef struct designpath_kit {
    designfit_part parts[DESIGNFIT_PARTS + 1];
    designfit_line lines[DESIGNFIT_LINES + 1];
    designfit_give gives[DESIGNFIT_LINES + 1];
    designpath_field fields[DESIGNPATH_KIT_FIELDS];
    designfit_tree tree;
    designpath_design design;
} designpath_kit;

void designpath_kit_clear(designpath_kit *kit);
void designpath_kit_door(designpath_kit *kit);
void designpath_kit_part_below(designpath_kit *kit, uint32_t parent);
void designpath_kit_line(designpath_kit *kit, designfit_line line);
void designpath_kit_link(designpath_kit *kit, uint32_t from, uint32_t event, uint32_t receiver);
void designpath_kit_give(designpath_kit *kit, uint32_t part, uint32_t on_event, uint32_t event);
void designpath_kit_field(designpath_kit *kit, uint32_t event, uint32_t field);
void designpath_kit_drop(designpath_kit *kit, uint32_t part, uint32_t event, designfit_way way);
void designpath_kit_shuffle(designpath_kit *kit, simrng_t *random);
__attribute__((warn_unused_result)) uint32_t designpath_kit_name(uint32_t part);

__attribute__((warn_unused_result)) const designpath_answer *designpath_kit_follow(const designpath_kit *kit, const designpath_event *events, uint32_t count);
__attribute__((warn_unused_result)) const designpath_answer *designpath_kit_ask(const designpath_kit *kit, uint32_t now, designpath_role role, uint32_t event);
__attribute__((warn_unused_result)) bool designpath_kit_is_at(const designpath_places *places, uint32_t place, designpath_place wanted);

#endif
