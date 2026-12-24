#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"

static desk_root_kit site_ctl_kit;
static char site_ctl_cfg_buf[4096];
static char site_ctl_status_raw[DESK_CTL_STATUS_BUF_MAX];
static ports_kfs_dirent_t site_ctl_spool_ents[16];
static desk_root_settings site_ctl_parsed;
static char site_ctl_why[128];

typedef struct site_ctl_kind_count {
    uint16_t kind;
    uint32_t count;
    uint8_t reserved[2];
} site_ctl_kind_count;

static void site_ctl_set_stat(const char *path, desk_ctl_stat_rc result,
                              uint32_t uid, uint32_t mode) {
    desk_kit_stat_entry *slot = NULL;
    for (uint32_t index = 0u; index < DESK_KIT_STAT_MAX; index++) {
        if (site_ctl_kit.stat_rows[index].used != 0u &&
            strcmp(site_ctl_kit.stat_rows[index].path, path) == 0) {
            slot = &site_ctl_kit.stat_rows[index];
            break;
        }
        if (slot == NULL && site_ctl_kit.stat_rows[index].used == 0u) {
            slot = &site_ctl_kit.stat_rows[index];
        }
    }
    if (slot == NULL) return;
    slot->used = 1u;
    slot->result = result;
    slot->info.owner_uid = uid;
    slot->info.mode = mode;
    slot->info.mtime_sec++;
    memset(slot->path, 0, sizeof slot->path);
    memcpy(slot->path, path, strlen(path));
}

static bool site_ctl_put_file(simfs_t *sim, const char *name, const char *text) {
    ports_kfs_t port = simfs_port(sim);
    return port.ops->replace(port.ctx, core_str_from_cstr(name), text, strlen(text),
                             0600u) == PORTS_KFS_OK;
}

static void site_ctl_init_paths(void) {
    desk_kit_reset(&site_ctl_kit, 1800000000);
    site_ctl_kit.settings.settings_full = core_str_from_cstr("/etc/desk/desk.cfg");
    site_ctl_kit.settings.settings_dir = core_str_from_cstr("/etc/desk");
    site_ctl_kit.settings.settings_file = core_str_from_cstr("desk.cfg");
    site_ctl_kit.settings.status_dir = core_str_from_cstr("/run/desk");
    site_ctl_kit.settings.status_file = core_str_from_cstr("desk.status");
    site_ctl_kit.settings.spool_dir = core_str_from_cstr("/var/spool/desk");
    site_ctl_kit.settings.owner_uid = DESK_KIT_LOCK_UID;
    site_ctl_kit.settings.has_owner_uid = 1u;
    site_ctl_set_stat("/var/spool/desk", DESK_CTL_STAT_DIR, DESK_KIT_LOCK_UID, 0700u);
}

static bool site_ctl_write_cfg_two_sites(void) {
    char pb_hex[65];
    core_buf_t out;
    desk_kit_fill_bytes(site_ctl_kit.pack_buf, 32u, DESK_KIT_HASH_SEED);
    desk_ctl_hex_lower(site_ctl_kit.pack_buf, 32u, pb_hex);
    pb_hex[64] = '\0';
    if (!core_buf_init(&out, site_ctl_cfg_buf, sizeof site_ctl_cfg_buf)) return false;
    core_buf_put_str(&out, core_str_from_cstr("site 1 site_alpha\nsite 2 site_beta\nsite_rest 3600 0 0\n"
                                              "club_config club.test.example /mcp DESK_CLUB_TOKEN 0 5 300 10000\n"
                                              "console_settings 10 0\nconsole_landmark 1 "));
    core_buf_put_str(&out, core_str_from_cstr(pb_hex));
    core_buf_put_str(&out, core_str_from_cstr(" 1\ninput_caps 64 5 2\ninput_frame 1280 800\n"
                                              "input_seed 42\nscreen_size 1280 800\nverify_timeout 3\n"));
    if (core_buf_overflow(&out) ||
        !site_ctl_put_file(&site_ctl_kit.settings_fs, "desk.cfg", site_ctl_cfg_buf)) return false;
    site_ctl_set_stat("/etc/desk/desk.cfg", DESK_CTL_STAT_REGULAR, DESK_KIT_LOCK_UID, 0600u);
    return true;
}

