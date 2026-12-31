#ifndef APPS_DESK_ROOT_TESTS_DESK_ROOT_KIT_H
#define APPS_DESK_ROOT_TESTS_DESK_ROOT_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/desk/root/desk_root.h"
#include "lib/sim/qmpsim/qmpsim.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simforeign/simforeign.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"
#include "systems/desk/guest/console_lock/console_lock.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"
#include "systems/desk/guest/input/input.h"
#include "systems/desk/guest/screen/screen.h"
#include "systems/desk/work/club_calls/club_calls.h"
#include "systems/desk/work/evidence/evidence.h"
#include "systems/desk/work/run/run.h"
#include "systems/desk/work/site_rest/site_rest.h"
#include "systems/desk/work/verify/verify.h"

enum {
    DESK_KIT_DATA_BYTES = 41943040,
    DESK_KIT_BLOB_BYTES = 4194304,
    DESK_KIT_SHOTS_BYTES = 2097152,
    DESK_KIT_CREDS_BYTES = 65536,
    DESK_KIT_SETTINGS_BYTES = 131072,
    DESK_KIT_STATUS_BYTES = 65536,
    DESK_KIT_SPOOL_BYTES = 65536,
    DESK_KIT_MEDIA_BYTES = 524288,
    DESK_KIT_GUEST_BYTES = 65536,
    DESK_KIT_STAT_MAX = 24,
    DESK_KIT_SLACK = 65536,
    DESK_KIT_QMP_LOG_CAP = 32768,
    DESK_KIT_CLUB_REQS_MAX = 16,
    DESK_KIT_CLUB_BODY_MAX = 4096,
    DESK_KIT_CLUB_AUTH_MAX = 256,
    DESK_KIT_QMP_STEPS_MAX = 8,
    DESK_KIT_QMP_SITES_MAX = 1024,
    DESK_KIT_START_TURNS = 40,
    DESK_KIT_FIRST_JOB_COMMAND = 8,
    DESK_KIT_SITE_ID = 1,
    DESK_KIT_HASH_SEED = 17,
    DESK_KIT_LOCK_UID = 1001,
    DESK_KIT_HEADER_NAME_MAX = 40,
    DESK_KIT_HEADER_VALUE_MAX = 128
};

typedef struct desk_kit_club_reply {
    https_outcome outcome;
    uint16_t status;
    uint8_t exchanged;
    uint8_t reserved;
    const char *body;
} desk_kit_club_reply;

typedef struct desk_kit_club_req {
    uint32_t body_len;
    uint32_t auth_len;
    uint16_t active_site_id;
    uint8_t run_active;
    uint8_t header_count;
    uint8_t req_pad[3];
    char body[DESK_KIT_CLUB_BODY_MAX];
    char auth[DESK_KIT_CLUB_AUTH_MAX];
    char header_names[4][DESK_KIT_HEADER_NAME_MAX + 1];
    char header_values[4][DESK_KIT_HEADER_VALUE_MAX + 1];
} desk_kit_club_req;

typedef struct desk_kit_stat_entry {
    uint8_t used;
    uint8_t pad[3];
    desk_ctl_stat_rc result;
    desk_ctl_stat_info info;
    char path[128];
} desk_kit_stat_entry;

typedef struct desk_root_kit {
    desk_app app;
    desk_app_memory memory;
    desk_app_replay_mem replay_mem;
    desk_ctl_state ctl;
    desk_root_world world;
    desk_root_settings settings;
    simfs_t data_fs;
    simfs_t blob_fs;
    simfs_t shots_fs;
    simforeign shots_folder;
    simfs_t creds_fs;
    simfs_t settings_fs;
    simfs_t status_fs;
    simfs_t spool_fs;
    simfs_t media_fs;
    simfs_t guest_fs;
    desk_kit_stat_entry stat_rows[DESK_KIT_STAT_MAX];
    uint32_t open_place_mask;
    uint32_t only_place;
    uint32_t stat_default_uid;
    uint32_t stat_default_mode;
    simclock_t clock;
    simrng_t rng;
    qmpsim qmp;
    qmpsim_step qmp_reply_step;
    char qmp_record[DESK_KIT_QMP_LOG_CAP];
    char qmp_line_buf[256];
    uint16_t qmp_input_sites[DESK_KIT_QMP_SITES_MAX];
    uint8_t keep_start_release;
    uint32_t qmp_input_site_count;
    uint32_t qmp_cmd_count;
    uint32_t qmp_cmds_before_close;
    uint32_t qmp_close_armed;
    uint32_t qmp_shot_seq;
    const unsigned char *shot_bytes;
    uint32_t shot_bytes_len;
    uint32_t qmp_after_greeting;
    uint32_t qmp_send_seen;
    uint32_t qmp_recv_seen;
    uint32_t qmp_refuse_ups;
    uint32_t qmp_refuse_tab;
    uint32_t lock_file_present;
    uint32_t lock_file_uid;
    uint32_t lock_probe_calls;
    consolelock_stat_rc lock_override;
    uint32_t club_reply_head;
    uint32_t club_reply_count;
    desk_kit_club_reply club_replies[DESK_KIT_CLUB_REQS_MAX];
    uint32_t club_reply_lens[DESK_KIT_CLUB_REQS_MAX];
    uint32_t club_req_count;
    desk_kit_club_req club_reqs[DESK_KIT_CLUB_REQS_MAX];
    uint32_t host_lock_held;
    uint32_t auto_answer_verifier;
    uint32_t auto_answer_preview;
    uint32_t auto_preview_no;
    uint32_t word_silent;
    uint32_t word_no;
    uint32_t auto_answer_readback;
    uint32_t auto_answer_landmark;
    uint32_t auto_rb_live;
    uint32_t verifier_calls;
    uint32_t open_place_calls;
    uint32_t pad;
    _Alignas(16) unsigned char data_mem[DESK_KIT_DATA_BYTES + DESK_KIT_SLACK];
    _Alignas(16) unsigned char blob_mem[DESK_KIT_BLOB_BYTES + DESK_KIT_SLACK];
    _Alignas(16) unsigned char shots_mem[DESK_KIT_SHOTS_BYTES + DESK_KIT_SLACK];
    _Alignas(16) unsigned char creds_mem[DESK_KIT_CREDS_BYTES + DESK_KIT_SLACK];
    _Alignas(16) unsigned char settings_mem[DESK_KIT_SETTINGS_BYTES + DESK_KIT_SLACK];
    _Alignas(16) unsigned char status_mem[DESK_KIT_STATUS_BYTES + DESK_KIT_SLACK];
    _Alignas(16) unsigned char spool_mem[DESK_KIT_SPOOL_BYTES + DESK_KIT_SLACK];
    _Alignas(16) unsigned char media_mem[DESK_KIT_MEDIA_BYTES + DESK_KIT_SLACK];
    _Alignas(16) unsigned char guest_mem[DESK_KIT_GUEST_BYTES + DESK_KIT_SLACK];
    _Alignas(8) unsigned char pack_buf[8192];
    _Alignas(8) unsigned char scan_buf[DESK_KIT_DATA_BYTES];
    char rb_url[WORK_READBACK_URL_MAX];
    uint16_t rb_url_len;
    uint16_t rb_sent;
    uint32_t rb_pad;
} desk_root_kit;

