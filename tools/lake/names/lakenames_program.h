#ifndef TOOLS_LAKE_NAMES_LAKENAMES_PROGRAM_H
#define TOOLS_LAKE_NAMES_LAKENAMES_PROGRAM_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "tools/lake/names/lakenames.h"

__attribute__((warn_unused_result)) int32_t lakenames_program(const ev_application *application, const lakenames_place *places, uint32_t place_count);

__attribute__((warn_unused_result)) int32_t lakenames_program_plain(const ev_application *application, const char *folder);

__attribute__((warn_unused_result)) lakenames_rc lakenames_print_plain(const ev_application *application, const char *folder,
                                                                       lakenames_write_fn write, void *context);

#endif
