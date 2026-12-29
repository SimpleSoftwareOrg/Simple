#ifndef LIB_VIEW_MOCKUP_TESTS_MOCKUP_KIT_H
#define LIB_VIEW_MOCKUP_TESTS_MOCKUP_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/mockup/mockup.h"

enum { MOCKUP_KIT_BYTES = 262144 };

extern const char mockup_kit_about[];

void mockup_kit_begin(void);
void mockup_kit_file(const char *name, core_str_t text);
void mockup_kit_page(const char *name, const char *components, const char *data);
__attribute__((warn_unused_result)) bool mockup_kit_read(void);
__attribute__((warn_unused_result)) bool mockup_kit_one(const char *components, const char *data);
__attribute__((warn_unused_result)) bool mockup_kit_part(const char *component);
__attribute__((warn_unused_result)) const char *mockup_kit_fault(void);
__attribute__((warn_unused_result)) const mockup_set *mockup_kit_set(void);
__attribute__((warn_unused_result)) mockup_look mockup_kit_look(uint32_t variant, uint32_t screen);
__attribute__((warn_unused_result)) a2ui_view_rc_t mockup_kit_show(uint32_t variant, uint32_t screen);
__attribute__((warn_unused_result)) a2ui_view_rc_t mockup_kit_show_pair(uint32_t screen);
__attribute__((warn_unused_result)) const char *mockup_kit_sent(void);
__attribute__((warn_unused_result)) const char *mockup_kit_prop(const char *label, const char *key);
__attribute__((warn_unused_result)) const char *mockup_kit_data(const char *path);
__attribute__((warn_unused_result)) const a2ui_view_surface_t *mockup_kit_surface(void);

#endif
