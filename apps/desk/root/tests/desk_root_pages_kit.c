#include <string.h>

#include "apps/desk/root/tests/desk_root_pages_kit.h"
#include "lib/fmt/sha256/sha256.h"

typedef struct pages_tally {
    uint32_t hits;
    uint16_t kind;
} pages_tally;

const char pages_plan[] =
    "deskplan local_form check_signed_in 2\n"
    "host marker-host.test.example\n"
    "start https://marker-host.test.example/marker-path\n"
    "signed_in text \"MarkerSignedIn\"\n"
    "control marker_control entry \"MarkerText\"\n"
    "screen marker_screen /marker-path marker_control\n"
    "step open marker_screen 8000\n";

const char pages_site[] =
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

desk_root_kit pages_kit;
readsim pages_reader;
static qmp_sys pages_sys;
uint8_t pages_plan_hash[WORK_HASH_BYTES];
static char pages_config[1024];
char pages_status[DESK_CTL_STATUS_BUF_MAX];
static ports_kfs_dirent_t pages_spool[4];

static void pages_allow(uint32_t row, const char *path) {
    desk_kit_stat_entry *entry = &pages_kit.stat_rows[row];
    entry->used = 1u;
    entry->result = DESK_CTL_STAT_REGULAR;
    entry->info = (desk_ctl_stat_info){.owner_uid = DESK_KIT_LOCK_UID, .mode = 0600u, .mtime_sec = 1};
    memcpy(entry->path, path, strlen(path) + 1u);
}

