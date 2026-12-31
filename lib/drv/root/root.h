#ifndef LIB_DRV_ROOT_ROOT_H
#define LIB_DRV_ROOT_ROOT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/exports/exports.h"
#include "lib/drv/https/https.h"
#include "lib/drv/mediaserve/mediaserve.h"
#include "lib/drv/rootsetup/rootclubpage.h"
#include "lib/drv/rootsetup/rootdriver.h"
#include "lib/drv/rootsetup/rootkeypage.h"
#include "lib/drv/rootsetup/rootkeystore.h"
#include "lib/drv/rootsetup/rootline.h"
#include "lib/drv/rootsetup/rootsetting.h"
#include "lib/drv/rootsetup/rootwatch.h"
#include "lib/rt/evhost/evhost.h"

typedef struct root_binding {
    uint16_t system;
    uint16_t kind;
    uint16_t reply;
    uint8_t driver;
    uint8_t reserved;
    https_settle_fn settle;
} root_binding;

typedef bool (*root_check_fn)(void *context, char *problem, uint32_t capacity);
typedef void (*root_counts_fn)(void *context, char *text, uint32_t capacity);

typedef struct root_config {
    const evhost_config *host;
    const char *program;
    const root_binding *bindings;
    root_check_fn check;
    void *check_context;
    root_counts_fn counts;
    uint16_t binding_count;
    uint16_t front;
    uint16_t issuer_kind;
    uint16_t setting_count;
    const root_driver_spec *drivers;
    uint8_t driver_count;
    uint8_t reserved[3];
    const char *keys_selector;
    const char *endpoints_selector;
    const char *pace_selector;
    const root_setting *settings;
    root_kept kept;
    mserve_text media_page;
    mserve_text media_script;
    mserve_fate media_fate;
    exports_source exports;
    const root_key_page *key_page;
    const root_key_store *key_store;
    const root_club_page *club_page;
    const root_line *line;
    const root_watch_plan *watch;
    const char *const *identifiers;
    uint16_t identifier_count;
    bool local_access;
    bool request_times;
} root_config;

__attribute__((warn_unused_result)) int32_t root_main(const root_config *config, int32_t count, char **words);

#endif
