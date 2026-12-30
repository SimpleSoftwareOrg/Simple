#ifndef APPS_FACTORY_ROOT_FACTORY_AGENT_H
#define APPS_FACTORY_ROOT_FACTORY_AGENT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/clone_rows/clone_rows.h"
#include "apps/factory/container/container.h"
#include "apps/factory/disk_rows/disk_rows.h"
#include "apps/factory/keyfiles/factory_model.h"
#include "apps/factory/said_rows/said_rows.h"
#include "apps/factory/scan_rows/scan_rows.h"
#include "lib/base/core/str.h"

enum { FACTORY_AGENT_NAME_MAX = 64, FACTORY_AGENT_MODEL_BYTES = 80, FACTORY_AGENT_WORDS = 3 };

typedef struct factory_agent_settings {
    core_str_t image;
    core_str_t key;
    core_str_t toolchains;
    core_str_t scan;
    core_str_t engine;
    core_str_t login;
    core_str_t out;
    core_str_t opencode_out;
    core_str_t model;
} factory_agent_settings;

typedef struct factory_agent_places {
    const char *runs;
    const char *caches;
    const char *briefs;
} factory_agent_places;

typedef struct factory_agent {
    char image[CONTAINER_IMAGE_MAX + 1];
    char key[FACTORY_MODEL_PATH_MAX];
    char login[CLONE_ROWS_PATH_MAX + 1];
    char out[CLONE_ROWS_PATH_MAX + 1];
    char hosts[CLONE_ROWS_PATH_MAX + 1];
    char stand_in[CLONE_ROWS_PATH_MAX + 1];
    char beside_out[CONTAINER_BESIDE][CLONE_ROWS_PATH_MAX + 1];
    char beside_hosts[CONTAINER_BESIDE][CLONE_ROWS_PATH_MAX + 1];
    char beside_stand_in[CONTAINER_BESIDE][CLONE_ROWS_PATH_MAX + 1];
    char toolchains[CONTAINER_PATH_MAX + 1];
    char scan[CLONE_ROWS_PATH_MAX + 1];
    char said[CLONE_ROWS_PATH_MAX + 1];
    char disk[CLONE_ROWS_PATH_MAX + 1];
    char model[FACTORY_AGENT_MODEL_BYTES];
    const char *command[FACTORY_AGENT_WORDS];
    container_mount mounts[CONTAINER_MOUNTS_MAX];
    container_mount beside_mounts[CONTAINER_BESIDE][CONTAINER_MOUNTS_MAX];
    uint32_t mount_count;
    bool real;
    bool agy;
} factory_agent;

typedef struct factory_agent_box {
    const char *image;
    container_mount mounts[CONTAINER_MOUNTS_MAX];
    container_mount beside_mounts[CONTAINER_BESIDE][CONTAINER_MOUNTS_MAX];
    uint32_t mount_count;
    uint32_t reserved;
} factory_agent_box;

extern const char factory_agent_image_setting[];
extern const char factory_agent_key_setting[];
extern const char factory_agent_toolchains_setting[];
extern const char factory_agent_scan_setting[];
extern const char factory_agent_engine_setting[];
extern const char factory_agent_login_setting[];
extern const char factory_agent_out_setting[];
extern const char factory_agent_opencode_out_setting[];
extern const char factory_agent_model_setting[];

__attribute__((warn_unused_result)) const char *factory_agent_refusal(factory_agent *agent, const factory_agent_settings *given,
                                                                      const factory_agent_places *places);
__attribute__((warn_unused_result)) container_spec factory_agent_spec(const factory_agent *agent);
__attribute__((warn_unused_result)) container_spec factory_agent_beside(const factory_agent *agent, uint32_t index);
void factory_agent_box_of(const factory_agent *agent, const char *image, const char *tools, factory_agent_box *box);
__attribute__((warn_unused_result)) container_spec factory_agent_box_spec(const factory_agent *agent, const factory_agent_box *box);
__attribute__((warn_unused_result)) container_spec factory_agent_box_beside(const factory_agent *agent, const factory_agent_box *box, uint32_t index);
__attribute__((warn_unused_result)) scan_rows_spec factory_agent_scan(const factory_agent *agent, const char *blobs);
__attribute__((warn_unused_result)) said_rows_spec factory_agent_said(const factory_agent *agent, const char *blobs);
__attribute__((warn_unused_result)) disk_rows_spec factory_agent_disk(const factory_agent *agent, const char *work, const char *roots);

#endif
