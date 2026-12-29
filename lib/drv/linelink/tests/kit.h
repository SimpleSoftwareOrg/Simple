#ifndef LIB_DRV_LINELINK_TESTS_KIT_H
#define LIB_DRV_LINELINK_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/linelink/linelink.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/hostsim/hostsim_unix.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum {
    KIT_ASK = EV_SCOPE_KINDS + 0,
    KIT_OPENED = EV_SCOPE_KINDS + 1,
    KIT_IN = EV_SCOPE_KINDS + 2,
    KIT_OUT = EV_SCOPE_KINDS + 3,
    KIT_CLOSED = EV_SCOPE_KINDS + 4,
    KIT_TAKEN = EV_SCOPE_KINDS + 5,
    KIT_REFUSED = EV_SCOPE_KINDS + 6,
    KIT_START_MS = 1000,
    KIT_FROM_HELPER = 1,
    KIT_FROM_MAIN = 2
};

typedef struct kit_log {
    uint32_t opened;
    uint32_t closed;
    uint32_t refusals;
    uint32_t broken;
    uint32_t garbled;
    uint32_t reserved;
    uint32_t closed_reason;
    uint32_t closed_connection;
    uint32_t refused_reason;
    uint32_t last_length;
    uint64_t refused_number;
    uint64_t came[LINE_CONNECTIONS + 1];
    uint64_t taken[LINE_CONNECTIONS + 1];
    uint64_t heard[LINE_CONNECTIONS + 1];
} kit_log;

typedef struct kit_helper {
    uint32_t client;
    uint32_t connection;
    uint32_t length;
    uint32_t faults;
    uint32_t have;
    uint32_t reserved;
    uint64_t made;
    uint64_t dropped;
    uint64_t sent;
    uint64_t got;
    uint64_t told;
    bool greeted;
    bool deaf;
    bool silent;
    unsigned char inbox[LINEWIRE_MOST + HOSTSIM_UNIX_ANS_BYTES];
} kit_helper;

typedef struct kit_world {
    linelink link;
    evhost host;
    drvloop loop;
    simfs_t files;
    simclock_t clock;
    hostsim_unix net;
} kit_world;

extern const ev_application linelink_kit_app;
extern kit_world linelink_kit;
extern uint16_t linelink_kit_refuse_kind;

void linelink_kit_app_reset(void);
__attribute__((warn_unused_result)) const kit_log *linelink_kit_log(void);
__attribute__((warn_unused_result)) unsigned char linelink_kit_byte(uint32_t from, uint64_t number, uint32_t index);

__attribute__((warn_unused_result)) linelink_config linelink_kit_config(void);
void linelink_kit_reset(void);
__attribute__((warn_unused_result)) bool linelink_kit_start(void);
void linelink_kit_crash(void);
__attribute__((warn_unused_result)) bool linelink_kit_turn(void);
__attribute__((warn_unused_result)) bool linelink_kit_turns(uint32_t count, uint32_t each_ms);
void linelink_kit_link_only(void);
__attribute__((warn_unused_result)) bool linelink_kit_host_only(void);
__attribute__((warn_unused_result)) bool linelink_kit_ask(uint32_t connection, uint64_t number, uint32_t length);

void linelink_helper_step(kit_helper *helper);
void linelink_helper_cut(kit_helper *helper);
__attribute__((warn_unused_result)) uint32_t linelink_raw(const void *bytes, uint32_t len);

#endif
