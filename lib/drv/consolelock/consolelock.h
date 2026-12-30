#ifndef LIB_DRV_CONSOLELOCK_CONSOLELOCK_H
#define LIB_DRV_CONSOLELOCK_CONSOLELOCK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/loop/drvport.h"
#include "lib/mod/consolelock/catalog/consolelock_catalog.h"

enum {
    CONSOLELOCK_PATH_MAX = 255,
    CONSOLELOCK_PENDING_MAX = 8,
    CONSOLELOCK_RESULT_MAX_BYTES = CONSOLELOCK_LOCKED_BYTES
};

typedef enum consolelock_stat_rc {
    CONSOLELOCK_STAT_MISSING = 0,
    CONSOLELOCK_STAT_REGULAR,
    CONSOLELOCK_STAT_PERM,
    CONSOLELOCK_STAT_SYMLINK,
    CONSOLELOCK_STAT_NOT_REGULAR,
    CONSOLELOCK_STAT_IO
} consolelock_stat_rc;

typedef struct consolelock_stat_ops {
    consolelock_stat_rc (*probe)(void *context, const char *path, uint32_t *out_uid);
} consolelock_stat_ops;

typedef struct consolelock_stat_port {
    const consolelock_stat_ops *ops;
    void *context;
} consolelock_stat_port;

typedef struct consolelock_kinds {
    uint16_t system;
    uint16_t probe_kind;
    uint16_t locked_kind;
    uint16_t unlocked_kind;
} consolelock_kinds;

typedef struct consolelock_config {
    evhost *host;
    consolelock_stat_port stat_port;
    consolelock_kinds kinds;
    core_str_t lock_path;
    uint32_t expected_uid;
    uint32_t reserved;
} consolelock_config;

typedef struct consolelock_pending {
    uint16_t kind;
    uint16_t len;
    uint32_t reserved;
    _Alignas(8) unsigned char payload[CONSOLELOCK_RESULT_MAX_BYTES];
} consolelock_pending;

typedef struct consolelock {
    consolelock_config config;
    drv_inlet inlet;
    _Alignas(8) unsigned char held[CONSOLELOCK_RESULT_MAX_BYTES];
    consolelock_pending pending[CONSOLELOCK_PENDING_MAX];
    uint32_t pending_first;
    uint32_t pending_count;
    uint32_t dropped_answers;
    size_t lock_path_len;
    char lock_path[CONSOLELOCK_PATH_MAX + 1u];
    uint8_t last_locked;
    uint8_t last_reason;
    bool reported;
    bool ready;
} consolelock;

__attribute__((warn_unused_result)) bool consolelock_init(consolelock *driver, const consolelock_config *config);
__attribute__((warn_unused_result)) drv consolelock_driver(consolelock *driver);
void consolelock_take_delivery(consolelock *driver, const evhost_delivery *delivery);
void consolelock_turn_step(consolelock *driver, const drv_turn *turn);
__attribute__((warn_unused_result)) bool consolelock_is_locked(const consolelock *driver);
__attribute__((warn_unused_result)) uint8_t consolelock_last_reason(const consolelock *driver);
__attribute__((warn_unused_result)) bool consolelock_classify(consolelock_stat_rc stat_rc, uint32_t file_uid, uint32_t expected_uid, uint8_t *out_reason);
__attribute__((warn_unused_result)) consolelock_stat_port consolelock_posix_stat_port(void);

#endif
