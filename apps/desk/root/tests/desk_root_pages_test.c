#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/readsim/readsim.h"
#include "systems/desk/work/page_run/page_run.h"

typedef struct pages_files {
    const char *plan;
    const char *site;
    const char *plan_as_named;
} pages_files;

typedef struct pages_tally {
    uint32_t hits;
    uint16_t kind;
} pages_tally;

static const char pages_plan[] =
    "deskplan local_form check_signed_in 2\n"
    "host marker-host.test.example\n"
    "start https://marker-host.test.example/marker-path\n"
    "signed_in text \"MarkerSignedIn\"\n"
    "control marker_control entry \"MarkerText\"\n"
    "screen marker_screen /marker-path marker_control\n"
    "step open marker_screen 8000\n";

static const char pages_site[] =
    "desksite local_form 1\n"
    "host \"marker-host.test.example\" site \"MarkerReason\"\n"
    "path /marker-path\n"
    "form /marker-path stays\n";

static const char pages_good_page[] =
    ",\"url\":\"https://marker-host.test.example/marker-path\",\"items\":2}\n"
    "{\"role\":\"text\",\"name\":\"MarkerSignedIn\",\"box\":[10,10,80,20]}\n"
    "{\"role\":\"entry\",\"name\":\"MarkerText\",\"box\":[10,60,200,30]}\n"
    "{\"end\":2}\n";

static const char *const pages_markers[] = {
    "arker-host", "arker-path", "arkerSignedIn", "arker_control", "arkerText", "arker_screen", "arkerReason",
};

static desk_root_kit pages_kit;
static readsim pages_reader;
static qmp_sys pages_sys;
static uint8_t pages_plan_hash[WORK_HASH_BYTES];
static char pages_config[1024];
static char pages_status[DESK_CTL_STATUS_BUF_MAX];
static ports_kfs_dirent_t pages_spool[4];

static void pages_allow(uint32_t row, const char *path) {
    desk_kit_stat_entry *entry = &pages_kit.stat_rows[row];
    entry->used = 1u;
    entry->result = DESK_CTL_STAT_REGULAR;
    entry->info = (desk_ctl_stat_info){.owner_uid = DESK_KIT_LOCK_UID, .mode = 0600u, .mtime_sec = 1};
    memcpy(entry->path, path, strlen(path) + 1u);
}

static bool pages_put(simfs_t *folder, const char *name, const char *text) {
    ports_kfs_t port = simfs_port(folder);
    return port.ops->replace(port.ctx, core_str_from_cstr(name), text, strlen(text), 0600u) == PORTS_KFS_OK;
}

static void pages_name_file(core_buf_t *out, const char *key, const char *text) {
    uint8_t digest[SHA256_BYTES];
    char hex[2 * SHA256_BYTES + 1] = {0};
    (void)sha256_of(text, strlen(text), digest);
    desk_ctl_hex_lower(digest, SHA256_BYTES, hex);
    core_buf_put_str(out, core_str_from_cstr(key));
    core_buf_put_str(out, core_str_from_cstr(hex));
    core_buf_put_str(out, core_str_from_cstr(key[0] == 'c' ? " 1\n" : "\n"));
}

static bool pages_write(const pages_files *files) {
    core_buf_t out;
    if (!core_buf_init(&out, pages_config, sizeof pages_config)) return false;
    core_buf_put_str(&out, core_str_from_cstr("site 1 local_form\nsite_rest 3600 0 0\nconsole_settings 10 0\n"
                                              "input_caps 64 5 2\ninput_frame 1280 800\ninput_seed 42\nscreen_size 1280 800\n"));
    pages_name_file(&out, "console_landmark 1 ", files->site);
    if (files->plan_as_named != NULL) {
        pages_name_file(&out, "page_plan page.plan ", files->plan_as_named);
        pages_name_file(&out, "page_site page.site ", files->site);
    }
    (void)sha256_of(files->plan, strlen(files->plan), pages_plan_hash);
    return !core_buf_overflow(&out) && pages_put(&pages_kit.settings_fs, "desk.cfg", core_buf_str(&out).ptr) &&
           pages_put(&pages_kit.settings_fs, "page.plan", files->plan) && pages_put(&pages_kit.settings_fs, "page.site", files->site);
}

static bool pages_open(void) {
    return desk_root_open_app(&pages_kit.world, &pages_kit.app, &pages_kit.memory, &pages_kit.settings) == DESK_APP_OK &&
           desk_root_open_ctl(&pages_kit.world, &pages_kit.app, &pages_kit.ctl, &pages_kit.settings) == DESK_APP_OK;
}

