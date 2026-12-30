#ifndef APPS_FACTORY_FIRST_FIRST_H
#define APPS_FACTORY_FIRST_FIRST_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/panels/panel/panel_facts.h"
#include "lib/view/panels/panels.h"
#include "lib/view/uiscreens/uiscreens.h"
#include "systems/factory_work/run/run_screen/run_screen_look.h"

enum {
    FIRST_COMPS = RUN_SCREEN_COMPS + 48,
    FIRST_PROPS = RUN_SCREEN_PROPS + 160,
    FIRST_DATA = RUN_SCREEN_DATA + 3,
    FIRST_TEXT = RUN_SCREEN_TEXT + 32768
};

enum { FIRST_KEPT = 32, FIRST_HASH = 32 };

typedef struct first_kept {
    uint8_t hash[FIRST_HASH];
    panel_says says;
} first_kept;

typedef struct first_memory {
    first_kept rows[FIRST_KEPT];
    uint32_t next;
} first_memory;

typedef core_str_t (*first_stored_fn)(const void *context, const uint8_t *hash);

typedef struct first_from {
    const run_screen_sight *sight;
    first_stored_fn stored;
    const void *context;
    first_memory *memory;
} first_from;

typedef struct first_facts {
    foryou_facts foryou;
    agents_facts agents;
    news_facts news;
    uint32_t forgotten;
    uint8_t reserved[4];
} first_facts;

typedef struct first_sight {
    const run_screen_sight *run;
    const first_facts *facts;
    panels_room *room;
} first_sight;

void first_facts_fill(first_facts *facts, const first_from *from);
__attribute__((warn_unused_result)) a2ui_view_rc_t first_render(const uiscreens_draw *draw);

#endif
