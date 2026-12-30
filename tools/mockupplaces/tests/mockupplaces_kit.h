#ifndef TOOLS_MOCKUPPLACES_TESTS_MOCKUPPLACES_KIT_H
#define TOOLS_MOCKUPPLACES_TESTS_MOCKUPPLACES_KIT_H

#include "tools/mockupplaces/mockupplaces.h"

enum { MOCKUPPLACES_KIT_REAL = 15, MOCKUPPLACES_KIT_SOURCE = 131072 };

mockupplaces_input mockupplaces_kit_real(void);
mockupplaces_input mockupplaces_kit_one(const char *catalog, const char *functions);
const char *mockupplaces_kit_written(mockupplaces_input input);
const char *mockupplaces_kit_in_room(mockupplaces_input input, size_t source_room, size_t arena_room);
const char *mockupplaces_kit_prop(const char *schema, const char *more);

#endif