bool pages_put(simfs_t *folder, const char *name, const char *text) {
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

bool pages_write(const pages_files *files) {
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

bool pages_open(void) {
    return desk_root_open_app(&pages_kit.world, &pages_kit.app, &pages_kit.memory, &pages_kit.settings) == DESK_APP_OK &&
           desk_root_open_ctl(&pages_kit.world, &pages_kit.app, &pages_kit.ctl, &pages_kit.settings) == DESK_APP_OK;
}

bool pages_turns(uint32_t count, uint64_t step_ms) {
    for (uint32_t idx = 0u; idx < count; idx++) {
        simclock_advance(&pages_kit.clock, step_ms);
        desk_kit_answer_pending(&pages_kit);
        if (desk_root_turn_ctl(&pages_kit.app, &pages_kit.ctl) != DESK_APP_OK) return false;
    }
    return true;
}

static void pages_paths(desk_root_settings *settings, const char *reader_socket) {
    settings->reader_socket = core_str_from_cstr(reader_socket);
    settings->guest_folder = core_str_from_cstr("/run/guest");
    settings->settings_full = core_str_from_cstr("/etc/desk/desk.cfg");
    settings->settings_dir = core_str_from_cstr("/etc/desk");
    settings->settings_file = core_str_from_cstr("desk.cfg");
    settings->status_dir = core_str_from_cstr("/run/desk");
    settings->status_file = core_str_from_cstr("desk.status");
    settings->spool_dir = core_str_from_cstr("/var/spool/desk");
    settings->owner_uid = DESK_KIT_LOCK_UID;
    settings->has_owner_uid = 1u;
}

static void pages_allow_all(void) {
    pages_allow(0u, "/etc/desk/desk.cfg");
    pages_allow(1u, "/etc/desk/page.plan");
    pages_allow(2u, "/etc/desk/page.site");
    pages_allow(3u, "/var/spool/desk");
    pages_kit.stat_rows[3].result = DESK_CTL_STAT_DIR;
    pages_kit.stat_rows[3].info.mode = 0700u;
}

bool pages_begin_with(const pages_files *files, const char *reader_socket) {
    memset(pages_config, 0, sizeof pages_config);
    desk_kit_reset(&pages_kit, 1800000000);
    readsim_reset(&pages_reader);
    pages_sys = readsim_sys();
    pages_kit.auto_answer_landmark = 1u;
    pages_kit.world.reader_sys = &pages_sys;
    pages_kit.world.reader_context = &pages_reader;
    pages_paths(&pages_kit.settings, reader_socket);
    pages_allow_all();
    return pages_put(&pages_kit.guest_fs, "hosts", "marker-host.test.example\n") &&
           pages_put(&pages_kit.guest_fs, "start.html", "the old page\n") && pages_write(files) && pages_open() && pages_turns(50u, 1000u);
}

bool pages_begin(const pages_files *files) {
    return pages_begin_with(files, "reader.sock");
}

bool pages_order(const desk_ctl_request_spec *spec) {
    ports_kfs_t spool = simfs_port(&pages_kit.spool_fs);
    uint32_t count = 0u;
    bool more = false;
    char full[256];
    if (!desk_ctl_write_request(spool, pages_kit.world.wall, pages_kit.world.random, spec) ||
        spool.ops->list(spool.ctx, core_str_from_cstr(""), pages_spool, 4u, &count, &more) != PORTS_KFS_OK || count != 1u ||
        !desk_ctl_join_path(pages_kit.settings.spool_dir, (core_str_t){pages_spool[0].name, pages_spool[0].name_len}, full)) return false;
    pages_allow(4u, full);
    return pages_turns(4u, 1000u);
}

bool pages_command(uint8_t kind) {
    desk_ctl_request_spec spec = {.site_name = core_str_from_cstr("local_form"), .kind = kind};
    return pages_order(&spec);
}

bool pages_begin_released(const pages_files *files) {
    return pages_begin(files) && pages_command(DESK_CTL_REQ_LOOK);
}

const page_run_state *pages_state(void) {
    uint16_t selector = evhost_selector(&pages_kit.app.host, DESK_APP_SYSTEM, "work.page_run");
    return desk_app_selector_state(&pages_kit.app, selector, NULL);
}

const run_state *pages_last_run(void) {
    return desk_app_selector_state(&pages_kit.app, pages_kit.app.sel_run, NULL);
}

bool pages_want_content(uint8_t content) {
    work_run_wanted wanted = {.site_id = 1u};
    memset(wanted.content_hash, content, WORK_HASH_BYTES);
    desk_kit_fill_bytes(wanted.job_id, WORK_JOB_ID_BYTES, 1u);
    desk_kit_fill_bytes(wanted.pub_id, WORK_PUB_ID_BYTES, 2u);
    memcpy(wanted.playbook_hash, pages_plan_hash, WORK_HASH_BYTES);
    return desk_app_push_input(&pages_kit.app, WORK_RUN_WANTED, &wanted, sizeof wanted) == DESK_APP_OK && pages_turns(2u, 20u);
}

bool pages_want(void) {
    return pages_want_content(0u);
}

bool pages_answer(const char *point, const char *page) {
    char head[64];
    core_buf_t out;
    uint32_t number = 0u;
    if (readsim_asked(&pages_reader, &number) == 0u || !core_buf_init(&out, head, sizeof head)) return false;
    core_buf_put_str(&out, core_str_from_cstr("{\"page\":2,\"ask\":"));
    core_buf_put_u64(&out, number);
    core_buf_put_str(&out, core_str_from_cstr(point));
    return readsim_say(&pages_reader, head, core_buf_len(&out)) && readsim_say_text(&pages_reader, page) &&
           pages_turns(4u, 20u);
}

bool pages_show(void) {
    return pages_answer("", pages_good_page);
}

static bool pages_visit(void *context, const rawfile_record *record) {
    pages_tally *tally = context;
    tally->hits += record->type == RAWFILE_EVENT && record->head.kind == tally->kind ? 1u : 0u;
    return true;
}

uint32_t pages_count(uint16_t kind) {
    pages_tally tally = {.kind = kind};
    return evhost_scan(&pages_kit.app.host, pages_visit, &tally) == EVHOST_OK ? tally.hits : UINT32_MAX;
}

uint32_t pages_markers_in_log(void) {
    uint32_t found = 0u;
    for (uint32_t idx = 0u; idx < sizeof pages_markers / sizeof pages_markers[0]; idx++) {
        found += desk_kit_scan_events_for(&pages_kit, pages_markers[idx]) ? 1u : 0u;
    }
    return found + (desk_kit_scan_events_for(&pages_kit, "local_form") ? 1u : 0u);
}

bool pages_status_has(const char *line) {
    return strstr(pages_status, line) != NULL;
}

uint32_t pages_markers_in_status(void) {
    ports_kfs_t port = simfs_port(&pages_kit.status_fs);
    size_t len = 0u;
    uint32_t found = 0u;
    if (port.ops->read_all(port.ctx, core_str_from_cstr("desk.status"), pages_status, sizeof pages_status, &len) != PORTS_KFS_OK) return 99u;
    for (uint32_t idx = 0u; idx < sizeof pages_markers / sizeof pages_markers[0]; idx++) {
        found += desk_kit_has_bytes(pages_status, len, pages_markers[idx]) ? 1u : 0u;
    }
    return found;
}

const pages_files pages_good = {pages_plan, pages_site, pages_plan};

static const char pages_start_link[] =
    ",\"url\":\"file:///config/start.html\",\"items\":1}\n"
    "{\"role\":\"link\",\"name\":\"Open the job page\",\"box\":[10,60,120,20],\"enabled\":true,"
    "\"to\":\"https://marker-host.test.example/marker-path\"";

static bool pages_show_start(uint32_t number) {
    char head[64];
    core_buf_t out;
    bool with_point = strstr(readsim_last_question(&pages_reader), " at ") != NULL;
    if (!core_buf_init(&out, head, sizeof head)) return false;
    core_buf_put_str(&out, core_str_from_cstr("{\"page\":2,\"ask\":"));
    core_buf_put_u64(&out, number);
    core_buf_put_str(&out, core_str_from_cstr(with_point ? ",\"at\":[70,70]" : ""));
    return readsim_say(&pages_reader, head, core_buf_len(&out)) && readsim_say_text(&pages_reader, pages_start_link) &&
           readsim_say_text(&pages_reader, with_point ? ",\"hit\":true}\n{\"end\":1}\n" : "}\n{\"end\":1}\n");
}

static bool pages_asks_for_the_link(void) {
    uint8_t state = pages_state()->page_state;
    return state == WORK_PAGE_STATE_START_FIND || state == WORK_PAGE_STATE_START_LOOK || state == WORK_PAGE_STATE_START_LOOK_AGAIN;
}

bool pages_until(uint8_t page_state) {
    uint32_t answered = 0u;
    for (uint32_t turn = 0u; turn < PAGES_TURNS_MOST && pages_state()->page_state != page_state; turn++) {
        uint32_t number = 0u;
        if (pages_asks_for_the_link() && readsim_asked(&pages_reader, &number) != 0u && number != answered) {
            answered = number;
            if (!pages_show_start(number)) return false;
        }
        if (!pages_turns(1u, 100u)) return false;
    }
    return pages_state()->page_state == page_state;
}

size_t pages_sent(void) {
    return qmpsim_recorded(&pages_kit.qmp).len;
}

bool pages_next_input(size_t *place, const char *part) {
    static const char order[] = "\"input-send-event\"";
    core_str_t sent = qmpsim_recorded(&pages_kit.qmp);
    while (*place < sent.len) {
        const char *line = sent.ptr + *place;
        const char *end = memchr(line, '\n', sent.len - *place);
        size_t len = end == NULL ? sent.len - *place : (size_t)(end - line) + 1u;
        *place += len;
        if (desk_kit_has_bytes(line, len, order)) return desk_kit_has_bytes(line, len, part);
    }
    return false;
}

bool pages_no_more_input(size_t place) {
    static const char order[] = "\"input-send-event\"";
    core_str_t sent = qmpsim_recorded(&pages_kit.qmp);
    return !desk_kit_has_bytes(sent.ptr + place, sent.len - place, order);
}

bool pages_all_released(size_t *place) {
    static const char *const ups[] = {
        "\"data\":\"alt\"},\"down\":false", "\"data\":\"home\"},\"down\":false", "\"data\":\"shift\"},\"down\":false",
        "\"data\":\"ctrl\"},\"down\":false", "\"data\":\"alt_r\"},\"down\":false", "\"button\":\"left\",\"down\":false",
    };
    for (uint32_t idx = 0u; idx < sizeof ups / sizeof ups[0]; idx++) {
        if (!pages_next_input(place, ups[idx])) return false;
    }
    return true;
}

bool pages_restart(void) {
    desk_kit_stop(&pages_kit);
    memset(&pages_kit.app, 0, sizeof pages_kit.app);
    readsim_reset(&pages_reader);
    return pages_open();
}
