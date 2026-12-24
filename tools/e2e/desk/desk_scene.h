#ifndef TOOLS_E2E_DESK_DESK_SCENE_H
#define TOOLS_E2E_DESK_DESK_SCENE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/desk/root/desk_root.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/playbook/playbook.h"
#include "lib/sim/qmpsim/qmpsim.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simforeign/simforeign.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"
#include "systems/desk/guest/catalog/guest_catalog.h"
#include "systems/desk/guest/screen/screen.h"
#include "systems/desk/work/catalog/work_catalog.h"
#include "systems/desk/work/club_calls/club_calls.h"
#include "systems/desk/work/run/run.h"
#include "systems/desk/work/site_rest/site_rest.h"
#include "systems/desk/work/verify/verify.h"

enum {
    DESK_SCENE_DATA_BYTES = 41943040,
    DESK_SCENE_SCAN_BYTES = 4194304,
    DESK_SCENE_BLOB_BYTES = 1048576,
    DESK_SCENE_SHOTS_BYTES = 262144,
    DESK_SCENE_CREDS_BYTES = 8192,
    DESK_SCENE_SETTINGS_BYTES = 65536,
    DESK_SCENE_STATUS_BYTES = 16384,
    DESK_SCENE_SPOOL_BYTES = 8192,
    DESK_SCENE_MEDIA_BYTES = 65536,
    DESK_SCENE_SLACK = 65536,
    DESK_SCENE_STAT_MAX = 4,
    DESK_SCENE_CLUB_REQS_MAX = 16,
    DESK_SCENE_CLUB_BODY_MAX = 2048,
    DESK_SCENE_CLUB_AUTH_MAX = 256,
    DESK_SCENE_HEADER_NAME_MAX = 40,
    DESK_SCENE_HEADER_VALUE_MAX = 128,
    DESK_SCENE_CLUB_OUT_MAX = 2048,
    DESK_SCENE_QMP_CAP = 65536,
    DESK_SCENE_IMAGE_BYTES = 128,
    DESK_SCENE_DIGEST_MAX = 64,
    DESK_SCENE_DIGEST_PATH_BYTES = 192,
    DESK_SCENE_LISTING_BYTES = 12288,
    DESK_SCENE_MAX_TURNS = 4000,
    DESK_SCENE_SETTLE_TURNS = 96,
    DESK_SCENE_SITE_ID = 1,
    DESK_SCENE_LOCK_UID = 1001,
    DESK_SCENE_START_UPS = 1,
    DESK_SCENE_START_INPUTS = 6,
    DESK_SCENE_SEED_FIRST = 42,
    DESK_SCENE_SEED_SECOND = 99,
    DESK_SCENE_LEASE_SEQ = 21,
    DESK_SCENE_LEASE_END_UTC = 1800100000,
    DESK_SCENE_STEP_MS = 100,
    DESK_SCENE_REASON_BYTES = 64,
    DESK_SCENE_FRAMECHECK_MAX = 64,
    DESK_SCENE_MOVE_MAX = 8,
    DESK_SCENE_LOCATE_REPLY_MAX = 8,
    DESK_SCENE_LOCATE_ASK_MAX = 4,
    DESK_SCENE_NO_STEP = 65535
};

enum {
    DESK_SCENE_SCREEN_NONE = 0,
    DESK_SCENE_SCREEN_SIGNED_IN_HOME = 1,
    DESK_SCENE_SCREEN_TITLE_FOCUSED = 2,
    DESK_SCENE_SCREEN_TITLE_FILLED = 3,
    DESK_SCENE_SCREEN_DATE_FOCUSED = 4,
    DESK_SCENE_SCREEN_DATE_FILLED = 5,
    DESK_SCENE_SCREEN_BODY_FOCUSED = 6,
    DESK_SCENE_SCREEN_BODY_FILLED = 7,
    DESK_SCENE_SCREEN_PREVIEW_SHOWN = 8,
    DESK_SCENE_SCREEN_POST_PUBLISHED = 9,
    DESK_SCENE_SCREEN_SIGN_IN_PAGE = 10,
    DESK_SCENE_SCREEN_UNEXPECTED_POPUP = 11,
    DESK_SCENE_SCREEN_COUNT = 12
};

