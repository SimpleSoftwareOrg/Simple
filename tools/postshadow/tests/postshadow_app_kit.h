#ifndef TOOLS_POSTSHADOW_TESTS_POSTSHADOW_APP_KIT_H
#define TOOLS_POSTSHADOW_TESTS_POSTSHADOW_APP_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "tools/postshadow/postshadow.h"

typedef struct postshadow_app_sent {
    uint8_t event_id[EDITORIAL_ID_BYTES];
    int64_t published_utc;
    core_str_t text;
} postshadow_app_sent;

typedef struct postshadow_app_query {
    const unsigned char *export_data;
    size_t export_size;
    const char *week;
    const char *channel_map;
    uint64_t tolerance_s;
    bool has_tolerance;
    bool show_text;
    uint8_t reserved[6];
} postshadow_app_query;

typedef struct postshadow_app_reply {
    const postshadow_report *report;
    const char *stdout_text;
    const char *stderr_text;
    int32_t exit_code;
    uint8_t reserved[4];
} postshadow_app_reply;

__attribute__((warn_unused_result)) const postshadow_channel_counts *postshadow_app_compare(ports_kfs_t files, const postshadow_app_sent *sent, int *exit_code);
__attribute__((warn_unused_result)) postshadow_app_reply postshadow_app_run(ports_kfs_t files, const postshadow_app_query *query);

#endif
