#ifndef LIB_DRV_ROOTTIMES_SRC_ROOTTIMES_INTERNAL_H
#define LIB_DRV_ROOTTIMES_SRC_ROOTTIMES_INTERNAL_H

#include "lib/drv/roottimes/roottimes.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

enum { ROOT_TIMES_PART_BYTES = 64 };

typedef struct root_times_asked {
    char method[ROOT_TIMES_PART_BYTES];
    char tool[ROOT_TIMES_PART_BYTES];
    char action[ROOT_TIMES_PART_BYTES];
    uint8_t method_bytes;
    uint8_t tool_bytes;
    uint8_t action_bytes;
} root_times_asked;

void root_times_watch(root_memory *memory);
void root_times_note_pages(root_memory *memory);
void root_times_read(core_str_t body, root_times_asked *asked);
void root_times_name(const endpoints_state *table, const root_times_asked *asked, core_buf_t *name);
void root_times_tap_name(const endpoints_state *table, core_str_t tap, core_buf_t *name);

#endif
