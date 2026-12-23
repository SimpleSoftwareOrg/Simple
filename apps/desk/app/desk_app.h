#ifndef APPS_DESK_APP_DESK_APP_H
#define APPS_DESK_APP_DESK_APP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/drv/blobs/blobs.h"
#include "lib/drv/clock/drvclock.h"
#include "lib/drv/consolelock/consolelock.h"
#include "lib/drv/framecheck/framecheck.h"
#include "lib/drv/guestmon/guestmon.h"
#include "lib/drv/https/https.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/drv/secrets/secrets.h"
#include "lib/io/qmp/qmp_io.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"
#include "systems/desk/system/desk_system.h"
#include "systems/desk/work/catalog/work_catalog.h"
#include "systems/desk/work/content_bind/content_bind.h"

enum {
    DESK_WORD_NONE = 0,
    DESK_WORD_WAITING = 1,
    DESK_WORD_SHOWN = 2,
    DESK_WORD_REFUSED = 3
};

enum { DESK_APP_WORD_WAIT_US = 5000000 };

typedef struct desk_app_word {
    int64_t deadline_us;
    uint32_t number;
    uint8_t state;
} desk_app_word;

enum {
    DESK_FOCUS_UNCHECKED = 0,
    DESK_FOCUS_ON_FIELD = 1,
    DESK_FOCUS_ELSEWHERE = 2
};

enum {
    DESK_APP_SYSTEM = 0,
    DESK_APP_PLAN_KINDS = 160,
    DESK_APP_PLAN_REFS = 512,
    DESK_APP_PLAN_INSTANCES = 16,
    DESK_APP_GROUP_BYTES = 4194304,
    DESK_APP_WINDOW_BYTES = 73728,
    DESK_APP_BLOCK_BYTES = 4096,
    DESK_APP_REFUSAL_LIMIT = 8,
    DESK_APP_HOST_MEMORY_BYTES = DESK_APP_GROUP_BYTES + RAWFILE_COMMIT_BYTES +
                                 2 * DESK_APP_WINDOW_BYTES + 131072,
    DESK_APP_REPLAY_MEMORY_BYTES = 2 * (DESK_APP_GROUP_BYTES + RAWFILE_COMMIT_BYTES) +
                                   2 * DESK_APP_WINDOW_BYTES,
    DESK_APP_SCRATCH_BYTES = CBIND_SCRATCH_BYTES + 4096,
    DESK_APP_SECRET_NAMES = 2,
    DESK_APP_SECRET_NAME_MAX = 64,
    DESK_APP_BRIDGE_COUNT = 16,
    DESK_APP_QUEUE_CAP = 64,
    DESK_APP_QUEUE_PAYLOAD_MAX = 2056,
    DESK_APP_ERR_NONE = 0,
    DESK_APP_ERR_UNMAPPED_KEY = 2,
    DESK_APP_ERR_BAD_COORD = 3,
    DESK_APP_ERR_BLOB_KEY = 4,
    DESK_APP_ERR_STUCK_KEY = 5,
    DESK_APP_ERR_FOCUS_ELSEWHERE = 6,
    DESK_APP_ERR_WORD_NOT_SHOWN = 7,
    DESK_APP_DEFAULT_WIDTH = 1280,
    DESK_APP_DEFAULT_HEIGHT = 800,
    DESK_APP_DEFAULT_VERIFIER_TIMEOUT_S = 5,
    DESK_APP_VERIFIER_TIMEOUT_MAX_S = 60,
    DESK_APP_LOOP_DRIVERS = 4,
    DESK_APP_LOOP_BINDINGS = 7,
    DESK_APP_LOOP_BINDINGS_MOST = 9
};

typedef enum desk_app_rc {
    DESK_APP_OK = 0,
    DESK_APP_E_ARG,
    DESK_APP_E_CONFIG,
    DESK_APP_E_SECRETS,
    DESK_APP_E_HOST,
    DESK_APP_E_DRIVER,
    DESK_APP_E_FORBIDDEN,
    DESK_APP_E_FULL,
    DESK_APP_E_CLOSED,
    DESK_APP_E_LOW_SPACE
} desk_app_rc;

typedef enum desk_app_bridge_form {
    DESK_BRIDGE_COPY = 1,
    DESK_BRIDGE_RUN_STARTED = 2
} desk_app_bridge_form;

typedef struct desk_app_bridge_row {
    uint16_t outlet_kind;
    uint16_t input_kind;
    uint8_t form;
    uint8_t reserved[3];
} desk_app_bridge_row;

