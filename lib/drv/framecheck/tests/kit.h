#ifndef LIB_DRV_FRAMECHECK_TESTS_KIT_H
#define LIB_DRV_FRAMECHECK_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/blobs/blobs.h"
#include "lib/drv/framecheck/framecheck.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum {
    KIT_SYSTEM = 0,
    KIT_ASK_WANTED = EV_SCOPE_KINDS + 0,
    KIT_OUT_WANTED = EV_SCOPE_KINDS + 1,
    KIT_IN_DONE = EV_SCOPE_KINDS + 2,
    KIT_IN_BLOB_STORED = EV_SCOPE_KINDS + 3,
    KIT_LOG_CAP = 64
};

typedef struct kit_seen_event {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    _Alignas(8) unsigned char payload[FRAMECHECK_DONE_BYTES];
} kit_seen_event;

typedef struct kit_panel_state {
    uint32_t count;
    uint32_t total;
    kit_seen_event events[KIT_LOG_CAP];
} kit_panel_state;

typedef struct kit_env {
    framecheck driver;
    blobs blob_store;
    blobs_windows blob_windows;
    evhost host;
    drvloop loop;
    simfs_t event_fs;
    simfs_t blob_fs;
    simclock_t clock;
    uint64_t blob_stream;
} kit_env;

extern const ev_application kit_app;
extern kit_env framecheck_kit;

void framecheck_kit_reset(void);
__attribute__((warn_unused_result)) bool framecheck_kit_start(void);
__attribute__((warn_unused_result)) bool framecheck_kit_run(void);
void framecheck_kit_turn(void);
__attribute__((warn_unused_result)) bool framecheck_kit_push_wanted(const framecheck_wanted *wanted);
__attribute__((warn_unused_result)) bool framecheck_kit_deliver_raw(uint16_t kind, const void *payload, uint32_t len, bool again);
__attribute__((warn_unused_result)) bool framecheck_kit_store_bytes(const unsigned char *bytes, size_t len,
                                                                    unsigned char hash[FRAMECHECK_HASH_BYTES]);
__attribute__((warn_unused_result)) const kit_panel_state *framecheck_kit_state(void);
void framecheck_kit_clear_panel(void);
void framecheck_kit_fill_wanted(framecheck_wanted *wanted, uint64_t request_num,
                                const unsigned char frame_hash[FRAMECHECK_HASH_BYTES],
                                const unsigned char ref_hash[FRAMECHECK_HASH_BYTES]);

#endif
