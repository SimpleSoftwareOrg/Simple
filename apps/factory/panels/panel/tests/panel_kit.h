#ifndef APPS_FACTORY_PANELS_PANEL_TESTS_PANEL_KIT_H
#define APPS_FACTORY_PANELS_PANEL_TESTS_PANEL_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/panels/panel/panel_facts.h"
#include "lib/view/panels/panels.h"

enum { PANEL_KIT_FACTS = 16384 };

typedef enum panel_kit_fault {
    PANEL_KIT_FINE = 0,
    PANEL_KIT_NO_ROW,
    PANEL_KIT_NOT_DRAWN,
    PANEL_KIT_NO_PROJECT,
    PANEL_KIT_NO_AGE,
    PANEL_KIT_ONE_SENTENCE,
    PANEL_KIT_CLOCK_IN_PRESS,
    PANEL_KIT_DRAWS_UNSOUND,
    PANEL_KIT_SAYS_NOTHING
} panel_kit_fault;

typedef struct panel_kit_panel {
    const char *name;
    panels_draw_fn draw;
    const void *facts;
    uint32_t facts_bytes;
    uint16_t parts_max;
    uint8_t reserved[2];
} panel_kit_panel;

__attribute__((warn_unused_result)) panel_head panel_kit_head(void);
__attribute__((warn_unused_result)) bool panel_kit_draws(const panel_kit_panel *panel, const void *facts);
__attribute__((warn_unused_result)) const char *panel_kit_page(void);
__attribute__((warn_unused_result)) const char *panel_kit_prop(const char *label, const char *key);
__attribute__((warn_unused_result)) const char *panel_kit_data(const char *path);
__attribute__((warn_unused_result)) panel_kit_fault panel_kit_judge(const panel_kit_panel *panel);

#endif