static bool pages_turns(uint32_t count, uint64_t step_ms) {
    for (uint32_t idx = 0u; idx < count; idx++) {
        simclock_advance(&pages_kit.clock, step_ms);
        desk_kit_answer_pending(&pages_kit);
        if (desk_root_turn_ctl(&pages_kit.app, &pages_kit.ctl) != DESK_APP_OK) return false;
    }
    return true;
}

static bool pages_begin_with(const pages_files *files, const char *reader_socket) {
    memset(pages_config, 0, sizeof pages_config);
    desk_kit_reset(&pages_kit, 1800000000);
    readsim_reset(&pages_reader);
    pages_sys = readsim_sys();
    pages_kit.auto_answer_landmark = 1u;
    pages_kit.world.reader_sys = &pages_sys;
    pages_kit.world.reader_context = &pages_reader;
    pages_kit.settings.reader_socket = core_str_from_cstr(reader_socket);
    pages_kit.settings.settings_full = core_str_from_cstr("/etc/desk/desk.cfg");
    pages_kit.settings.settings_dir = core_str_from_cstr("/etc/desk");
    pages_kit.settings.settings_file = core_str_from_cstr("desk.cfg");
    pages_kit.settings.status_dir = core_str_from_cstr("/run/desk");
    pages_kit.settings.status_file = core_str_from_cstr("desk.status");
    pages_kit.settings.spool_dir = core_str_from_cstr("/var/spool/desk");
    pages_kit.settings.owner_uid = DESK_KIT_LOCK_UID;
    pages_kit.settings.has_owner_uid = 1u;
    pages_allow(0u, "/etc/desk/desk.cfg");
    pages_allow(1u, "/etc/desk/page.plan");
    pages_allow(2u, "/etc/desk/page.site");
    pages_allow(3u, "/var/spool/desk");
    pages_kit.stat_rows[3].result = DESK_CTL_STAT_DIR;
    pages_kit.stat_rows[3].info.mode = 0700u;
    return pages_write(files) && pages_open() && pages_turns(50u, 1000u);
}

static bool pages_begin(const pages_files *files) {
    return pages_begin_with(files, "reader.sock");
}

static bool pages_command(uint8_t kind) {
    ports_kfs_t spool = simfs_port(&pages_kit.spool_fs);
    desk_ctl_request_spec spec = {.site_name = core_str_from_cstr("local_form"), .kind = kind};
    uint32_t count = 0u;
    bool more = false;
    char full[256];
    if (!desk_ctl_write_request(spool, pages_kit.world.wall, pages_kit.world.random, &spec) ||
        spool.ops->list(spool.ctx, core_str_from_cstr(""), pages_spool, 4u, &count, &more) != PORTS_KFS_OK || count != 1u ||
        !desk_ctl_join_path(pages_kit.settings.spool_dir, (core_str_t){pages_spool[0].name, pages_spool[0].name_len}, full)) return false;
    pages_allow(4u, full);
    return pages_turns(4u, 1000u);
}

static bool pages_begin_released(const pages_files *files) {
    return pages_begin(files) && pages_command(DESK_CTL_REQ_LOOK);
}

static const page_run_state *pages_state(void) {
    uint16_t selector = evhost_selector(&pages_kit.app.host, DESK_APP_SYSTEM, "work.page_run");
    return desk_app_selector_state(&pages_kit.app, selector, NULL);
}

static const run_state *pages_last_run(void) {
    return desk_app_selector_state(&pages_kit.app, pages_kit.app.sel_run, NULL);
}

static bool pages_want(void) {
    work_run_wanted wanted = {.site_id = 1u};
    desk_kit_fill_bytes(wanted.job_id, WORK_JOB_ID_BYTES, 1u);
    desk_kit_fill_bytes(wanted.pub_id, WORK_PUB_ID_BYTES, 2u);
    memcpy(wanted.playbook_hash, pages_plan_hash, WORK_HASH_BYTES);
    return desk_app_push_input(&pages_kit.app, WORK_RUN_WANTED, &wanted, sizeof wanted) == DESK_APP_OK && pages_turns(2u, 20u);
}

static bool pages_show(void) {
    char head[48];
    core_buf_t out;
    uint32_t number = 0u;
    if (readsim_asked(&pages_reader, &number) == 0u || !core_buf_init(&out, head, sizeof head)) return false;
    core_buf_put_str(&out, core_str_from_cstr("{\"page\":2,\"ask\":"));
    core_buf_put_u64(&out, number);
    return readsim_say(&pages_reader, head, core_buf_len(&out)) && readsim_say_text(&pages_reader, pages_good_page) &&
           pages_turns(4u, 20u);
}