typedef enum desk_app_mon_kind {
    DESK_MON_NONE = 0,
    DESK_MON_MOVE = 1,
    DESK_MON_BUTTON = 2,
    DESK_MON_KEY = 3,
    DESK_MON_SHOT = 4,
    DESK_MON_BLOB_KEY = 5
} desk_app_mon_kind;

enum { DESK_APP_RELEASE_TRIES = 3, DESK_APP_KEY_WORD_BITS = 64, DESK_APP_KEY_WORDS = 2 };

typedef struct desk_app_keys {
    uint64_t words[DESK_APP_KEY_WORDS];
} desk_app_keys;

_Static_assert(GUESTMON_KEY_CODE_MAX <= DESK_APP_KEY_WORDS * DESK_APP_KEY_WORD_BITS, "every key has its bit");

typedef struct desk_app_mon_req {
    uint8_t kind;
    uint8_t button_or_pressed;
    uint16_t key_or_pad;
    uint32_t pos_x;
    uint32_t pos_y;
    uint32_t key_index;
    uint64_t request_id;
    uint8_t blob_hash[EV_BLOB_HASH_BYTES];
} desk_app_mon_req;

typedef struct desk_app_queued {
    uint16_t kind;
    uint16_t reserved;
    uint32_t len;
    unsigned char payload[DESK_APP_QUEUE_PAYLOAD_MAX];
} desk_app_queued;

typedef struct desk_app_verifier_wait {
    uint8_t active;
    uint8_t question_kind;
    uint8_t question_code;
    uint8_t reserved;
    uint16_t step_index;
    uint16_t pad;
    uint32_t run_id;
    uint32_t reserved_pad;
    uint8_t frame_hash[WORK_HASH_BYTES];
    uint8_t field_hash[WORK_HASH_BYTES];
    uint8_t field_code;
    uint8_t tail_pad[7];
} desk_app_verifier_wait;

typedef struct desk_app_landmark_wait {
    uint8_t active;
    uint8_t reserved[7];
    guest_console_landmark_wanted wanted;
} desk_app_landmark_wait;

typedef struct desk_app_counts {
    uint64_t bridge_pushed;
    uint64_t bridge_dropped;
    uint64_t host_dropped;
    uint64_t monitor_sent;
    uint64_t monitor_cancelled;
    uint64_t unmapped_keys;
    uint64_t bad_coords;
    uint64_t monitor_up_events;
    uint64_t monitor_down_events;
    uint64_t vm_events;
    uint64_t forbidden_inputs;
    uint64_t probe_runs;
    uint64_t media_staged_count;
    uint64_t media_cleared_count;
    uint64_t media_clear_failures;
} desk_app_counts;

typedef struct desk_app_config {
    ports_kfs_t data_files;
    core_str_t event_file_name;
    ports_kfs_t blob_files;
    ports_kfs_t shots_files;
    ports_foreign shots_reader;
    ports_kfs_t media_files;
    ports_kfs_t creds_dir;
    core_str_t creds_file;
    ports_lock_t lock;
    core_str_t lock_key;
    ports_clock_t mono;
    ports_wall_t wall;
    ports_random_t random;
    qmp_port qmp;
    consolelock_stat_port console_stat;
    https_transport transport;
    https_sink sink;
    core_str_t socket_path;
    core_str_t shots_dir;
    core_str_t lock_path;
    uint32_t lock_uid;
    core_str_t club_host;
    core_str_t club_path;
    core_str_t club_secret_name;
    core_str_t verifier_secret_name;
    uint32_t display_width;
    uint32_t display_height;
    uint32_t qmp_timeout_ms;
    uint32_t verifier_timeout_s;
    bool check_states;
    uint8_t reserved[7];
} desk_app_config;

typedef void (*desk_app_observe_fn)(void *context, const evhost_delivery *delivery);

typedef struct desk_content_query {
    const content_bind_state *state;
    const uint8_t *target_hash;
    uint8_t slot;
    uint8_t is_text;
    uint8_t reserved[2];
} desk_content_query;