enum {
    DESK_SCENE_CASE_SUCCESS = 0,
    DESK_SCENE_CASE_UNEXPECTED_SCREEN = 1,
    DESK_SCENE_CASE_LANDMARK_FAILED = 2,
    DESK_SCENE_CASE_KILL_AFTER_SUBMIT = 3,
    DESK_SCENE_CASE_PREPARE_ONLY = 4,
    DESK_SCENE_CASE_NO_DEFAULT_QUESTION = 5,
    DESK_SCENE_CASE_VERIFIER_REFUSED = 6,
    DESK_SCENE_CASE_CONSOLE_THEN_LANDMARK = 7,
    DESK_SCENE_CASE_CONSOLE_THEN_LANDMARK_NO = 8,
    DESK_SCENE_CASE_LOCAL_HASH_MATCH = 9,
    DESK_SCENE_CASE_LOCAL_CROP_PASS = 10,
    DESK_SCENE_CASE_LOCAL_CROP_MODEL = 11,
    DESK_SCENE_CASE_LOCAL_CROP_MISSING = 12,
    DESK_SCENE_CASE_LOCAL_CONTROL_CROP_MATCH = 13,
    DESK_SCENE_CASE_LOCAL_CONTROL_CROP_LOCATE = 14,
    DESK_SCENE_CASE_LOCAL_CONTROL_CROP_NONE = 15,
    DESK_SCENE_CASE_LOCAL_CONTROL_MODEL_NO = 16,
    DESK_SCENE_CASE_COUNT = 17
};

typedef struct desk_scene_club_req {
    uint32_t body_len;
    uint32_t auth_len;
    uint8_t header_count;
    uint8_t header_pad[3];
    char body[DESK_SCENE_CLUB_BODY_MAX];
    char auth[DESK_SCENE_CLUB_AUTH_MAX];
    char header_names[4][DESK_SCENE_HEADER_NAME_MAX + 1];
    char header_values[4][DESK_SCENE_HEADER_VALUE_MAX + 1];
} desk_scene_club_req;

typedef struct desk_scene_stat_entry {
    uint8_t used;
    uint8_t pad[3];
    desk_ctl_stat_rc result;
    desk_ctl_stat_info info;
    char path[128];
} desk_scene_stat_entry;

typedef struct desk_scene_digest_entry {
    char path[DESK_SCENE_DIGEST_PATH_BYTES];
    char hex[65];
} desk_scene_digest_entry;

typedef struct desk_scene_preview_field {
    uint8_t field_code;
    uint8_t field_hash[WORK_HASH_BYTES];
} desk_scene_preview_field;

typedef struct desk_scene_move {
    uint32_t pos_x;
    uint32_t pos_y;
} desk_scene_move;

typedef struct desk_scene_locate_reply {
    uint8_t answer_code;
    uint8_t question_kind;
    uint16_t step_index;
    uint16_t point_x;
    uint16_t point_y;
    uint16_t reserved;
} desk_scene_locate_reply;

typedef struct desk_scene {
    desk_app app;
    desk_app_memory memory;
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
    desk_scene_stat_entry stat_rows[DESK_SCENE_STAT_MAX];
    simclock_t clock;
    simrng_t rng;
    qmpsim qmp;
    qmpsim_step qmp_reply_step;
    char qmp_record[DESK_SCENE_QMP_CAP];
    char qmp_line_buf[256];
    char settings_text[2048];
    char playbook_text[PLAYBOOK_FILE_MAX + 1];
    playbook_t parsed_book;
    uint8_t playbook_hash[WORK_HASH_BYTES];
    char playbook_hash_hex[65];
    char field_object[256];
    uint32_t field_object_len;
    char field_hash_hex[65];
    unsigned char screen_images[DESK_SCENE_SCREEN_COUNT][DESK_SCENE_IMAGE_BYTES];
    const void *screen_data[DESK_SCENE_SCREEN_COUNT];
    uint32_t screen_data_len[DESK_SCENE_SCREEN_COUNT];
    uint8_t screen_hashes[DESK_SCENE_SCREEN_COUNT][WORK_HASH_BYTES];
    uint8_t step_screens[WORK_STEPS_MAX];
    desk_scene_preview_field preview_fields[4];
    uint16_t preview_field_count;
    uint16_t step_count;
    uint16_t override_step;
    uint8_t override_screen;
    uint8_t readback_screen;
    uint8_t job_flags;
    uint8_t preview_pushed;
    uint8_t preview_refused;
    uint8_t landmark_answer;
    uint8_t landmark_screen;
    uint8_t strict_step_question;
    uint8_t claim_served;
    uint8_t claim_limit;
    uint8_t local_fixture;
    uint8_t lock_file_present;
    uint8_t restarted;
    uint8_t host_lock_held;
    uint8_t locate_frame;
    uint8_t locate_answer;
    uint16_t locate_point_x;
    uint16_t locate_point_y;
    uint32_t preview_run_id;
    uint32_t landmark_replies;
    uint32_t locate_ask_count;
    char locate_ask_labels[DESK_SCENE_LOCATE_ASK_MAX][WORK_CONTROL_LABEL_BYTES + 1];
    desk_scene_club_req club_reqs[DESK_SCENE_CLUB_REQS_MAX];
    uint32_t club_req_count;
    char claim_inner[1024];
    char club_inner[512];
    char club_out[DESK_SCENE_CLUB_OUT_MAX];
    char report_result[16];
    char report_reason[DESK_SCENE_REASON_BYTES];
    char report_url[WORK_READBACK_URL_MAX + 1];
    uint8_t report_submitted;
    uint8_t report_stop_reason;
    uint32_t report_requests;
    uint32_t step_answers;
    uint32_t preview_answers;
    uint32_t readback_answers;
    uint32_t claim_requests;
    uint32_t blob_requests;
    uint32_t renew_requests;
    uint8_t pack_buf[2048];
    ports_kfs_dirent_t list_entries[32];
    desk_scene_digest_entry digest_entries[DESK_SCENE_DIGEST_MAX];
    uint32_t digest_count;
    _Alignas(16) unsigned char data_mem[DESK_SCENE_DATA_BYTES + DESK_SCENE_SLACK];
    _Alignas(16) unsigned char blob_mem[DESK_SCENE_BLOB_BYTES + DESK_SCENE_SLACK];
    _Alignas(16) unsigned char shots_mem[DESK_SCENE_SHOTS_BYTES + DESK_SCENE_SLACK];
    _Alignas(16) unsigned char creds_mem[DESK_SCENE_CREDS_BYTES + DESK_SCENE_SLACK];
    _Alignas(16) unsigned char settings_mem[DESK_SCENE_SETTINGS_BYTES + DESK_SCENE_SLACK];
    _Alignas(16) unsigned char status_mem[DESK_SCENE_STATUS_BYTES + DESK_SCENE_SLACK];
    _Alignas(16) unsigned char spool_mem[DESK_SCENE_SPOOL_BYTES + DESK_SCENE_SLACK];
    _Alignas(16) unsigned char media_mem[DESK_SCENE_MEDIA_BYTES + DESK_SCENE_SLACK];
    _Alignas(16) unsigned char scan_buf[DESK_SCENE_SCAN_BYTES];
} desk_scene;