static bool site_ctl_open_with_ctl(void) {
    return desk_root_open_app(&site_ctl_kit.world, &site_ctl_kit.app, &site_ctl_kit.memory,
                              &site_ctl_kit.settings) == DESK_APP_OK &&
           desk_root_open_ctl(&site_ctl_kit.world, &site_ctl_kit.app, &site_ctl_kit.ctl,
                              &site_ctl_kit.settings) == DESK_APP_OK;
}

static bool site_ctl_turns(uint32_t count, uint64_t step_ms) {
    for (uint32_t index = 0u; index < count; index++) {
        if (step_ms > 0u) simclock_advance(&site_ctl_kit.clock, step_ms);
        desk_kit_answer_pending(&site_ctl_kit);
        desk_app_rc turn_rc = desk_root_turn_ctl(&site_ctl_kit.app, &site_ctl_kit.ctl);
        if (turn_rc != DESK_APP_OK && turn_rc != DESK_APP_E_LOW_SPACE) return false;
    }
    return true;
}

static bool site_ctl_restart_with_ctl(void) {
    desk_kit_stop(&site_ctl_kit);
    memset(&site_ctl_kit.app, 0, sizeof site_ctl_kit.app);
    return site_ctl_open_with_ctl();
}

static bool site_ctl_setup(void) {
    site_ctl_init_paths();
    return site_ctl_write_cfg_two_sites() && site_ctl_open_with_ctl() && site_ctl_turns(24u, 100u);
}

static void site_ctl_stat_all_spool(uint32_t uid, uint32_t mode) {
    ports_kfs_t spool = simfs_port(&site_ctl_kit.spool_fs);
    uint32_t count = 0u;
    bool more = false;
    if (spool.ops->list(spool.ctx, core_str_from_cstr(""), site_ctl_spool_ents, 16u,
                        &count, &more) != PORTS_KFS_OK) return;
    for (uint32_t index = 0u; index < count; index++) {
        char full[256];
        core_str_t entry = {site_ctl_spool_ents[index].name, site_ctl_spool_ents[index].name_len};
        if (desk_ctl_join_path(core_str_from_cstr("/var/spool/desk"), entry, full)) {
            site_ctl_set_stat(full, DESK_CTL_STAT_REGULAR, uid, mode);
        }
    }
}

static int32_t site_ctl_submit(uint8_t mode, const char *site, uint32_t minutes) {
    int32_t result;
    site_ctl_kit.settings.mode = mode;
    site_ctl_kit.settings.clear_site = core_str_from_cstr(site);
    site_ctl_kit.settings.rest_minutes = minutes;
    site_ctl_kit.only_place = DESK_ROOT_PLACE_SPOOL;
    site_ctl_kit.open_place_mask = 0u;
    result = desk_root_cmd_request(&site_ctl_kit.world, &site_ctl_kit.settings);
    site_ctl_kit.only_place = 0u;
    if (site_ctl_kit.open_place_mask != 128u) return -1;
    if (result == 0) site_ctl_stat_all_spool(DESK_KIT_LOCK_UID, 0600u);
    return result;
}

static bool site_ctl_read_status(size_t *out_len) {
    ports_kfs_t port = simfs_port(&site_ctl_kit.status_fs);
    memset(site_ctl_status_raw, 0, sizeof site_ctl_status_raw);
    return port.ops->read_all(port.ctx, core_str_from_cstr("desk.status"),
                              site_ctl_status_raw, sizeof site_ctl_status_raw,
                              out_len) == PORTS_KFS_OK;
}

static bool site_ctl_status_has(const char *needle) {
    size_t status_len = 0u;
    return site_ctl_read_status(&status_len) &&
           desk_kit_has_bytes(site_ctl_status_raw, status_len, needle);
}

static void site_ctl_expect_status(ctest_t *test, const char *const *needles, uint32_t count) {
    for (uint32_t index = 0u; index < count; index++) {
        CHECK(test, site_ctl_status_has(needles[index]));
    }
}

static bool site_ctl_spool_empty(void) {
    uint32_t left = 0u;
    bool more = false;
    ports_kfs_t spool = simfs_port(&site_ctl_kit.spool_fs);
    return spool.ops->list(spool.ctx, core_str_from_cstr(""), site_ctl_spool_ents, 16u,
                           &left, &more) == PORTS_KFS_OK && left == 0u;
}

static bool site_ctl_visit_kind(void *context, const rawfile_record *record) {
    site_ctl_kind_count *count = context;
    if (record->type == RAWFILE_EVENT && record->head.kind == count->kind) count->count++;
    return true;
}