typedef struct desk_app_memory {
    _Alignas(8) unsigned char host_bytes[DESK_APP_HOST_MEMORY_BYTES];
    _Alignas(16) unsigned char scratch[DESK_APP_SCRATCH_BYTES];
    _Alignas(8) unsigned char blob_key_scratch[CBIND_JPULL_SCRATCH];
    _Alignas(8) unsigned char content_work[CBIND_REPLY_WORK_BYTES];
    _Alignas(8) unsigned char content_image_work[CBIND_REPLY_IMAGE_WORK_BYTES];
    _Alignas(8) evplan_kind kinds[DESK_APP_PLAN_KINDS];
    _Alignas(8) evplan_ref refs[DESK_APP_PLAN_REFS];
    _Alignas(8) evplan_instance instances[DESK_APP_PLAN_INSTANCES];
    blobs_windows windows;
    desk_app_config open_config;
    desk_system_binding sys_binding;
    const ev_system *bound_systems[1];
    ev_application bound_app;
} desk_app_memory;

typedef struct desk_app {
    desk_app_config config;
    desk_app_memory *memory;
    evhost host;
    evhost_report open_report;
    rawfile_guard guard;
    drvloop loop;
    drvclock clock_drv;
    blobs blobs_drv;
    https https_drv;
    https_kinds https_row;
    framecheck framecheck_drv;
    secrets secret_store;
    guestmon guestmon_drv;
    consolelock consolelock_drv;
    drv guestmon_port;
    drv consolelock_port;
    char club_secret[DESK_APP_SECRET_NAME_MAX + 1u];
    char verifier_secret[DESK_APP_SECRET_NAME_MAX + 1u];
    size_t club_secret_len;
    size_t verifier_secret_len;
    desk_app_queued bridge_q[DESK_APP_QUEUE_CAP];
    uint32_t bridge_head;
    uint32_t bridge_count;
    desk_app_queued host_q[DESK_APP_QUEUE_CAP];
    uint32_t host_head;
    uint32_t host_count;
    desk_app_mon_req mon_q[DESK_APP_QUEUE_CAP];
    uint32_t mon_head;
    uint32_t mon_count;
    uint8_t mon_active_kind;
    uint8_t last_probe_status;
    uint8_t probe_seen;
    uint8_t clock_started;
    uint8_t open;
    uint8_t reserved_state[3];
    uint64_t mon_active_req_id;
    uint64_t mon_active_req_num;
    desk_app_keys mon_keys_down;
    guest_gate_number mon_number;
    uint8_t mon_focus;
    desk_app_word mon_word;
    uint16_t mon_active_key_code;
    uint8_t mon_active_key_pressed;
    uint8_t mon_release_pending;
    uint8_t mon_release_active;
    uint8_t mon_release_refused;
    uint8_t mon_key_pad[2];
    uint64_t next_mon_req_num;
    uint64_t next_probe_num;
    uint64_t tick_origin_ms;
    uint64_t tick_last_ms;
    uint32_t tick_last_s;
    uint32_t reserved_tick;
    desk_app_verifier_wait verify_wait;
    desk_app_verifier_wait preview_wait;
    desk_app_landmark_wait landmark_wait;
    desk_app_counts counts;
    uint16_t sel_input;
    uint16_t sel_screen;
    uint16_t sel_gate;
    uint16_t sel_console;
    uint16_t sel_run;
    uint16_t sel_verify;
    uint16_t sel_evidence;
    uint16_t sel_site_rest;
    uint16_t sel_club_calls;
    uint16_t sel_content_bind;
    uint16_t sel_pad;
    uint8_t has_pending_media_stage;
    uint8_t media_pad[7];
    work_media_stage_wanted pending_media_stage;
    work_club_image_ref pending_media_images[WORK_CONTENT_IMAGES_MAX];
    desk_app_observe_fn observer;
    void *observer_context;
    char creds_why[4096];
} desk_app;

extern const ev_application desk_application;
extern const desk_app_bridge_row desk_app_bridge_table[DESK_APP_BRIDGE_COUNT];
extern const uint16_t desk_app_key_map[GUEST_KEY_MAX + 1u];

bool desk_app_secret_name_ok(core_str_t name);
bool desk_app_scale_coord(uint32_t pos, uint32_t dim, uint16_t *out_scaled);
bool desk_app_map_key(uint16_t desk_key, uint16_t *out_driver_key);
int64_t desk_app_wall_us(const desk_app *app);
uint32_t desk_app_blob_desk_key(desk_app *app, const desk_app_mon_req *req, uint16_t *out_key, uint8_t *out_pressed);
void desk_app_fail_head(desk_app *app, uint32_t error_code);
bool desk_app_word_holds(desk_app *app);
uint32_t desk_app_word_waiting(const desk_app *app);
bool desk_app_word_answer(desk_app *app, uint32_t number, bool shown);
bool desk_app_is_external_input(uint16_t kind);
bool desk_app_translate_bridge(uint16_t outlet_kind, const unsigned char *payload, uint32_t len,
                               desk_app_queued *out_entry);