void desk_kit_reset(desk_root_kit *kit, int64_t wall_utc_sec);
__attribute__((warn_unused_result)) bool desk_kit_write_creds(desk_root_kit *kit, const char *text);
__attribute__((warn_unused_result)) bool desk_kit_start(desk_root_kit *kit);
void desk_kit_stop(desk_root_kit *kit);
__attribute__((warn_unused_result)) bool desk_kit_restart(desk_root_kit *kit);
void desk_kit_bring_qmp_up(desk_root_kit *kit);
__attribute__((warn_unused_result)) bool desk_kit_finish_start(desk_root_kit *kit);
__attribute__((warn_unused_result)) uint32_t desk_kit_count_target_moves(const desk_root_kit *kit);
void desk_kit_queue_club(desk_root_kit *kit, const desk_kit_club_reply *reply);
void desk_kit_queue_club_bytes(desk_root_kit *kit, const desk_kit_club_reply *reply, uint32_t body_len);
__attribute__((warn_unused_result)) bool desk_kit_load_custom_playbook(desk_root_kit *kit, const work_step *steps, uint16_t count, uint16_t gate_step);
__attribute__((warn_unused_result)) bool desk_kit_load_playbook_and_rb(desk_root_kit *kit);
__attribute__((warn_unused_result)) bool desk_kit_configure_desk(desk_root_kit *kit);
void desk_kit_answer_pending(desk_root_kit *kit);
__attribute__((warn_unused_result)) bool desk_kit_run_turns(desk_root_kit *kit, uint32_t turns, uint64_t step_ms);
void desk_kit_show_one_colour(desk_root_kit *kit);
void desk_kit_fill_bytes(uint8_t *dst, uint32_t count, uint8_t seed);
__attribute__((warn_unused_result)) bool desk_kit_has_bytes(const void *hay, size_t hay_len, const char *needle);
__attribute__((warn_unused_result)) bool desk_kit_has_raw(const void *hay, size_t hay_len, const void *needle, size_t nlen);
__attribute__((warn_unused_result)) bool desk_kit_scan_events_for(desk_root_kit *kit, const char *needle);
__attribute__((warn_unused_result)) bool desk_kit_scan_events_raw(desk_root_kit *kit, const void *needle, size_t nlen);
__attribute__((warn_unused_result)) bool desk_kit_req_has(const desk_root_kit *kit, uint32_t idx, const char *needle);
__attribute__((warn_unused_result)) bool desk_kit_req_has_mcp_headers(const desk_root_kit *kit, uint32_t idx);
__attribute__((warn_unused_result)) uint32_t desk_kit_count_qmp_substr(const desk_root_kit *kit, const char *needle);
__attribute__((warn_unused_result)) uint32_t desk_kit_count_blobs(desk_root_kit *kit);
__attribute__((warn_unused_result)) uint32_t desk_kit_count_media(desk_root_kit *kit);
__attribute__((warn_unused_result)) bool desk_kit_has_media_file(desk_root_kit *kit, const char *name, const void *expected, size_t len);
__attribute__((warn_unused_result)) bool desk_kit_replay_matches_live(desk_root_kit *kit);
__attribute__((warn_unused_result)) uint32_t desk_kit_u32_of(size_t value, size_t limit);
__attribute__((warn_unused_result)) uint16_t desk_kit_u16_of(size_t value);
__attribute__((warn_unused_result)) uint8_t desk_kit_u8_of(uint32_t value);
__attribute__((warn_unused_result)) bool desk_kit_open_place(void *context, uint8_t place, core_str_t path, ports_kfs_t *out_files);
void desk_kit_close_places(void *context);
__attribute__((warn_unused_result)) bool desk_kit_stopping(void *context);
extern const qmp_port_ops desk_kit_qmp_ops;
__attribute__((warn_unused_result)) https_outcome desk_kit_https_exchange(void *context, const https_exchange *call, https_reply *reply);

#endif
