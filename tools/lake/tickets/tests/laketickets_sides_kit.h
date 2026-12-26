#ifndef TOOLS_LAKE_TICKETS_TESTS_LAKETICKETS_SIDES_KIT_H
#define TOOLS_LAKE_TICKETS_TESTS_LAKETICKETS_SIDES_KIT_H

#include "tools/lake/tickets/laketickets_sides.h"
#include "tools/lake/tickets/tests/laketickets_kit.h"

typedef struct laketickets_sides_kit_face {
    const char *state;
    const char *title;
    const char *body;
    const char *parent;
    const char *waits;
    uint32_t open;
    uint32_t ticked;
} laketickets_sides_kit_face;

extern const laketickets_sides_kit_face laketickets_sides_kit_usual;

void laketickets_sides_kit_begin(void);
void laketickets_sides_kit_item(uint32_t number, uint64_t item, const laketickets_sides_kit_face *now,
                                const laketickets_sides_kit_face *was);
void laketickets_sides_kit_raw(const char *line);
void laketickets_sides_kit_made(laketickets_side side, uint64_t made);
void laketickets_sides_kit_more(laketickets_side side, uint32_t more);
void laketickets_sides_kit_head(laketickets_side side, const char *line);
const char *laketickets_sides_kit_run(void);
const char *laketickets_sides_kit_said(void);
const char *laketickets_sides_kit_rows(void);
const laketickets_sides *laketickets_sides_kit_sides(void);

#endif
