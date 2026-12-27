#ifndef TOOLS_POSTSHADOW_TESTS_POSTSHADOW_APP_KIT_H
#define TOOLS_POSTSHADOW_TESTS_POSTSHADOW_APP_KIT_H

#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "tools/postshadow/postshadow.h"

typedef struct postshadow_app_sent {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    int64_t published_utc;
    core_str_t text;
} postshadow_app_sent;

const postshadow_channel_counts *postshadow_app_compare(ports_kfs_t files, const postshadow_app_sent *sent, int *exit_code);

#endif