static uint32_t site_ctl_count_kind(uint16_t kind) {
    site_ctl_kind_count count = {.kind = kind, .count = 0u};
    if (evhost_scan(&site_ctl_kit.app.host, site_ctl_visit_kind, &count) != EVHOST_OK) return UINT32_MAX;
    return count.count;
}

static bool site_ctl_crash_once(uint8_t mode, const char *site, uint32_t minutes, uint16_t kind) {
    if (!site_ctl_setup()) return false;
    if (site_ctl_submit(mode, site, minutes) != 0) return false;
    desk_ctl_before_turn(&site_ctl_kit.app, &site_ctl_kit.ctl);
    if (desk_app_turn(&site_ctl_kit.app) != DESK_APP_OK) return false;
    if (!site_ctl_restart_with_ctl()) return false;
    if (!site_ctl_turns(6u, 1000u)) return false;
    if (!site_ctl_spool_empty()) return false;
    if (site_ctl_count_kind(kind) != 1u) return false;
    return site_ctl_status_has("last_control_reason=already_applied");
}

static void t_site_ctl_rest_command_and_independence(ctest_t *test) {
    static const char *const expected[] = {
        "site.site_alpha.rest_length_s=5400", "site.site_beta.rest_length_s=0",
        "site.site_beta.resting_until_utc=0", "site.site_alpha.enabled=true",
        "last_control_command=rest", "last_control_site=site_alpha",
        "last_control_outcome=rested", "last_control_reason=none",
    };
    CHECK(test, site_ctl_setup());
    CHECK_EQ_I64(test, site_ctl_submit(DESK_CTL_MODE_REST, "site_alpha", 90u), 0);
    CHECK(test, site_ctl_turns(4u, 1000u));
    CHECK(test, site_ctl_spool_empty());
    site_ctl_expect_status(test, expected, sizeof expected / sizeof expected[0]);
    CHECK(test, !site_ctl_status_has("site.site_alpha.resting_until_utc=0"));
}

static void t_site_ctl_disable_enable_and_unknown(ctest_t *test) {
    static const char *const disabled_expected[] = {
        "site.site_alpha.enabled=false", "site.site_beta.enabled=true",
        "last_control_command=disable", "last_control_outcome=disabled",
    };
    static const char *const enabled_expected[] = {
        "site.site_alpha.enabled=true", "last_control_command=enable",
        "last_control_outcome=enabled",
    };
    static const char *const unknown_expected[] = {
        "last_control_command=rest", "last_control_site=site_unknown",
        "last_control_outcome=refused", "last_control_reason=unknown_site",
    };
    CHECK(test, site_ctl_setup());
    CHECK_EQ_I64(test, site_ctl_submit(DESK_CTL_MODE_DISABLE, "site_alpha", 0u), 0);
    CHECK(test, site_ctl_turns(4u, 1000u));
    CHECK(test, site_ctl_spool_empty());
    site_ctl_expect_status(test, disabled_expected, 4u);
    CHECK_EQ_I64(test, site_ctl_submit(DESK_CTL_MODE_ENABLE, "site_alpha", 0u), 0);
    CHECK(test, site_ctl_turns(4u, 1000u));
    site_ctl_expect_status(test, enabled_expected, 3u);
    CHECK_EQ_I64(test, site_ctl_submit(DESK_CTL_MODE_REST, "site_unknown", 10u), 0);
    CHECK(test, site_ctl_turns(4u, 1000u));
    site_ctl_expect_status(test, unknown_expected, 4u);
    CHECK(test, site_ctl_spool_empty());
}

static void t_site_ctl_crash_between_store_and_remove_once(ctest_t *test) {
    CHECK(test, site_ctl_crash_once(DESK_CTL_MODE_REST, "site_alpha", 15u, WORK_SITE_RESTED));
    CHECK(test, site_ctl_crash_once(DESK_CTL_MODE_DISABLE, "site_beta", 0u, WORK_SITE_ENABLED_SET));
    CHECK(test, site_ctl_crash_once(DESK_CTL_MODE_ENABLE, "site_alpha", 0u, WORK_SITE_ENABLED_SET));
    CHECK(test, site_ctl_crash_once(DESK_CTL_MODE_NOLOOK, "site_alpha", 0u, WORK_SITE_LOOKING_SET));
}

static bool site_ctl_parse_check(char **words, int32_t count, bool want_ok) {
    core_buf_t why;
    (void)core_buf_init(&why, site_ctl_why, sizeof site_ctl_why);
    return desk_root_parse_args(count, words, &site_ctl_parsed, &why) == want_ok;
}