static bool pages_visit(void *context, const rawfile_record *record) {
    pages_tally *tally = context;
    tally->hits += record->type == RAWFILE_EVENT && record->head.kind == tally->kind ? 1u : 0u;
    return true;
}

static uint32_t pages_count(uint16_t kind) {
    pages_tally tally = {.kind = kind};
    return evhost_scan(&pages_kit.app.host, pages_visit, &tally) == EVHOST_OK ? tally.hits : UINT32_MAX;
}

static uint32_t pages_markers_in_log(void) {
    uint32_t found = 0u;
    for (uint32_t idx = 0u; idx < sizeof pages_markers / sizeof pages_markers[0]; idx++) {
        found += desk_kit_scan_events_for(&pages_kit, pages_markers[idx]) ? 1u : 0u;
    }
    return found + (desk_kit_scan_events_for(&pages_kit, "local_form") ? 1u : 0u);
}

static bool pages_status_has(const char *line) {
    return strstr(pages_status, line) != NULL;
}

static uint32_t pages_markers_in_status(void) {
    ports_kfs_t port = simfs_port(&pages_kit.status_fs);
    size_t len = 0u;
    uint32_t found = 0u;
    if (port.ops->read_all(port.ctx, core_str_from_cstr("desk.status"), pages_status, sizeof pages_status, &len) != PORTS_KFS_OK) return 99u;
    for (uint32_t idx = 0u; idx < sizeof pages_markers / sizeof pages_markers[0]; idx++) {
        found += desk_kit_has_bytes(pages_status, len, pages_markers[idx]) ? 1u : 0u;
    }
    return found;
}

static bool pages_refused_with(const pages_files *files, const char *reason) {
    return pages_begin(files) && strcmp(pages_kit.ctl.settings_error_reason, reason) == 0 && pages_state()->has_plan == 0u &&
           pages_markers_in_status() == 0u && pages_markers_in_log() == 0u;
}

static const pages_files pages_good = {pages_plan, pages_site, pages_plan};

static void t_a_page_run_goes_through_the_whole_program(ctest_t *test) {
    CHECK(test, pages_begin_released(&pages_good));
    CHECK_EQ_U64(test, pages_state()->has_plan, 1);
    CHECK(test, pages_want());
    CHECK_EQ_U64(test, pages_state()->page_state, WORK_PAGE_STATE_LOADING);
    CHECK(test, pages_show());
    CHECK_EQ_U64(test, pages_state()->page_state, WORK_PAGE_STATE_LOOK_PAUSE);
    CHECK(test, pages_turns(30u, 100u));
    CHECK_EQ_U64(test, pages_state()->page_state, WORK_PAGE_STATE_LOOK);
    CHECK(test, pages_show());
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_last_run()->page_waits, 0);
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&pages_kit, "input-send-event"), 0);
}

static void t_the_log_holds_no_name_and_no_text(ctest_t *test) {
    static const unsigned char wiped[PAGEREAD_WANTED_MOST];
    CHECK(test, pages_begin_released(&pages_good));
    CHECK(test, pages_want());
    CHECK(test, desk_kit_has_bytes(readsim_last_question(&pages_reader), strlen(readsim_last_question(&pages_reader)), "read "));
    CHECK(test, pages_show());
    CHECK(test, desk_kit_scan_events_raw(&pages_kit, pages_plan_hash, WORK_HASH_BYTES));
    CHECK_EQ_MEM(test, pages_kit.memory.pages.reader.filled.bytes, sizeof wiped, wiped, sizeof wiped);
    CHECK_EQ_U64(test, pages_markers_in_log(), 0);
    CHECK_EQ_U64(test, pages_markers_in_status(), 0);
}

static void t_an_error_quotes_nothing(ctest_t *test) {
    static const char bad_plan[] = "deskplan local_form check_signed_in 2\nhost marker-host.test.example\nMarkerText\n";
    static const char bad_site[] = "desksite local_form 1\nMarkerReason\n";
    static const char other_site[] =
        "desksite local_form 1\nhost \"marker-host.test.example\" site \"MarkerReason\"\npath /other\nform /other stays\n";
    pages_files files = {bad_plan, pages_site, bad_plan};
    CHECK(test, pages_refused_with(&files, "bad_page_plan:2"));
    CHECK_EQ_U64(test, pages_kit.ctl.settings_error_line, 3);
    files = (pages_files){pages_plan, bad_site, pages_plan};
    CHECK(test, pages_refused_with(&files, "bad_page_site:3"));
    CHECK_EQ_U64(test, pages_kit.ctl.settings_error_line, 2);
    files = (pages_files){pages_plan, other_site, pages_plan};
    CHECK(test, pages_refused_with(&files, "page_plan_not_of_site:17"));
    files = (pages_files){pages_plan, pages_site, bad_plan};
    CHECK(test, pages_refused_with(&files, "page_plan_hash_mismatch"));
}

