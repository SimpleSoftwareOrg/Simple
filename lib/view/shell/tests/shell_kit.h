#ifndef LIB_VIEW_SHELL_TESTS_SHELL_KIT_H
#define LIB_VIEW_SHELL_TESTS_SHELL_KIT_H

#include "lib/view/shell/shell.h"

enum { SHELL_KIT_BYTES = 262144, SHELL_KIT_PANELS = 3, SHELL_KIT_OWN = 14 };

typedef struct shell_kit {
    shell_standard standards[SHELL_SCREENS_MAX + 1];
    shell_entry entries[SHELL_ENTRIES_MAX + SHELL_FOOT_MAX + 1];
    shell_figure figures[SHELL_FIGURES_MAX + 1];
    shell_source sources[SHELL_SOURCES_MAX + 1];
    shell_screens screens;
    shell_page page;
    uint32_t standard_count;
    uint8_t reserved[4];
} shell_kit;

shell_kit *shell_kit_begin(void);
bool shell_kit_follow(void);
shell_rc shell_kit_change(const char *change);
shell_rc shell_kit_name(const char *name);
shell_rc shell_kit_wish(core_str_t change, uint32_t base);
const char *shell_kit_layout(uint32_t screen);
a2ui_view_rc_t shell_kit_show(void);
const char *shell_kit_sent(void);
const a2ui_view_surface_t *shell_kit_surface(void);
const char *shell_kit_prop(const char *label, const char *key);
const char *shell_kit_data(const char *path);
bool shell_kit_can_be_sent_anew(void);

#endif