static void t_site_ctl_rest_minutes_bounds_and_args(ctest_t *test) {
    char *rest_zero[] = {"desk_worker", "rest", "site_alpha", "0", "--spool", "/var/spool/desk"};
    char *rest_one[] = {"desk_worker", "rest", "site_alpha", "1", "--spool", "/var/spool/desk"};
    char *rest_cap[] = {"desk_worker", "rest", "site_alpha", "43200", "--spool", "/var/spool/desk"};
    char *rest_over[] = {"desk_worker", "rest", "site_alpha", "43201", "--spool", "/var/spool/desk"};
    char *enable_cmd[] = {"desk_worker", "enable", "site_alpha", "--spool", "/var/spool/desk"};
    char *disable_cmd[] = {"desk_worker", "disable", "site_beta", "--spool", "/var/spool/desk"};
    CHECK(test, site_ctl_parse_check(rest_zero, 6, false));
    CHECK(test, site_ctl_parse_check(rest_one, 6, true));
    CHECK_EQ_U64(test, site_ctl_parsed.rest_minutes, 1u);
    CHECK(test, site_ctl_parse_check(rest_cap, 6, true));
    CHECK_EQ_U64(test, site_ctl_parsed.rest_minutes, 43200u);
    CHECK(test, site_ctl_parse_check(rest_over, 6, false));
    CHECK(test, site_ctl_parse_check(enable_cmd, 5, true));
    CHECK_EQ_U64(test, site_ctl_parsed.mode, 5u);
    CHECK(test, site_ctl_parse_check(disable_cmd, 5, true));
    CHECK_EQ_U64(test, site_ctl_parsed.mode, 6u);
}

static void t_site_ctl_look_args(ctest_t *test) {
    char *look_cmd[] = {"desk_worker", "look", "site_alpha", "--spool", "/var/spool/desk"};
    char *nolook_cmd[] = {"desk_worker", "nolook", "site_beta", "--spool", "/var/spool/desk"};
    char *bare_cmd[] = {"desk_worker", "look", "--spool", "/var/spool/desk"};
    CHECK(test, site_ctl_parse_check(look_cmd, 5, true));
    CHECK_EQ_U64(test, site_ctl_parsed.mode, 8u);
    CHECK(test, site_ctl_parse_check(nolook_cmd, 5, true));
    CHECK_EQ_U64(test, site_ctl_parsed.mode, 9u);
    CHECK(test, site_ctl_parse_check(bare_cmd, 4, false));
}

static void t_site_ctl_yes_args(ctest_t *test) {
    char plan[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    char content[] = "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210";
    char *yes_cmd[] = {"desk_worker", "yes", "site_alpha", plan, content, "--spool", "/var/spool/desk"};
    char *noyes_cmd[] = {"desk_worker", "noyes", "site_alpha", "--spool", "/var/spool/desk"};
    char *bare_cmd[] = {"desk_worker", "yes", "site_alpha", "--spool", "/var/spool/desk"};
    CHECK(test, site_ctl_parse_check(yes_cmd, 7, true));
    CHECK_EQ_U64(test, site_ctl_parsed.mode, DESK_CTL_MODE_YES);
    CHECK(test, site_ctl_parse_check(noyes_cmd, 5, true));
    CHECK_EQ_U64(test, site_ctl_parsed.mode, DESK_CTL_MODE_NOYES);
    CHECK(test, site_ctl_parse_check(bare_cmd, 5, false));
    CHECK(test, site_ctl_parse_check(yes_cmd, 4, false));
    content[63] = 'g';
    CHECK(test, site_ctl_parse_check(yes_cmd, 7, false));
    content[63] = 0;
    CHECK(test, site_ctl_parse_check(yes_cmd, 7, false));
    content[63] = '0';
    plan[0] = 'A';
    CHECK(test, site_ctl_parse_check(yes_cmd, 7, false));
}

CTEST_SUITE("desk_root_site_ctl",
            {"site_ctl_rest_command_and_independence", t_site_ctl_rest_command_and_independence},
            {"site_ctl_disable_enable_and_unknown", t_site_ctl_disable_enable_and_unknown},
            {"site_ctl_crash_between_store_and_remove_once", t_site_ctl_crash_between_store_and_remove_once},
            {"site_ctl_rest_minutes_bounds_and_args", t_site_ctl_rest_minutes_bounds_and_args},
            {"site_ctl_look_args", t_site_ctl_look_args},
            {"site_ctl_yes_args", t_site_ctl_yes_args})