static void t_a_plan_is_loaded_once(ctest_t *test) {
    CHECK(test, pages_begin(&pages_good));
    uint32_t before = pages_count(WORK_PAGE_PLAN_LOADED);
    CHECK_EQ_U64(test, before, 1);
    CHECK(test, pages_turns(20u, 1000u));
    CHECK_EQ_U64(test, pages_count(WORK_PAGE_PLAN_LOADED), before);
}

static void t_a_step_without_a_control_loads_nothing(ctest_t *test) {
    static const char bare_plan[] =
        "deskplan local_form check_live 2\nhost marker-host.test.example\nstart https://marker-host.test.example/marker-path\n"
        "signed_in text \"MarkerSignedIn\"\ncontrol marker_control entry \"MarkerText\"\n"
        "screen marker_screen /marker-path marker_control\nscreen marker_bare /marker-path\n"
        "step open marker_bare 8000\nreadback marker_screen marker_control\n";
    pages_files files = {bare_plan, pages_site, bare_plan};
    CHECK(test, pages_refused_with(&files, "page_step_without_control:1"));
    CHECK(test, pages_turns(20u, 1000u));
    CHECK_EQ_U64(test, pages_count(WORK_PAGE_PLAN_LOADED), 0);
}

static void t_a_clear_is_refused_while_a_page_run_goes_on(ctest_t *test) {
    CHECK(test, pages_begin_released(&pages_good));
    CHECK(test, pages_want());
    CHECK_EQ_U64(test, pages_state()->active, 1);
    CHECK(test, pages_command(DESK_CTL_REQ_CLEAR));
    CHECK_EQ_U64(test, pages_state()->active, 1);
    CHECK_EQ_U64(test, pages_count(WORK_SITE_CLEARED), 0);
    CHECK_EQ_U64(test, pages_markers_in_status(), 0);
    CHECK(test, strstr(pages_status, "last_clear_outcome=refused") != NULL);
    CHECK(test, strstr(pages_status, "last_clear_reason=run_active") != NULL);
}

static void t_another_description_stops_the_run(ctest_t *test) {
    static const char next_site[] =
        "desksite local_form 1\nhost \"marker-host.test.example\" site \"MarkerReason two\"\npath /marker-path\n"
        "form /marker-path stays\n";
    pages_files files = {pages_plan, next_site, pages_plan};
    CHECK(test, pages_begin_released(&pages_good));
    CHECK(test, pages_want());
    CHECK_EQ_U64(test, pages_state()->active, 1);
    CHECK(test, pages_write(&files));
    pages_kit.stat_rows[0].info.mtime_sec = 2;
    CHECK(test, pages_turns(60u, 100u));
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_last_run()->page_waits, 1);
}

static bool pages_asked_nothing(void) {
    uint32_t number = 0u;
    return pages_state()->active == 0u && readsim_asked(&pages_reader, &number) == 0u && pages_count(WORK_PAGE_ASKED) == 0u;
}

static void t_a_site_is_looked_at_only_after_a_person_released_it(ctest_t *test) {
    CHECK(test, pages_begin(&pages_good));
    CHECK(test, pages_want());
    CHECK(test, pages_asked_nothing());
    CHECK_EQ_U64(test, pages_count(WORK_REJECTED), 1);
    CHECK(test, pages_command(DESK_CTL_REQ_LOOK));
    CHECK_EQ_U64(test, pages_markers_in_status(), 0);
    CHECK(test, pages_status_has("last_control_command=look\n"));
    CHECK(test, pages_status_has("last_control_outcome=released\n"));
    CHECK(test, pages_want());
    CHECK_EQ_U64(test, pages_state()->active, 1);
    CHECK(test, pages_command(DESK_CTL_REQ_NOLOOK));
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_markers_in_status(), 0);
    CHECK(test, pages_status_has("last_control_outcome=taken_back\n"));
    CHECK_EQ_U64(test, pages_count(WORK_SITE_LOOKING_SET), 2);
}