typedef struct desk_scene_site_snapshot {
    uint8_t stopped;
    uint8_t stop_reason;
    uint16_t pad;
    uint32_t rest_length_s;
    uint32_t warnings_7d;
} desk_scene_site_snapshot;

bool desk_scene_run(desk_scene *scene, uint32_t seed, uint32_t case_id);
bool desk_scene_listing(desk_scene *scene, uint32_t seed, uint32_t case_id, core_buf_t *out);
bool desk_scene_outcome_text(desk_scene *scene, core_buf_t *out);
bool desk_scene_key_run(const desk_scene *scene, uint32_t run_index, core_buf_t *out);
uint32_t desk_scene_qmp_count(const desk_scene *scene, const char *needle);
uint32_t desk_scene_qmp_length(const desk_scene *scene);
core_str_t desk_scene_qmp_text(const desk_scene *scene);
uint32_t desk_scene_club_request_count(const desk_scene *scene);
uint32_t desk_scene_club_contains_count(const desk_scene *scene, const char *needle);
bool desk_scene_club_request_has(const desk_scene *scene, uint32_t index, const char *needle);
bool desk_scene_club_request_has_mcp_headers(const desk_scene *scene, uint32_t index);
bool desk_scene_events_has(desk_scene *scene, const char *needle);
uint32_t desk_scene_report_count(const desk_scene *scene);
const char *desk_scene_report_result(const desk_scene *scene);
const char *desk_scene_report_reason(const desk_scene *scene);
const char *desk_scene_report_url(const desk_scene *scene);
uint8_t desk_scene_report_submitted(const desk_scene *scene);
uint8_t desk_scene_report_stop_reason(const desk_scene *scene);
uint8_t desk_scene_run_result(const desk_scene *scene);
uint8_t desk_scene_run_stop_reason(const desk_scene *scene);
uint8_t desk_scene_run_next_action(const desk_scene *scene);
uint32_t desk_scene_run_steps_taken(const desk_scene *scene);
bool desk_scene_preview_matched(const desk_scene *scene);
bool desk_scene_gate_opened(const desk_scene *scene);
bool desk_scene_site_state(desk_scene *scene, desk_scene_site_snapshot *out);
bool desk_scene_advance(desk_scene *scene, uint32_t turns);
uint8_t desk_scene_console_reason(const desk_scene *scene);
uint32_t desk_scene_landmark_replies(const desk_scene *scene);
uint32_t desk_scene_step_answers(const desk_scene *scene);
uint32_t desk_scene_preview_answers(const desk_scene *scene);
uint32_t desk_scene_readback_answers(const desk_scene *scene);
bool desk_scene_framecheck_outcomes(desk_scene *scene, uint8_t *outcomes, uint32_t capacity,
                                     uint32_t *out_count);
bool desk_scene_moves(desk_scene *scene, desk_scene_move *moves, uint32_t capacity, uint32_t *out_count);
bool desk_scene_locate_replies(desk_scene *scene, desk_scene_locate_reply *replies, uint32_t capacity,
                               uint32_t *out_count);
uint32_t desk_scene_locate_asks(const desk_scene *scene);
const char *desk_scene_locate_ask_label(const desk_scene *scene, uint32_t index);
bool desk_scene_status_text(desk_scene *scene, core_buf_t *out);

#endif
