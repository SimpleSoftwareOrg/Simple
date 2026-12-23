#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "apps/desk/root/desk_test_site.h"
#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/desk/work/verify_client/verify_client.h"
enum {
    DESK_CCT_CROP_BYTES = 12,
    DESK_CCT_SHOT_BYTES = 3072,
    DESK_CCT_SHOT_TAIL = 3050,
    DESK_CCT_EVENT_LIMIT = 16,
    DESK_CCT_REBUILD_GROUP_BYTES = 262144,
    DESK_CCT_TURNS = 40,
    DESK_CCT_MOVE_X = 51,
    DESK_CCT_MOVE_Y = 82
};
typedef struct desk_cct_scan {
    uint16_t kinds[DESK_CCT_EVENT_LIMIT];
    uint32_t count;
    uint32_t overflow;
    uint32_t locate_asked;
    work_control_checks_loaded control_header;
    work_control_check control_record;
    uint32_t control_count;
} desk_cct_scan;
typedef struct desk_cct_rebuild {
    rawfile *dest;
    unsigned char *group;
    uint32_t group_cap;
    uint64_t removed[EV_MAX_SYSTEMS];
} desk_cct_rebuild;
static desk_root_kit desk_cct_kit;
static char desk_cct_playbook[PLAYBOOK_FILE_MAX];
static char desk_cct_settings[2048];
static uint8_t desk_cct_blob_bytes[DESK_CCT_CROP_BYTES];
static uint8_t desk_cct_blob_hash[WORK_HASH_BYTES];
static uint8_t desk_cct_playbook_hash[WORK_HASH_BYTES];
static _Alignas(8) unsigned char desk_cct_rebuild_group[DESK_CCT_REBUILD_GROUP_BYTES +
                                                       RAWFILE_COMMIT_BYTES];
