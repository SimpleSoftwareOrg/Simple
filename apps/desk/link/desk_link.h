#ifndef APPS_DESK_LINK_DESK_LINK_H
#define APPS_DESK_LINK_DESK_LINK_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/desk/pages/desk_pages.h"
#include "lib/base/core/buf.h"
#include "lib/base/ports/ports.h"

enum {
    DESK_LINK_HOST_LINES_MOST = 256,
    DESK_LINK_HOSTS_MOST = DESK_LINK_HOST_LINES_MOST * (DESKPLAN_HOST_MAX + 3),
    DESK_LINK_PAGE_MOST = 1024
};

typedef enum desk_link_answer {
    DESK_LINK_WRITTEN = 1,
    DESK_LINK_OTHER_PLAN = 2,
    DESK_LINK_HOST_NOT_LISTED = 3,
    DESK_LINK_CANNOT_WRITE = 4
} desk_link_answer;

typedef struct desk_link_pair {
    uint8_t plan_hash[WORK_HASH_BYTES];
    uint8_t site_hash[WORK_HASH_BYTES];
} desk_link_pair;

typedef struct desk_link_folders {
    ports_kfs_t run;
    ports_kfs_t config;
} desk_link_folders;

typedef struct desk_link_room {
    char hosts[DESK_LINK_HOSTS_MOST];
    char page[DESK_LINK_PAGE_MOST];
} desk_link_room;

__attribute__((warn_unused_result)) bool desk_link_host_ok(core_str_t hosts, core_str_t host, bool only_test);
__attribute__((warn_unused_result)) bool desk_link_page(core_buf_t *out, const deskplan_start_t *start);
__attribute__((warn_unused_result)) desk_link_answer desk_link_write(const desk_link_folders *folders, desk_link_room *room, const desk_pages_plan *loaded,
                                                                     const desk_link_pair *wanted);

#endif
