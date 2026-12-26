#ifndef TOOLS_LAKE_STRAYWORK_STRAYSYS_H
#define TOOLS_LAKE_STRAYWORK_STRAYSYS_H

#include <stdbool.h>
#include <stdint.h>

bool straysys_processes(void *ctx, uint32_t *into, uint32_t capacity, uint32_t *count);

#endif
