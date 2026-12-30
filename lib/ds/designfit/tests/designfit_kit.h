#ifndef LIB_DS_DESIGNFIT_TESTS_DESIGNFIT_KIT_H
#define LIB_DS_DESIGNFIT_TESTS_DESIGNFIT_KIT_H

#include "lib/ds/designfit/designfit.h"
#include "lib/sim/simrng/simrng.h"

typedef enum kit_part { KIT_CLUB = 0, KIT_DOOR, KIT_LIST, KIT_ENTRY, KIT_BOOK, KIT_LOCK, KIT_SPARE } kit_part;

typedef enum kit_event { KIT_SCAN = 1, KIT_ASKED, KIT_ANSWERED, KIT_LET_IN, KIT_REFUSED, KIT_UNLOCK, KIT_OPEN, KIT_COUNTED, KIT_OTHER } kit_event;

typedef struct kit_row {
    uint32_t part;
    uint32_t event;
    designfit_way way;
    uint32_t partner;
} kit_row;

typedef struct kit_tree {
    designfit_part parts[DESIGNFIT_PARTS + 1];
    designfit_line lines[DESIGNFIT_LINES + 1];
    designfit_give gives[DESIGNFIT_LINES + 1];
    uint32_t part_count;
    uint32_t line_count;
    uint32_t give_count;
} kit_tree;

void kit_sound(kit_tree *tree);
void kit_add_part(kit_tree *tree, uint32_t parent, bool last, bool outside);
void kit_add_line(kit_tree *tree, kit_row row);
void kit_add_give(kit_tree *tree, uint32_t part, uint32_t on, uint32_t event);
__attribute__((warn_unused_result)) designfit_line *kit_line(kit_tree *tree, uint32_t part, uint32_t event, uint32_t partner);
void kit_drop_line(kit_tree *tree, uint32_t part, uint32_t event, uint32_t partner);
void kit_shuffle(kit_tree *tree, simrng_t *random);
__attribute__((warn_unused_result)) designfit_tree designfit_kit_view(const kit_tree *tree);

#endif
