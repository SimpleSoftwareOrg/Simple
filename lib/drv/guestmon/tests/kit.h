#ifndef LIB_DRV_GUESTMON_TESTS_KIT_H
#define LIB_DRV_GUESTMON_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/blobs/blobs.h"
#include "lib/drv/guestmon/guestmon.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/qmpsim/qmpsim.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simforeign/simforeign.h"
#include "lib/sim/simfs/simfs.h"

enum {
    KIT_SYSTEM = 0,
    KIT_ASK_MOVE = EV_SCOPE_KINDS + 0,
    KIT_ASK_BUTTON = EV_SCOPE_KINDS + 1,
    KIT_ASK_KEY = EV_SCOPE_KINDS + 2,
    KIT_ASK_SHOT = EV_SCOPE_KINDS + 3,
    KIT_OUT_MOVE = EV_SCOPE_KINDS + 4,
    KIT_OUT_BUTTON = EV_SCOPE_KINDS + 5,
    KIT_OUT_KEY = EV_SCOPE_KINDS + 6,
    KIT_OUT_SHOT = EV_SCOPE_KINDS + 7,
    KIT_IN_DONE = EV_SCOPE_KINDS + 8,
    KIT_IN_SHOT_DONE = EV_SCOPE_KINDS + 9,
    KIT_IN_FAILED = EV_SCOPE_KINDS + 10,
    KIT_IN_UP = EV_SCOPE_KINDS + 11,
    KIT_IN_DOWN = EV_SCOPE_KINDS + 12,
    KIT_IN_VM_EVENT = EV_SCOPE_KINDS + 13,
    KIT_IN_BLOB_STORED = EV_SCOPE_KINDS + 14,
    KIT_OUT_RELEASE = EV_SCOPE_KINDS + 15,
    KIT_LOG_CAP = 64,
    KIT_SIM_REC_CAP = 8192
};

typedef enum kit_shot_mode {
    KIT_SHOT_NONE = 0,
    KIT_SHOT_WRITE_OK,
    KIT_SHOT_WRITE_TOO_LARGE,
    KIT_SHOT_WRITE_EMPTY,
    KIT_SHOT_WRITE_TEXT
} kit_shot_mode;

typedef struct kit_seen_event {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    _Alignas(8) unsigned char payload[GUESTMON_SHOT_DONE_BYTES];
} kit_seen_event;

typedef struct kit_panel_state {
    uint32_t count;
    uint32_t total;
    kit_seen_event events[KIT_LOG_CAP];
} kit_panel_state;

typedef struct kit_env {
    guestmon monitor;
    blobs blob_store;
    blobs_windows blob_windows;
    evhost host;
    drvloop loop;
    simfs_t event_fs;
    simfs_t blob_fs;
    simfs_t shot_fs;
    simforeign shot_folder;
    simclock_t clock;
    qmpsim peer;
    kit_shot_mode shot_mode;
    uint32_t shot_size;
    uint32_t shot_width;
    unsigned char shot_fill;
    char sim_rec[KIT_SIM_REC_CAP];
    char last_shot_name[GUESTMON_SHOT_NAME_BYTES + 1u];
    uint32_t send_count_when_down;
    uint32_t max_cmds_in_flight;
    uint32_t cmds_in_flight;
} kit_env;

extern const ev_application kit_app;
extern kit_env guestmon_kit;

void guestmon_kit_reset(const qmpsim_step *steps, size_t step_count, uint32_t timeout_ms);
void guestmon_kit_set_steps(const qmpsim_step *steps, size_t step_count);
__attribute__((warn_unused_result)) bool guestmon_kit_start(void);
__attribute__((warn_unused_result)) bool guestmon_kit_reopen_no_io(void);
void guestmon_kit_turn(void);
__attribute__((warn_unused_result)) bool guestmon_kit_run(void);
void guestmon_kit_advance(uint64_t millis);
__attribute__((warn_unused_result)) bool guestmon_kit_push_move(uint64_t req_num, uint16_t pos_x, uint16_t pos_y);
__attribute__((warn_unused_result)) bool guestmon_kit_push_button(uint64_t req_num, uint8_t button, uint8_t pressed);
__attribute__((warn_unused_result)) bool guestmon_kit_push_key(uint64_t req_num, uint16_t key_code, uint8_t pressed);
__attribute__((warn_unused_result)) bool guestmon_kit_push_shot(uint64_t req_num);
__attribute__((warn_unused_result)) bool guestmon_kit_deliver_raw(uint16_t kind, const void *payload, uint32_t len, bool again);
__attribute__((warn_unused_result)) const kit_panel_state *guestmon_kit_state(void);
void guestmon_kit_clear_panel(void);
void guestmon_kit_write_shot(const char *name, const unsigned char *bytes, size_t len);
__attribute__((warn_unused_result)) bool guestmon_kit_shot_exists(const char *name);
__attribute__((warn_unused_result)) bool guestmon_kit_blob_exists(const unsigned char *hash, uint32_t *out_len);
void guestmon_kit_clear_recorded(void);
__attribute__((warn_unused_result)) core_str_t guestmon_kit_recorded(void);

#endif