static void t_the_host_cannot_release_another_site(ctest_t *test) {
    static const char more_site[] =
        "desksite local_form 1\nhost \"marker-host.test.example\" site \"MarkerReason\"\nhost \"xtest.example\" font \"MarkerReason\"\n"
        "path /marker-path\nform /marker-path stays\n";
    pages_files files = {pages_plan, more_site, pages_plan};
    CHECK(test, pages_begin(&files));
    CHECK_EQ_U64(test, pages_state()->has_plan, 1);
    CHECK(test, pages_command(DESK_CTL_REQ_LOOK));
    CHECK_EQ_U64(test, pages_markers_in_status(), 0);
    CHECK(test, pages_status_has("last_control_outcome=refused\n"));
    CHECK(test, pages_status_has("last_control_reason=not_our_test_pages\n"));
    CHECK_EQ_U64(test, pages_count(WORK_SITE_LOOKING_SET), 0);
    CHECK(test, pages_want());
    CHECK(test, pages_asked_nothing());
}

static bool pages_not_of_site(const pages_files *files) {
    return pages_begin(files) && pages_command(DESK_CTL_REQ_LOOK) && pages_markers_in_status() == 0u &&
           pages_status_has("last_control_reason=no_page_plan_of_site\n") && pages_count(WORK_SITE_LOOKING_SET) == 0u;
}

static void t_nothing_is_released_without_a_plan_of_the_site(ctest_t *test) {
    static const char other_plan[] =
        "deskplan other_form check_signed_in 2\nhost marker-host.test.example\nstart https://marker-host.test.example/marker-path\n"
        "signed_in text \"MarkerSignedIn\"\ncontrol marker_control entry \"MarkerText\"\n"
        "screen marker_screen /marker-path marker_control\nstep open marker_screen 8000\n";
    static const char other_site[] =
        "desksite other_form 1\nhost \"marker-host.test.example\" site \"MarkerReason\"\npath /marker-path\nform /marker-path stays\n";
    pages_files files = {pages_plan, pages_site, NULL};
    CHECK(test, pages_not_of_site(&files));
    files = (pages_files){other_plan, other_site, other_plan};
    CHECK(test, pages_not_of_site(&files));
    CHECK_EQ_U64(test, pages_state()->has_plan, 1);
    CHECK(test, pages_command(DESK_CTL_REQ_NOLOOK));
    CHECK_EQ_U64(test, pages_count(WORK_SITE_LOOKING_SET), 1);
}

static void t_a_restart_ends_the_run_and_asks_nothing(ctest_t *test) {
    uint32_t number = 0u;
    CHECK(test, pages_begin_released(&pages_good));
    CHECK(test, pages_want());
    desk_kit_stop(&pages_kit);
    memset(&pages_kit.app, 0, sizeof pages_kit.app);
    readsim_reset(&pages_reader);
    CHECK(test, pages_open());
    CHECK(test, pages_turns(50u, 1000u));
    CHECK_EQ_U64(test, pages_state()->active, 0);
    CHECK_EQ_U64(test, pages_last_run()->page_waits, 1);
    CHECK_EQ_U64(test, readsim_asked(&pages_reader, &number), 0);
}

static void t_without_a_reader_no_plan_is_loaded(ctest_t *test) {
    CHECK(test, pages_begin_with(&pages_good, ""));
    CHECK(test, !pages_kit.memory.pages.ready);
    CHECK(test, strcmp(pages_kit.ctl.settings_error_reason, "page_plan_without_reader") == 0);
    CHECK_EQ_U64(test, pages_state()->has_plan, 0);
}

CTEST_SUITE("desk_root_pages",
            {"a_page_run_goes_through_the_whole_program", t_a_page_run_goes_through_the_whole_program},
            {"the_log_holds_no_name_and_no_text", t_the_log_holds_no_name_and_no_text},
            {"an_error_quotes_nothing", t_an_error_quotes_nothing},
            {"a_plan_is_loaded_once", t_a_plan_is_loaded_once},
            {"a_step_without_a_control_loads_nothing", t_a_step_without_a_control_loads_nothing},
            {"a_clear_is_refused_while_a_page_run_goes_on", t_a_clear_is_refused_while_a_page_run_goes_on},
            {"another_description_stops_the_run", t_another_description_stops_the_run},
            {"a_site_is_looked_at_only_after_a_person_released_it", t_a_site_is_looked_at_only_after_a_person_released_it},
            {"the_host_cannot_release_another_site", t_the_host_cannot_release_another_site},
            {"nothing_is_released_without_a_plan_of_the_site", t_nothing_is_released_without_a_plan_of_the_site},
            {"a_restart_ends_the_run_and_asks_nothing", t_a_restart_ends_the_run_and_asks_nothing},
            {"without_a_reader_no_plan_is_loaded", t_without_a_reader_no_plan_is_loaded})
