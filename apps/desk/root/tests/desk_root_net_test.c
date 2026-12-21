#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"

static desk_root_kit desk_net_root_kit;
static desk_root_settings desk_net_root_parsed;
static desk_ctl_status_io desk_net_root_io;
static char desk_net_root_why[128];

static void desk_net_root_set_stat(desk_root_kit *kit, const char *path,
                                   desk_ctl_stat_rc result, int64_t mtime_sec) {
    for (uint32_t index = 0u; index < DESK_KIT_STAT_MAX; index++) {
        desk_kit_stat_entry *slot = &kit->stat_rows[index];
        if (slot->used != 0u) continue;
        slot->used = 1u;
        slot->result = result;
        slot->info.mtime_sec = mtime_sec;
        memcpy(slot->path, path, strlen(path));
        return;
    }
}

static bool desk_net_root_put_file(simfs_t *sim, const char *name, const char *text) {
    ports_kfs_t port = simfs_port(sim);
    return port.ops->replace(port.ctx, core_str_from_cstr(name), text, strlen(text),
                             0600u) == PORTS_KFS_OK;
}

static bool desk_net_root_setup(const char *status_text, const char *counter_text) {
    desk_kit_reset(&desk_net_root_kit, 1800000025);
    desk_net_root_kit.settings.mode = DESK_CTL_MODE_STATUS;
    desk_net_root_kit.settings.status_dir = core_str_from_cstr("/run/desk");
    desk_net_root_kit.settings.status_file = core_str_from_cstr("desk.status");
    if (!desk_net_root_put_file(&desk_net_root_kit.status_fs, "desk.status", status_text)) return false;
    if (counter_text != NULL &&
        !desk_net_root_put_file(&desk_net_root_kit.status_fs, "refused", counter_text)) return false;
    desk_net_root_set_stat(&desk_net_root_kit, "/run/desk-net/refused",
                           DESK_CTL_STAT_REGULAR, 1800000000);
    return true;
}

static void t_desk_root_parse_net_counter_option(ctest_t *test) {
    char *argv[] = {"desk_worker", "status", "--status", "/run/desk/desk.status",
                    "--max-age", "30", "--net-counter", "/run/desk-net/refused"};
    core_buf_t why;
    (void)core_buf_init(&why, desk_net_root_why, sizeof desk_net_root_why);
    CHECK(test, desk_root_parse_args(8, argv, &desk_net_root_parsed, &why));
    CHECK_EQ_MEM(test, desk_net_root_parsed.net_counter_full.ptr,
                 desk_net_root_parsed.net_counter_full.len, "/run/desk-net/refused", 21u);
    CHECK_EQ_MEM(test, desk_net_root_parsed.net_counter_dir.ptr,
                 desk_net_root_parsed.net_counter_dir.len, "/run/desk-net", 13u);
    CHECK_EQ_MEM(test, desk_net_root_parsed.net_counter_file.ptr,
                 desk_net_root_parsed.net_counter_file.len, "refused", 7u);
    CHECK_EQ_U64(test, desk_net_root_parsed.status_max_age_s, 30u);
}

static void t_desk_root_parse_net_counter_default(ctest_t *test) {
    char *argv[] = {"desk_worker", "status", "--status", "/run/desk/desk.status"};
    core_buf_t why;
    (void)core_buf_init(&why, desk_net_root_why, sizeof desk_net_root_why);
    CHECK(test, desk_root_parse_args(4, argv, &desk_net_root_parsed, &why));
    CHECK_EQ_MEM(test, desk_net_root_parsed.net_counter_full.ptr,
                 desk_net_root_parsed.net_counter_full.len, "/run/desk-net/refused", 21u);
    CHECK_EQ_MEM(test, desk_net_root_parsed.net_counter_dir.ptr,
                 desk_net_root_parsed.net_counter_dir.len, "/run/desk-net", 13u);
    CHECK_EQ_MEM(test, desk_net_root_parsed.net_counter_file.ptr,
                 desk_net_root_parsed.net_counter_file.len, "refused", 7u);
}

static void t_desk_root_status_prints_net_counter(ctest_t *test) {
    CHECK(test, desk_net_root_setup("updated_utc=1800000025\nmonitor=up\n",
                                    "refused_count 123 456\n"));
    CHECK_EQ_I64(test, desk_root_cmd_status(&desk_net_root_kit.world, &desk_net_root_kit.settings,
                                            &desk_net_root_io), 0);
    CHECK(test, desk_kit_has_bytes(desk_net_root_io.out, desk_net_root_io.out_len, "worker=running"));
    CHECK(test, desk_kit_has_bytes(desk_net_root_io.out, desk_net_root_io.out_len,
                                   "refused_connections=123"));
    CHECK(test, desk_kit_has_bytes(desk_net_root_io.out, desk_net_root_io.out_len,
                                   "refused_counter_age_s=25"));
}

static void t_desk_root_status_net_counter_missing(ctest_t *test) {
    CHECK(test, desk_net_root_setup("updated_utc=1800000025\nmonitor=up\n", NULL));
    CHECK_EQ_I64(test, desk_root_cmd_status(&desk_net_root_kit.world, &desk_net_root_kit.settings,
                                            &desk_net_root_io), 0);
    CHECK(test, desk_kit_has_bytes(desk_net_root_io.out, desk_net_root_io.out_len,
                                   "refused_connections=unknown"));
    CHECK(test, desk_kit_has_bytes(desk_net_root_io.out, desk_net_root_io.out_len,
                                   "refused_counter_reason=missing"));
}

CTEST_SUITE("desk_root_net",
            {"desk_root_parse_net_counter_option", t_desk_root_parse_net_counter_option},
            {"desk_root_parse_net_counter_default", t_desk_root_parse_net_counter_default},
            {"desk_root_status_prints_net_counter", t_desk_root_status_prints_net_counter},
            {"desk_root_status_net_counter_missing", t_desk_root_status_net_counter_missing})
