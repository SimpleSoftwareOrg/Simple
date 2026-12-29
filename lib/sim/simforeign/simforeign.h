#ifndef LIB_SIM_SIMFOREIGN_SIMFOREIGN_H
#define LIB_SIM_SIMFOREIGN_SIMFOREIGN_H

#include <stdint.h>

#include "lib/base/ports/foreign.h"
#include "lib/base/ports/ports.h"

enum { SIMFOREIGN_PICTURE_HEAD_BYTES = 33 };

typedef struct simforeign {
    ports_kfs_t files;
    ports_foreign_err planted;
} simforeign;

__attribute__((warn_unused_result)) ports_foreign simforeign_port(simforeign *folder);

__attribute__((warn_unused_result)) size_t simforeign_picture_head(unsigned char *bytes, size_t cap, uint32_t width, uint32_t height);

#endif