static rawfile desk_cct_rebuild_dest_file;
static rawfile desk_cct_rebuild_old_file;
static rawfile_guard desk_cct_rebuild_dest_guard;
static rawfile_guard desk_cct_rebuild_old_guard;
static rawfile_opened desk_cct_rebuild_dest_opened;
static rawfile_opened desk_cct_rebuild_old_opened;
static rawfile_open_args desk_cct_rebuild_dest_args;
static rawfile_open_args desk_cct_rebuild_old_args;
static desk_cct_rebuild desk_cct_rebuild_state;
static const unsigned char desk_cct_shot_png[DESK_CCT_SHOT_BYTES] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
    0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x03, 0x20,
    0x08, 0x02, 0x00, 0x00, 0x00, 0xf3, 0xfa, 0x58, 0xac, 0x00, 0x00, 0x0b,
    0xc7, 0x49, 0x44, 0x41, 0x54, 0x78, 0xda, 0xed, 0xd7, 0x31, 0x11, 0x00,
    0x00, 0x08, 0x03, 0x31, 0x34, 0xa0, 0x05, 0x2d, 0xf8, 0x97, 0x02, 0x12,
    0xd8, 0x49, 0xee, 0x15, 0x74, 0x6b, 0x04, 0x00, 0x00, 0x00, 0x3c, 0x91,
    0xd5, 0x9b, 0x1d, 0x00, 0x00, 0x00, 0x70, 0x80, 0x01,
    [DESK_CCT_SHOT_TAIL] =
    0x8e, 0x06, 0x46, 0xc8, 0x02, 0x71, 0xa0, 0xcf, 0xf2, 0xbe, 0x00, 0x00,
    0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
};
static void desk_cct_init_paths(void) {
    desk_kit_reset(&desk_cct_kit, 1800000000);
    desk_cct_kit.settings.settings_full = core_str_from_cstr("/etc/desk/desk.cfg");
    desk_cct_kit.settings.settings_dir = core_str_from_cstr("/etc/desk");
    desk_cct_kit.settings.settings_file = core_str_from_cstr("desk.cfg");
    desk_cct_kit.settings.status_dir = core_str_from_cstr("/run/desk");
    desk_cct_kit.settings.status_file = core_str_from_cstr("desk.status");
    desk_cct_kit.settings.owner_uid = DESK_KIT_LOCK_UID;
    desk_cct_kit.settings.has_owner_uid = 1u;
}
static bool desk_cct_put_file(simfs_t *sim, const char *name, const void *bytes, size_t len) {
    ports_kfs_t port = simfs_port(sim);
    return port.ops->replace(port.ctx, core_str_from_cstr(name), bytes, len, 0600u) == PORTS_KFS_OK;
}
static void desk_cct_set_stat(const char *path, uint32_t uid, uint32_t mode) {
    for (uint32_t index = 0u; index < DESK_KIT_STAT_MAX; index++) {
        desk_kit_stat_entry *slot = &desk_cct_kit.stat_rows[index];
        if (slot->used != 0u) continue;
        slot->used = 1u;
        slot->result = DESK_CTL_STAT_REGULAR;
        slot->info.owner_uid = uid;
        slot->info.mode = mode;
        slot->info.mtime_sec++;
        memset(slot->path, 0, sizeof slot->path);
        memcpy(slot->path, path, strlen(path));
        return;
    }
}
static void desk_cct_put_hex(core_buf_t *out, const uint8_t *hash) {
    char hex[65];
    desk_ctl_hex_lower(hash, WORK_HASH_BYTES, hex);
    hex[64] = '\0';
    core_buf_put_str(out, (core_str_t){hex, 64u});
}
static void desk_cct_put_playbook_tail(core_buf_t *out) {
    core_buf_put_str(out, core_str_from_cstr(
        "check check_after model 0,0,1280,800 screen_matches\n"
        "step 1 move locate_btn check_home 13000\n"
        "step 2 wait check_after check_after 13000\n"
        "step 3 move submit_btn check_after 13000\n"
        "step 4 click submit_btn check_after 13000\n"
        "preview 0,0,1280,800 preview_matches title\n"
        "gate 4 submit_btn submit_ready\n"
        "readback check_after readback_outcome 1000\n"));
}
static bool desk_cct_build_playbook(bool with_screen_crop) {
    core_buf_t out;
    if (!core_buf_init(&out, desk_cct_playbook, sizeof desk_cct_playbook)) return false;
    core_buf_put_str(&out, core_str_from_cstr(
        "playbook ctl_crop 1 1280 800\n"
        "host ctl.test.example\n"
        "precond session_alive\n"
        "precond console_unlocked\n"
        "landmark check_home\n"
        "control locate_btn 1,1,2,2 "));
    desk_cct_put_hex(&out, desk_cct_blob_hash);
    core_buf_put_str(&out, core_str_from_cstr(
        ":5:5 locate_control Locate\n"
        "control submit_btn 3,3,1,1 none none Publish\n"
        "screen check_home\n"
        "check check_home model 0,0,1280,800 session_alive\n"
        "screen check_after\n"));
    if (with_screen_crop) {
        core_buf_put_str(&out, core_str_from_cstr("check check_after crop 1,1,2,2 "));
        desk_cct_put_hex(&out, desk_cct_blob_hash);
        core_buf_put_str(&out, core_str_from_cstr(" 5 5\n"));
    }
    desk_cct_put_playbook_tail(&out);
    return !core_buf_overflow(&out);
}
static bool desk_cct_write_settings(const uint8_t playbook_hash[WORK_HASH_BYTES]) {
    core_buf_t out;
    if (!core_buf_init(&out, desk_cct_settings, sizeof desk_cct_settings)) return false;
    core_buf_put_str(&out, core_str_from_cstr("site 1 site_alpha\nsite_rest 3600 0 0\n"));
    core_buf_put_str(&out, core_str_from_cstr(
        "console_settings 10 0\nconsole_landmark 1 "));
    desk_cct_put_hex(&out, playbook_hash);
    core_buf_put_str(&out, core_str_from_cstr(
        " 1\ninput_caps 64 5 2\ninput_frame 1280 800\ninput_seed 42\n"
        "screen_size 1280 800\nverify_timeout 3\nplaybook ctl.pb "));
    desk_cct_put_hex(&out, playbook_hash);
    core_buf_put_char(&out, '\n');
    if (core_buf_overflow(&out)) return false;
    return desk_cct_put_file(&desk_cct_kit.settings_fs, "desk.cfg",
                             desk_cct_settings, core_buf_len(&out));
}
static bool desk_cct_write_blob(void) {
    char name[65];
    if (!sha256_of(desk_cct_blob_bytes, sizeof desk_cct_blob_bytes, desk_cct_blob_hash)) return false;
    desk_ctl_hex_lower(desk_cct_blob_hash, WORK_HASH_BYTES, name);
    name[64] = '\0';
    return desk_cct_put_file(&desk_cct_kit.blob_fs, name,
                             desk_cct_blob_bytes, sizeof desk_cct_blob_bytes);
}
static bool desk_cct_prepare(bool with_screen_crop, bool with_blob) {
    size_t length;
    desk_cct_init_paths();
    for (uint32_t index = 0u; index < DESK_CCT_CROP_BYTES; index += 3u) {
        desk_cct_blob_bytes[index] = 0x12u;
        desk_cct_blob_bytes[index + 1u] = 0x34u;
        desk_cct_blob_bytes[index + 2u] = 0x56u;
    }
    if (!sha256_of(desk_cct_blob_bytes, sizeof desk_cct_blob_bytes, desk_cct_blob_hash)) return false;
    if (with_blob && !desk_cct_write_blob()) return false;
    if (!desk_cct_build_playbook(with_screen_crop)) return false;
    length = strlen(desk_cct_playbook);
    if (!sha256_of(desk_cct_playbook, length, desk_cct_playbook_hash)) return false;
    if (!desk_cct_put_file(&desk_cct_kit.settings_fs, "ctl.pb", desk_cct_playbook, length)) return false;
    if (!desk_cct_write_settings(desk_cct_playbook_hash)) return false;
    desk_cct_set_stat("/etc/desk/ctl.pb", DESK_KIT_LOCK_UID, 0600u);
    desk_cct_set_stat("/etc/desk/desk.cfg", DESK_KIT_LOCK_UID, 0600u);
    return true;
}
static bool desk_cct_open(void) {
    return desk_kit_start(&desk_cct_kit) &&
           desk_root_open_ctl(&desk_cct_kit.world, &desk_cct_kit.app,
                              &desk_cct_kit.ctl, &desk_cct_kit.settings) == DESK_APP_OK;
}
static bool desk_cct_turns(uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        desk_app_rc status;
        simclock_advance(&desk_cct_kit.clock, 1000u);
        desk_kit_answer_pending(&desk_cct_kit);
        status = desk_root_turn_ctl(&desk_cct_kit.app, &desk_cct_kit.ctl);
        if (status != DESK_APP_OK && status != DESK_APP_E_LOW_SPACE) return false;
    }
    return true;
}
static bool desk_cct_restart(void) {
    desk_kit_stop(&desk_cct_kit);
    memset(&desk_cct_kit.app, 0, sizeof desk_cct_kit.app);
    return desk_cct_open();
}
static bool desk_cct_tracked(uint16_t kind) {
    return kind == WORK_PLAYBOOK_LOADED || kind == WORK_PLAYBOOK_MODS_SET ||
           kind == WORK_SCREEN_CHECKS_LOADED || kind == WORK_CONTROL_CHECKS_LOADED ||
           kind == WORK_READBACK_LOADED || kind == WORK_VERIFY_ASKED;
}
static bool desk_cct_scan_visit(void *context, const rawfile_record *record) {
    desk_cct_scan *scan = context;
    if (record->type != RAWFILE_EVENT || !desk_cct_tracked(record->head.kind)) return true;
    if (record->head.kind == WORK_VERIFY_ASKED && record->head.len == sizeof(work_verify_asked)) {
        work_verify_asked asked;
        memcpy(&asked, record->payload, sizeof asked);
        if (asked.question_code == WORK_QID_LOCATE_CONTROL) scan->locate_asked++;
        return true;
    }
    if (scan->count >= DESK_CCT_EVENT_LIMIT) {
        scan->overflow = 1u;
        return true;
    }
    scan->kinds[scan->count] = record->head.kind;
    scan->count++;
    if (record->head.kind == WORK_CONTROL_CHECKS_LOADED) {
        scan->control_count++;
        if (record->head.len >= WORK_CONTROL_CHECKS_LOADED_BYTES) {
            memcpy(&scan->control_header, record->payload, sizeof scan->control_header);
            if (record->head.len >= WORK_CONTROL_CHECKS_LOADED_BYTES + WORK_CONTROL_CHECK_BYTES) {
                memcpy(&scan->control_record, record->payload + WORK_CONTROL_CHECKS_LOADED_BYTES,
                       sizeof scan->control_record);
            }
        }
    }
    return true;
}
static bool desk_cct_scan_events(desk_cct_scan *scan) {
    memset(scan, 0, sizeof *scan);
    return evhost_scan(&desk_cct_kit.app.host, desk_cct_scan_visit, scan) == EVHOST_OK;
}
static bool desk_cct_scan_eq(const desk_cct_scan *left, const desk_cct_scan *right) {
    if (left->count != right->count || left->overflow != right->overflow) return false;
    return memcmp(left->kinds, right->kinds, left->count * sizeof left->kinds[0]) == 0;
}
static bool desk_cct_control_state_is(const uint8_t want[WORK_HASH_BYTES]) {
    uint32_t bytes = 0u;
    uint16_t selector = evhost_selector(&desk_cct_kit.app.host, DESK_APP_SYSTEM, "work.verify_client");
    const verify_client_state *state = desk_app_selector_state(&desk_cct_kit.app, selector, &bytes);
    if (state == NULL || bytes != sizeof *state) return false;
    return state->controls.valid == 1u && state->controls.count == 1u &&
           memcmp(state->controls.playbook_hash, want, WORK_HASH_BYTES) == 0;
}
static void desk_cct_check_control_record(ctest_t *test) {
    desk_cct_scan scan;
    CHECK(test, desk_cct_scan_events(&scan));
    CHECK_EQ_U64(test, scan.control_count, 1u);
    CHECK_EQ_U64(test, scan.control_header.record_count, 1u);
    CHECK_EQ_MEM(test, scan.control_header.playbook_hash, WORK_HASH_BYTES,
                 desk_cct_playbook_hash, WORK_HASH_BYTES);
    CHECK_EQ_U64(test, scan.control_record.step_index, 0u);
    CHECK_EQ_U64(test, scan.control_record.has_crop, 1u);
    CHECK_EQ_U64(test, scan.control_record.tol_pct, 5u);
    CHECK_EQ_U64(test, scan.control_record.delta, 5u);
    CHECK_EQ_U64(test, scan.control_record.left, 1u);
    CHECK_EQ_U64(test, scan.control_record.top, 1u);
    CHECK_EQ_U64(test, scan.control_record.width, 2u);
    CHECK_EQ_U64(test, scan.control_record.height, 2u);
    CHECK_EQ_MEM(test, scan.control_record.crop_hash, WORK_HASH_BYTES,
                 desk_cct_blob_hash, WORK_HASH_BYTES);
    CHECK_EQ_U64(test, scan.control_record.fallback_qid, WORK_QID_LOCATE_CONTROL);
    CHECK_EQ_U64(test, scan.control_record.label_len, 6u);
    CHECK_EQ_MEM(test, scan.control_record.label, 6u, "Locate", 6u);
}
static bool desk_cct_run_turns_until_move(void) {
    for (uint32_t index = 0u; index < 200u; index++) {
        if (desk_kit_count_qmp_substr(&desk_cct_kit, "\"axis\":\"x\",\"value\":51") > 0u &&
            desk_kit_count_qmp_substr(&desk_cct_kit, "\"axis\":\"y\",\"value\":82") > 0u) {
            return true;
        }
        if (!desk_cct_turns(1u)) return false;
    }
    return false;
}
static bool desk_cct_prepare_site_playbook(void) {
    size_t length = desk_root_test_site_playbook_len;
    desk_cct_init_paths();
    if (length == 0u || length > PLAYBOOK_FILE_MAX) return false;
    memcpy(desk_cct_playbook, desk_root_test_site_playbook, length);
    if (!sha256_of(desk_cct_playbook, length, desk_cct_playbook_hash)) return false;
    if (!desk_cct_put_file(&desk_cct_kit.settings_fs, "ctl.pb", desk_cct_playbook, length)) return false;
    if (!desk_cct_write_settings(desk_cct_playbook_hash)) return false;
    desk_cct_set_stat("/etc/desk/ctl.pb", DESK_KIT_LOCK_UID, 0600u);
    desk_cct_set_stat("/etc/desk/desk.cfg", DESK_KIT_LOCK_UID, 0600u);
    return true;
}
static void t_desk_control_checks_crop_records_and_run_moves_to_point(ctest_t *test) {
    work_run_wanted wanted;
    desk_cct_scan scan;
    CHECK(test, desk_cct_prepare(false, true));
    CHECK(test, desk_cct_open());
    desk_cct_kit.shot_bytes = desk_cct_shot_png;
    desk_cct_kit.shot_bytes_len = (uint32_t)sizeof desk_cct_shot_png;
    desk_kit_bring_qmp_up(&desk_cct_kit);
    desk_cct_kit.auto_answer_landmark = 1u;
    CHECK(test, desk_cct_turns(DESK_CCT_TURNS));
    CHECK(test, desk_cct_scan_events(&scan));
    CHECK_EQ_U64(test, scan.count, 3u);
    CHECK_EQ_U64(test, scan.kinds[0], WORK_PLAYBOOK_LOADED);
    CHECK_EQ_U64(test, scan.kinds[1], WORK_CONTROL_CHECKS_LOADED);
    CHECK_EQ_U64(test, scan.kinds[2], WORK_READBACK_LOADED);
    desk_cct_check_control_record(test);
    CHECK(test, desk_cct_control_state_is(desk_cct_playbook_hash));
    memset(&wanted, 0, sizeof wanted);
    memcpy(wanted.playbook_hash, desk_cct_playbook_hash, WORK_HASH_BYTES);
    wanted.site_id = DESK_KIT_SITE_ID;
    CHECK_EQ_I64(test, desk_app_push_input(&desk_cct_kit.app, WORK_RUN_WANTED, &wanted, sizeof wanted),
                 DESK_APP_OK);
    CHECK(test, desk_cct_run_turns_until_move());
    CHECK(test, desk_cct_scan_events(&scan));
    CHECK(test, scan.locate_asked >= 1u);
}
static void t_desk_control_checks_restart_pushes_nothing(ctest_t *test) {
    desk_cct_scan before;
    desk_cct_scan after;
    CHECK(test, desk_cct_prepare(true, true));
    CHECK(test, desk_cct_open());
    CHECK(test, desk_cct_turns(DESK_CCT_TURNS));
    CHECK(test, desk_cct_scan_events(&before));
    CHECK_EQ_U64(test, before.count, 4u);
    CHECK_EQ_U64(test, before.kinds[0], WORK_PLAYBOOK_LOADED);
    CHECK_EQ_U64(test, before.kinds[1], WORK_SCREEN_CHECKS_LOADED);
    CHECK_EQ_U64(test, before.kinds[2], WORK_CONTROL_CHECKS_LOADED);
    CHECK_EQ_U64(test, before.kinds[3], WORK_READBACK_LOADED);
    desk_cct_check_control_record(test);
    CHECK(test, desk_cct_restart());
    CHECK(test, desk_cct_turns(16u));
    CHECK(test, desk_cct_scan_events(&after));
    CHECK(test, desk_cct_scan_eq(&before, &after));
}
static bool desk_cct_ignore_visit(void *context, const rawfile_record *record) {
    (void)context;
    (void)record;
    return true;
}
static bool desk_cct_rebuild_event(desk_cct_rebuild *state, const rawfile_record *record,
                                   uint32_t *out_used) {
    rawfile_event event;
    uint64_t removed;
    if (record->system == 0u || record->system > EV_MAX_SYSTEMS) return false;
    removed = state->removed[record->system - 1u];
    if (record->head.seq < removed) return false;
    memset(&event, 0, sizeof event);
    event.system = record->system;
    event.head = record->head;
    event.head.seq -= removed;
    *out_used = rawfile_put_event(state->group, state->group_cap, &event);
    if (*out_used == 0u) return false;
    if (record->head.len > 0u) {
        memcpy(state->group + RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES,
               record->payload, record->head.len);
    }
    return rawfile_seal(state->group, *out_used);
}
static bool desk_cct_rebuild_visit(void *context, const rawfile_record *record) {
    desk_cct_rebuild *state = context;
    uint32_t used = 0u;
    if (record->type == RAWFILE_COMMIT) return true;
    if (record->type == RAWFILE_OPEN) {
        ev_bytes body = {.bytes = record->body, .len = record->body_bytes, .reserved = 0u};
        used = rawfile_put_body(state->group, state->group_cap, RAWFILE_OPEN, body);
    } else if (record->type == RAWFILE_EVENT) {
        if (record->head.kind == WORK_CONTROL_CHECKS_LOADED) {
            if (record->system == 0u || record->system > EV_MAX_SYSTEMS) return false;
            state->removed[record->system - 1u]++;
            return true;
        }
        if (!desk_cct_rebuild_event(state, record, &used)) return false;
    } else {
        return false;
    }
    if (used == 0u) return false;
    return rawfile_commit(state->dest, state->group, used, state->group_cap) == RAWFILE_OK;
}
static bool desk_cct_rebuild_dest_open(void) {
    desk_cct_rebuild_dest_guard.poisoned = false;
    desk_cct_rebuild_dest_args = (rawfile_open_args){
        .files = simfs_port(&desk_cct_kit.data_fs),
        .random = simrng_port(&desk_cct_kit.rng),
        .name = core_str_from_cstr("events.rebuilt"),
        .guard = &desk_cct_rebuild_dest_guard,
        .group_max = DESK_APP_GROUP_BYTES,
        .buffer = desk_cct_kit.scan_buf,
        .buffer_bytes = sizeof desk_cct_kit.scan_buf,
        .visit = desk_cct_ignore_visit,
    };
    return rawfile_open(&desk_cct_rebuild_dest_file, &desk_cct_rebuild_dest_args,
                        &desk_cct_rebuild_dest_opened) == RAWFILE_OK;
}
static bool desk_cct_rebuild_old_open(void) {
    desk_cct_rebuild_old_guard.poisoned = false;
    desk_cct_rebuild_state = (desk_cct_rebuild){
        .dest = &desk_cct_rebuild_dest_file,
        .group = desk_cct_rebuild_group,
        .group_cap = desk_kit_u32_of(sizeof desk_cct_rebuild_group, UINT32_MAX),
    };
    desk_cct_rebuild_old_args = (rawfile_open_args){
        .files = simfs_port(&desk_cct_kit.data_fs),
        .random = simrng_port(&desk_cct_kit.rng),
        .name = core_str_from_cstr("events.raw"),
        .guard = &desk_cct_rebuild_old_guard,
        .group_max = DESK_APP_GROUP_BYTES,
        .read_only = true,
        .buffer = desk_cct_kit.scan_buf,
        .buffer_bytes = sizeof desk_cct_kit.scan_buf,
        .visit = desk_cct_rebuild_visit,
        .context = &desk_cct_rebuild_state,
    };
    return rawfile_open(&desk_cct_rebuild_old_file, &desk_cct_rebuild_old_args,
                        &desk_cct_rebuild_old_opened) == RAWFILE_OK;
}
static bool desk_cct_rebuild_replace(void) {
    ports_kfs_t files = simfs_port(&desk_cct_kit.data_fs);
    size_t got = 0u;
    memset(desk_cct_kit.scan_buf, 0, sizeof desk_cct_kit.scan_buf);
    if (files.ops->read_all(files.ctx, core_str_from_cstr("events.rebuilt"),
                            desk_cct_kit.scan_buf, sizeof desk_cct_kit.scan_buf,
                            &got) != PORTS_KFS_OK) {
        return false;
    }
    if (files.ops->replace(files.ctx, core_str_from_cstr("events.raw"),
                           desk_cct_kit.scan_buf, got, 0600u) != PORTS_KFS_OK) return false;
    return files.ops->remove(files.ctx, core_str_from_cstr("events.rebuilt")) == PORTS_KFS_OK;
}
static void t_desk_control_checks_old_log_restart_pushes_only_control_records(ctest_t *test) {
    desk_cct_scan after;
    CHECK(test, desk_cct_prepare(true, true));
    CHECK(test, desk_cct_open());
    CHECK(test, desk_cct_turns(DESK_CCT_TURNS));
    desk_kit_stop(&desk_cct_kit);
    CHECK(test, desk_cct_rebuild_dest_open());
    CHECK(test, desk_cct_rebuild_old_open());
    rawfile_close(&desk_cct_rebuild_old_file);
    rawfile_close(&desk_cct_rebuild_dest_file);
    CHECK(test, desk_cct_rebuild_replace());
    CHECK(test, desk_cct_open());
    CHECK(test, desk_cct_turns(16u));
    CHECK(test, desk_cct_scan_events(&after));
    CHECK_EQ_U64(test, after.count, 4u);
    CHECK_EQ_U64(test, after.kinds[0], WORK_PLAYBOOK_LOADED);
    CHECK_EQ_U64(test, after.kinds[1], WORK_SCREEN_CHECKS_LOADED);
    CHECK_EQ_U64(test, after.kinds[2], WORK_READBACK_LOADED);
    CHECK_EQ_U64(test, after.kinds[3], WORK_CONTROL_CHECKS_LOADED);
}
static void t_desk_control_checks_test_site_playbook_loads_as_before(ctest_t *test) {
    desk_cct_scan scan;
    uint32_t bytes = 0u;
    const run_state *run;
    CHECK(test, desk_cct_prepare_site_playbook());
    CHECK(test, desk_cct_open());
    CHECK(test, desk_cct_turns(DESK_CCT_TURNS));
    CHECK(test, desk_cct_scan_events(&scan));
    CHECK_EQ_U64(test, scan.count, 2u);
    CHECK_EQ_U64(test, scan.kinds[0], WORK_PLAYBOOK_LOADED);
    CHECK_EQ_U64(test, scan.kinds[1], WORK_READBACK_LOADED);
    CHECK_EQ_U64(test, scan.control_count, 0u);
    CHECK_EQ_U64(test, desk_cct_kit.ctl.active_settings.control_checks_hdr.record_count, 0u);
    run = desk_app_selector_state(&desk_cct_kit.app, desk_cct_kit.app.sel_run, &bytes);
    CHECK(test, run != NULL && bytes == sizeof *run);
    if (run == NULL) return;
    CHECK_EQ_U64(test, run->step_count, 12u);
    for (uint32_t index = 0u; index < run->step_count; index++) {
        CHECK(test, (run->steps[index].flags & WORK_STEP_FLAG_LOCATE) == 0u);
    }
    CHECK_EQ_U64(test, run->steps[1].kind, WORK_STEP_MOVE);
}
CTEST_SUITE("desk_root_control_checks",
            {"desk_control_checks_crop_records_and_run_moves_to_point",
             t_desk_control_checks_crop_records_and_run_moves_to_point},
            {"desk_control_checks_restart_pushes_nothing",
             t_desk_control_checks_restart_pushes_nothing},
            {"desk_control_checks_old_log_restart_pushes_only_control_records",
             t_desk_control_checks_old_log_restart_pushes_only_control_records},
            {"desk_control_checks_test_site_playbook_loads_as_before",
             t_desk_control_checks_test_site_playbook_loads_as_before})
