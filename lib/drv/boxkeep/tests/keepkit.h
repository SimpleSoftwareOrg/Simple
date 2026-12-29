#ifndef LIB_DRV_BOXKEEP_TESTS_KEEPKIT_H
#define LIB_DRV_BOXKEEP_TESTS_KEEPKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/boxkeep/boxkeep.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simproc/simproc.h"

enum {
    KEEPKIT_KEEPERS = 2,
    KEEPKIT_CWD_FD = 3,
    KEEPKIT_BOOT = 77,
    KEEPKIT_START_MS = 1000,
    KEEPKIT_LAST_MS = 3500,
    KEEPKIT_FLOOD_BYTES = 393216,
    KEEPKIT_BRIM_BYTES = 327680,
    KEEPKIT_DISK_BYTES = 1048576,
    KEEPKIT_LOCK_WAIT_MS = 2000,
    KEEPKIT_TURN_MS = 500,
    KEEPKIT_DRAIN_MS = 1000,
    KEEPKIT_RETRY_MS = 5000,
    KEEPKIT_LOOK_MS = 500,
    KEEPKIT_TERM_MS = 5000,
    KEEPKIT_WALL_MS = 60000,
    KEEPKIT_CLEARS = 16,
    KEEPKIT_CLEAR_LIMIT_MS = 60000,
    KEEPKIT_CLEAR_AGAIN_MS = 1000,
    KEEPKIT_CLEAR_RETRY_MS = 30000,
    KEEPKIT_CLEAR_GAP_MS = 5000
};

typedef struct keepkit_lock {
    int32_t who;
} keepkit_lock;

typedef struct keepkit_box {
    const char *command;
    uint64_t appears_ms;
    uint32_t fails;
    uint32_t clears;
    uint32_t strange;
    bool there;
    uint64_t at_ms[KEEPKIT_CLEARS];
} keepkit_box;

typedef struct keepkit {
    simfs_t disk;
    simclock_t clock;
    simproc world;
    keepkit_box box;
    const char *program;
    uint64_t boot;
    int32_t holder;
    uint32_t opened_folders;
    uint32_t wrong_turns;
    char lock_path[128];
    keepkit_lock locks[KEEPKIT_KEEPERS];
    boxkeep keepers[KEEPKIT_KEEPERS];
} keepkit;

extern const attemptfile_key keepkit_key;

__attribute__((warn_unused_result)) keepkit *keepkit_begin_world(const char *program, uint64_t seed);
__attribute__((warn_unused_result)) keepkit *keepkit_now(void);
__attribute__((warn_unused_result)) uint64_t keepkit_time(void);
__attribute__((warn_unused_result)) core_str_t keepkit_flood(void);
void keepkit_put(const char *name, const void *bytes, size_t count);
void keepkit_remove(const char *name);
void keepkit_order(const char *cwd, const char *program);
void keepkit_clear(const char *command);
__attribute__((warn_unused_result)) bool keepkit_box_is_there(void);
void keepkit_wall(uint64_t wall_limit_ms);
void keepkit_stop(void);
__attribute__((warn_unused_result)) boxkeep_config keepkit_config(int32_t who);
__attribute__((warn_unused_result)) boxkeep_rc keepkit_start(int32_t who);
__attribute__((warn_unused_result)) boxkeep_rc keepkit_settle(int32_t who);
__attribute__((warn_unused_result)) boxkeep_rc keepkit_turn(int32_t who);
__attribute__((warn_unused_result)) boxkeep_rc keepkit_live(int32_t who);
__attribute__((warn_unused_result)) bool keepkit_dead(void);
__attribute__((warn_unused_result)) uint64_t keepkit_used(void);
__attribute__((warn_unused_result)) bool keepkit_fault(simfs_fault_kind_t kind, uint64_t amount);
__attribute__((warn_unused_result)) bool keepkit_there(const char *name);
__attribute__((warn_unused_result)) bool keepkit_holds(const char *name, core_str_t bytes);
__attribute__((warn_unused_result)) bool keepkit_end(attemptfile_end *end);
__attribute__((warn_unused_result)) uint32_t keepkit_closed_folders(void);
__attribute__((warn_unused_result)) uint32_t keepkit_signals(uint64_t *first_ms);
__attribute__((warn_unused_result)) uint32_t keepkit_starts(void);
__attribute__((warn_unused_result)) bool keepkit_digest_fits(const attemptfile_end *end);

#endif
