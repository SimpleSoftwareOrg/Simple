#ifndef LIB_DRV_PROC_TESTS_KIT_H
#define LIB_DRV_PROC_TESTS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/blobs/blobs.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/drv/proc/proc.h"
#include "lib/mod/proc/catalog/proc_catalog.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simproc/simproc.h"

enum {
    KIT_SYSTEM = 0,
    KIT_ASK_START = EV_SCOPE_KINDS + 0,
    KIT_ASK_KILL = EV_SCOPE_KINDS + 1,
    KIT_OUT_START = EV_SCOPE_KINDS + 2,
    KIT_OUT_KILL = EV_SCOPE_KINDS + 3,
    KIT_IN_STARTED = EV_SCOPE_KINDS + 4,
    KIT_IN_EXITED = EV_SCOPE_KINDS + 5,
    KIT_IN_KILLED = EV_SCOPE_KINDS + 6,
    KIT_IN_TIMED_OUT = EV_SCOPE_KINDS + 7,
    KIT_IN_UNKNOWN = EV_SCOPE_KINDS + 8,
    KIT_IN_REFUSED = EV_SCOPE_KINDS + 9,
    KIT_IN_OUTPUT = EV_SCOPE_KINDS + 10,
    KIT_IN_BLOB_STORED = EV_SCOPE_KINDS + 11,
    KIT_LOG_CAP = 128,
    KIT_WALL_MS = 60000,
    KIT_CYCLE_TURNS = 3,
    KIT_CWD_FD = 3
};

typedef enum kit_choice {
    KIT_ECHO = 0,
    KIT_HANG,
    KIT_STUBBORN,
    KIT_MISSING,
    KIT_NOPE,
    KIT_BAD_CWD,
    KIT_CRED,
    KIT_BAD_UINT,
    KIT_FLOOD,
    KIT_MARKER,
    KIT_CHATTY,
    KIT_ESCAPE,
    KIT_STICKY,
    KIT_STUCK,
    KIT_CHOICES
} kit_choice;

typedef struct kit_ask {
    uint64_t starts;
    uint64_t run_id;
    uint32_t wall_limit_ms;
    uint8_t choice;
    uint8_t reserved[3];
} kit_ask;

typedef struct kit_pick {
    uint64_t run_id;
    uint32_t nth;
    uint16_t kind;
    uint16_t reserved;
} kit_pick;

typedef struct kit_seen_event {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    _Alignas(8) unsigned char payload[PROC_EXITED_BYTES];
} kit_seen_event;

typedef struct kit_lab_state {
    uint32_t count;
    uint32_t total;
    kit_seen_event events[KIT_LOG_CAP];
} kit_lab_state;

typedef struct kit_env {
    procd driver;
    evhost host;
    drvloop loop;
    simfs_t event_fs;
    simclock_t clock;
    simproc world;
    blobs store;
    blobs_windows windows;
    simfs_t blob_fs;
    uint32_t run_limit;
    const char *instance;
    uint32_t opens;
    uint32_t closes;
    uint64_t delivery_seq;
} kit_env;

extern const ev_application kit_app;
extern kit_env procd_kit;
extern kit_lab_state kit_lab_mem;

void kit_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out);
void kit_on_answer(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out);
void proc_kit_fold(void *state_ptr, const ev_head *head, const unsigned char *payload);
void procd_kit_reset(void);
__attribute__((warn_unused_result)) bool procd_kit_start(void);
__attribute__((warn_unused_result)) bool procd_kit_ready(void);
__attribute__((warn_unused_result)) bool procd_kit_ready_keyed(void);
__attribute__((warn_unused_result)) bool procd_kit_reopen(void);
__attribute__((warn_unused_result)) drvloop_rc procd_kit_turns(uint32_t count);
void procd_kit_advance(uint64_t millis);
__attribute__((warn_unused_result)) bool procd_kit_ask(uint64_t run_id, uint8_t choice, uint32_t wall_limit_ms);
__attribute__((warn_unused_result)) bool procd_kit_started(uint64_t run_id, uint8_t choice, uint32_t wall_limit_ms);
__attribute__((warn_unused_result)) bool procd_kit_kill(uint64_t run_id, uint32_t grace_ms);
__attribute__((warn_unused_result)) uint64_t procd_kit_deliver(uint16_t kind, const void *payload, uint32_t len, bool again);
__attribute__((warn_unused_result)) const kit_lab_state *procd_kit_state(void);
void procd_kit_clear_lab(void);
__attribute__((warn_unused_result)) const kit_seen_event *procd_kit_find(uint16_t kind, uint64_t run_id);
__attribute__((warn_unused_result)) bool procd_kit_copy(uint16_t kind, uint64_t run_id, void *out, size_t len);
__attribute__((warn_unused_result)) uint32_t procd_kit_count(uint16_t kind);
__attribute__((warn_unused_result)) bool procd_kit_output_nth(uint64_t run_id, uint32_t nth, proc_output_stored *out);
__attribute__((warn_unused_result)) bool procd_kit_unknown_nth(uint64_t run_id, uint32_t nth, proc_unknown *out);
__attribute__((warn_unused_result)) bool procd_kit_log_holds(const void *needle, size_t len);
__attribute__((warn_unused_result)) bool procd_kit_blob_holds(const unsigned char *hash, uint32_t length, const void *needle, size_t len);
__attribute__((warn_unused_result)) bool procd_kit_outputs_readable(uint32_t *named);

#endif
