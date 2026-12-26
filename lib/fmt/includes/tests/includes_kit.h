#ifndef LIB_FMT_INCLUDES_TESTS_INCLUDES_KIT_H
#define LIB_FMT_INCLUDES_TESTS_INCLUDES_KIT_H

#include <stdint.h>

#include "lib/fmt/includes/includes.h"

typedef struct includes_kit_file {
    const char *path;
    const char *text;
} includes_kit_file;

const char *includes_kit_show(core_str_t text, uint32_t room);
includes_port includes_kit_port(const includes_kit_file *files);
const char *includes_kit_closure(const includes_port *port, const char *start);

#endif
