#ifndef APPS_FACTORY_ROOT_FACTORY_AGENT_H
#define APPS_FACTORY_ROOT_FACTORY_AGENT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/container/container.h"
#include "apps/factory/disk_rows/disk_rows.h"
#include "apps/factory/root/factory_model.h"
#include "apps/factory/said_rows/said_rows.h"
#include "apps/factory/scan_rows/scan_rows.h"
#include "lib/base/core/str.h"

typedef struct factory_agent_settings {
    core_str_t image;
    core_str_t key;
    core_str_t toolchains;
    core_str_t scan;
} factory_agent_settings;

typedef struct factory_agent_places {
    const char *runs;
    const char *caches;
    const char *briefs;
} factory_agent_places;

typedef struct factory_agent {
    char image[CONTAINER_IMAGE_MAX + 1];
    char key[FACTORY_MODEL_PATH_MAX];
    char toolchains[CONTAINER_PATH_MAX + 1];
    char scan[CLONE_ROWS_PATH_MAX + 1];
    char said[CLONE_ROWS_PATH_MAX + 1];
    char disk[CLONE_ROWS_PATH_MAX + 1];
    container_mount mounts[CONTAINER_MOUNTS_MAX];
    uint32_t mount_count;
    bool real;
} factory_agent;

extern const char factory_agent_image_setting[];
extern const char factory_agent_key_setting[];
extern const char factory_agent_toolchains_setting[];
extern const char factory_agent_scan_setting[];

const char *factory_agent_refusal(factory_agent *agent, const factory_agent_settings *given,
                                  const factory_agent_places *places);
container_spec factory_agent_spec(const factory_agent *agent);
scan_rows_spec factory_agent_scan(const factory_agent *agent, const char *blobs);
said_rows_spec factory_agent_said(const factory_agent *agent, const char *blobs);
disk_rows_spec factory_agent_disk(const factory_agent *agent, const char *work, const char *roots);

#endif
