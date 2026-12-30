#ifndef APPS_CLUB_CLUBD_CLUBD_PAGE_COMPOSE_H
#define APPS_CLUB_CLUBD_CLUBD_PAGE_COMPOSE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/drv/rootsetup/rootclubpage.h"

typedef struct club_page_wish {
    core_str_t address;
    core_str_t email;
    int64_t now_utc;
    uint16_t wide;
    uint8_t line;
    uint8_t reserved[5];
} club_page_wish;

typedef struct club_page_size {
    uint64_t parts;
    uint64_t bytes;
    core_str_t slowest;
    uint32_t slowest_micros;
    uint32_t whole_micros;
    uint32_t reads;
    uint32_t reserved;
} club_page_size;

__attribute__((warn_unused_result)) bool club_page_compose(const root_memory *memory, const club_page_wish *wish, core_buf_t *lines, club_page_size *size);

#endif
