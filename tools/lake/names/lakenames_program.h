#ifndef TOOLS_LAKE_NAMES_LAKENAMES_PROGRAM_H
#define TOOLS_LAKE_NAMES_LAKENAMES_PROGRAM_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "tools/lake/names/lakenames.h"

int lakenames_program(const ev_application *application, const lakenames_place *places, uint32_t place_count);

int lakenames_program_plain(const ev_application *application, const char *folder);

#endif
