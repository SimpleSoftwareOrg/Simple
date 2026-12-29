#ifndef LIB_DRV_CONSOLELOCK_TESTS_KIT_H
#define LIB_DRV_CONSOLELOCK_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/consolelock/consolelock.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum {
    CL_KIT_SYSTEM = 0,
    CL_KIT_ASK_PROBE = EV_SCOPE_KINDS + 0,
    CL_KIT_OUT_PROBE = EV_SCOPE_KINDS + 1,
    CL_KIT_IN_LOCKED = EV_SCOPE_KINDS + 2,
    CL_KIT_IN_UNLOCKED = EV_SCOPE_KINDS + 3,
    CL_KIT_LOG_CAP = 64
};

typedef enum cl_kit_override {
    CL_OVR_NONE = 0,
    CL_OVR_PERM,
    CL_OVR_SYMLINK,
    CL_OVR_NOT_REGULAR
} cl_kit_override;

typedef struct cl_kit_seen {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    _Alignas(8) unsigned char payload[CONSOLELOCK_LOCKED_BYTES];
} cl_kit_seen;

typedef struct cl_kit_state {
    uint32_t count;
    uint32_t total;
    cl_kit_seen events[CL_KIT_LOG_CAP];
} cl_kit_state;

typedef struct cl_kit_env {
    consolelock probe;
    evhost host;
    drvloop loop;
    simfs_t event_fs;
    simfs_t lock_fs;
    simclock_t clock;
    uint32_t expected_uid;
    uint32_t sim_uid;
    cl_kit_override ovr;
    uint32_t probe_calls;
} cl_kit_env;

extern const ev_application cl_kit_app;
extern cl_kit_env consolelock_kit;

void consolelock_kit_reset(uint32_t expected_uid, uint32_t sim_uid);
__attribute__((warn_unused_result)) bool consolelock_kit_start(const char *lock_name);
void consolelock_kit_turn(void);
__attribute__((warn_unused_result)) bool consolelock_kit_run(void);
__attribute__((warn_unused_result)) bool consolelock_kit_push_probe(uint64_t probe_num);
__attribute__((warn_unused_result)) bool consolelock_kit_deliver_raw(const void *payload, uint32_t len, bool again);
void consolelock_kit_create_file(const char *name, const unsigned char *bytes, size_t len);
void consolelock_kit_remove_file(const char *name);
__attribute__((warn_unused_result)) const cl_kit_state *consolelock_kit_state(void);
void consolelock_kit_clear_panel(void);

#endif