desk_app_rc desk_app_start(desk_app *app, desk_app_memory *memory, const desk_app_config *config);
void desk_app_stop(desk_app *app);
desk_app_rc desk_app_turn(desk_app *app);
desk_app_rc desk_app_push_input(desk_app *app, uint16_t kind, const void *payload, uint32_t len);
void desk_app_set_observer(desk_app *app, desk_app_observe_fn observer, void *context);
size_t desk_app_secret_names(const desk_app *app, core_str_t *out_names, size_t capacity);
bool desk_app_pending_verify(const desk_app *app, desk_app_verifier_wait *out_wait);
bool desk_app_pending_preview(const desk_app *app, desk_app_verifier_wait *out_wait);
bool desk_app_pending_landmark(const desk_app *app, guest_console_landmark_wanted *out_wanted);
const desk_app_counts *desk_app_get_counts(const desk_app *app);
const void *desk_app_selector_state(const desk_app *app, uint16_t selector, uint32_t *out_bytes);
typedef struct desk_app_replay_mem {
    evreplay engine;
    rawfile_guard guard;
    _Alignas(8) unsigned char bytes[DESK_APP_REPLAY_MEMORY_BYTES];
    _Alignas(16) unsigned char scratch[DESK_APP_SCRATCH_BYTES];
    _Alignas(8) evplan_kind kinds[DESK_APP_PLAN_KINDS];
    _Alignas(8) evplan_ref refs[DESK_APP_PLAN_REFS];
    _Alignas(8) evplan_instance instances[DESK_APP_PLAN_INSTANCES];
    desk_system_binding sys_binding;
    const ev_system *bound_systems[1];
    ev_application bound_app;
} desk_app_replay_mem;

evreplay_rc desk_app_replay(ports_kfs_t data_files, core_str_t file_name, desk_app_replay_mem *replay_mem,
                            evreplay_report *report);

bool desk_app_deliver(void *context, const evhost_delivery *delivery);
void desk_app_queue_cancel_monitor(desk_app *app);
bool desk_app_host_locked(const desk_app *app);
uint8_t desk_app_number_key(const desk_app *app, uint16_t mon_key);
bool desk_app_half_typed(const desk_app *app);
bool desk_app_enqueue_host(desk_app *app, uint16_t kind, const void *payload, uint32_t len);
void desk_app_push_probe(desk_app *app);
void desk_app_keys_set(desk_app_keys *keys, uint16_t driver_key, bool down);
bool desk_app_keys_any(const desk_app_keys *keys);
uint16_t desk_app_keys_first(const desk_app_keys *keys);
bool desk_app_enqueue_mon(desk_app *app, const desk_app_mon_req *req);
void desk_app_flush_queues(desk_app *app);
void desk_app_flush_host_queue(desk_app *app);
void desk_app_step_drivers(desk_app *app, uint32_t away_ms, bool low_space);
void desk_app_step_clock(desk_app *app);
bool desk_app_handle_driver(desk_app *app, const evhost_delivery *delivery);
void desk_app_note_verifier(desk_app *app, uint16_t kind, const unsigned char *payload, uint32_t len);
void desk_app_clear_verifier(desk_app *app, uint16_t kind, const void *payload, uint32_t len);
bool desk_app_init_drivers(desk_app *app);
uint16_t desk_app_kind_of(const ev_entry *entry);
https_kinds desk_app_https_row(void);
uint16_t desk_app_fill_bindings(const desk_app *app, drv_binding *bindings);
bool desk_media_clear(desk_app *app);
void desk_media_note_stage_wanted(desk_app *app, const unsigned char *payload, uint32_t len);
void desk_media_run_pending_stage(desk_app *app);
bool desk_content_decode(desk_app *app, const desk_content_query *query,
                         const unsigned char **out_ptr, uint32_t *out_bytes);
bool desk_content_decode_image(desk_app *app, uint8_t slot_idx, const work_club_image_ref *ref);
bool desk_app_resolve_blob_source(desk_app *app, const desk_app_mon_req *req,
                                  const unsigned char **out_ptr, uint32_t *out_bytes);

#endif
