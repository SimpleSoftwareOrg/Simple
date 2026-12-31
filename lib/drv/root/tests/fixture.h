#ifndef LIB_DRV_ROOT_TESTS_FIXTURE_H
#define LIB_DRV_ROOT_TESTS_FIXTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/root/src/root_internal.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum {
    FX_TICK = EV_SCOPE_KINDS + 0,
    FX_LINE = EV_SCOPE_KINDS + 1,
    FX_PART = EV_SCOPE_KINDS + 2,
    FX_CLOSE = EV_SCOPE_KINDS + 3,
    FX_STORED = EV_SCOPE_KINDS + 4,
    FX_RECEIVED = EV_SCOPE_KINDS + 5,
    FX_REFUSED = EV_SCOPE_KINDS + 6,
    FX_CLOSED = EV_SCOPE_KINDS + 7,
    FX_SEND = EV_SCOPE_KINDS + 8,
    FX_ISSUER = EV_SCOPE_KINDS + 9,
    FX_REQUEST = EV_SCOPE_KINDS + 10,
    FX_ANSWERED = EV_SCOPE_KINDS + 11,
    FX_NOTE = EV_SCOPE_KINDS + 12
};

enum {
    FX_FRONT = 0,
    FX_STEP_BYTES = 16 * EV_MAX_EVENT_BYTES,
    FX_INBOX_BYTES = 16 * EV_MAX_EVENT_BYTES,
    FX_INBOX_INPUTS = 2,
    FX_BINDINGS = 8,
    FX_LINES = 64,
    FX_LINE_BYTES = 512,
    FX_WALL_SECONDS = 1800000000,
    FX_CLOCK_START_MS = 5000,
    FX_PORT = 8080
};

typedef struct fx_book {
    uint64_t ticks;
    uint64_t seconds;
    uint64_t issuers;
    uint64_t answers;
    uint64_t starts;
    uint64_t others;
} fx_book;

typedef struct fx_state {
    endpoints_state table;
    signin_store keys;
    fx_book book;
} fx_state;

typedef struct fx_line {
    bool error;
    uint64_t said_ms;
    char text[FX_LINE_BYTES];
} fx_line;

typedef struct fx_turn_ops {
    void (*on_turn)(uint32_t turn);
} fx_turn_ops;

extern root_memory fx_memory;
extern root_world fx_world;
extern root_config fx_config;
extern root_binding fx_bindings[FX_BINDINGS];
extern fx_state fx_front;
extern fx_state fx_initial;
extern simclock_t fx_clock;
extern simfs_t fx_data_fs;
extern simfs_t drv_root_fx_blob_fs;
extern simfs_t fx_secret_fs;
extern uint32_t fx_requests;
extern uint32_t fx_exchanges;
extern uint32_t fx_exchanges_at_listen;
extern uint32_t fx_lock_acquires;
extern uint32_t fx_lock_releases;
extern bool fx_lock_busy;
extern bool fx_lock_held;
extern bool fx_port_in_use;
extern uint32_t fx_opens;
extern uint8_t fx_refused_place;
extern ports_kfs_t fx_media_files;
extern ports_kfs_t fx_export_files;
extern char fx_credentials_dir[FX_LINE_BYTES];
extern uint32_t fx_turns;
extern uint32_t fx_turns_left;
extern const fx_turn_ops *fx_on_turn;
extern bool fx_store_loaded_while_running;
extern const ev_application fx_application;
extern const ev_application *fx_serving;

__attribute__((warn_unused_result)) ports_lock_t fx_lock_port(void);
__attribute__((warn_unused_result)) bool fx_listener_init(plis_t *listener);
__attribute__((warn_unused_result)) root_exchanger fx_transport(void);
void fx_say(void *context, const root_said *said);
__attribute__((warn_unused_result)) bool fx_stopping(void *context);
void fx_lines_reset(void);
void fx_keep_keys(bool enabled);
void root_fx_reset(void);
__attribute__((warn_unused_result)) const ev_application *fx_newer_application(void);
__attribute__((warn_unused_result)) bool fx_write_credentials(const char *text);
void fx_set_application(const ev_application *application);
__attribute__((warn_unused_result)) int32_t fx_run_words(const char *const *words, int32_t count);
__attribute__((warn_unused_result)) int32_t fx_serve(uint32_t turns);
__attribute__((warn_unused_result)) uint32_t fx_line_count(void);
__attribute__((warn_unused_result)) const fx_line *fx_line_at(uint32_t index);
__attribute__((warn_unused_result)) bool fx_said(const char *text);
__attribute__((warn_unused_result)) bool fx_said_error(const char *text);
__attribute__((warn_unused_result)) uint32_t fx_said_count(const char *text);
__attribute__((warn_unused_result)) bool fx_store_zero(void);
__attribute__((warn_unused_result)) bool fx_data_has(const char *name);
__attribute__((warn_unused_result)) uint64_t fx_data_size(const char *name);
__attribute__((warn_unused_result)) bool fx_data_append(const char *name, const void *bytes, size_t len);
__attribute__((warn_unused_result)) bool fx_data_put(const char *name, const char *text);
void fx_data_fault(simfs_fault_kind_t kind, uint64_t arg);
__attribute__((warn_unused_result)) uint64_t fx_data_free(void);
void fx_data_room(uint64_t free_bytes);
void fx_data_room_back(void);
void fx_set_endpoint(const char *path, bool accepted);
__attribute__((warn_unused_result)) bool fx_drop_binding(uint16_t kind);
void fx_note_outlet(bool enabled);
void fx_use_rows(bool enabled);
__attribute__((warn_unused_result)) uint64_t fx_push_mark(void);
__attribute__((warn_unused_result)) evhost_config fx_template(void);

#endif
