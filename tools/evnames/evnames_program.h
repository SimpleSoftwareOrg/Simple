#ifndef TOOLS_EVNAMES_EVNAMES_PROGRAM_H
#define TOOLS_EVNAMES_EVNAMES_PROGRAM_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "tools/evnames/evnames.h"

__attribute__((warn_unused_result)) int32_t evnames_program(const ev_application *application, const evnames_place *places, uint32_t place_count);

__attribute__((warn_unused_result)) int32_t evnames_program_plain(const ev_application *application, const char *folder);

__attribute__((warn_unused_result)) evnames_rc evnames_print_plain(const ev_application *application, const char *folder,
                                                                       evnames_write_fn write, void *context);

#endif
