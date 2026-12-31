#ifndef LIB_DRV_ROOTSETUP_ROOTLINE_H
#define LIB_DRV_ROOTSETUP_ROOTLINE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/drv/pageline/pageline.h"
#include "lib/drv/rootsetup/rootclubpage.h"

typedef struct root_line_ask {
    const root_page_ports *ports;
    pageline_person person;
    core_str_t address;
    uint64_t since_mark;
} root_line_ask;

typedef struct root_line {
    uint64_t (*mark)(void *context, const root_page_ports *ports);
    pageline_state (*state)(void *context, const root_line_ask *ask);
    bool (*signs)(void *context, const root_page_ports *ports, uint32_t person, core_buf_t *signs);
} root_line;

#endif
