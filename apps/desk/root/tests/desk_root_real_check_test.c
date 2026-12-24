#include <string.h>

#include "apps/desk/root/tests/desk_root_kit.h"
#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"

enum { REAL_CROP_BYTES = 12, REAL_HEX = 64, REAL_TURNS = 90 };

typedef struct real_colour {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} real_colour;

static desk_root_kit real_kit;
static char real_book[2048];
static char real_settings[1024];

static const real_colour real_shown = {0x12u, 0x34u, 0x56u};
static const real_colour real_other = {0x92u, 0x34u, 0x56u};

static const char real_book_head[] =
    "playbook real_check 1 1280 800\n"
    "host form.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control send_btn 10,20,30,40 none none Send\n"
    "screen home_screen\n"
    "check home_screen crop 1,1,2,2 ";

static const char real_book_tail[] =
    " 2 24\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "step 1 wait home_screen home_screen 2000\n"
    "step 2 move send_btn home_screen 2000\n"
    "step 3 click send_btn home_screen 2000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 3 send_btn submit_ready\n"
    "readback home_screen readback_outcome 1000\n";

static bool real_put(simfs_t *folder, const char *name, core_str_t bytes) {
    ports_kfs_t port = simfs_port(folder);
    return port.ops->replace(port.ctx, core_str_from_cstr(name), bytes.ptr, bytes.len, 0600u) == PORTS_KFS_OK;
}

static bool real_hex(const void *bytes, size_t len, char hex[REAL_HEX + 1]) {
    uint8_t digest[SHA256_BYTES];
    memset(hex, 0, REAL_HEX + 1u);
    if (!sha256_of(bytes, len, digest)) return false;
    desk_ctl_hex_lower(digest, sizeof digest, hex);
    return true;
}

static bool real_put_crop(const real_colour *colour, char hex[REAL_HEX + 1]) {
    uint8_t pixels[REAL_CROP_BYTES];
    for (uint32_t offset = 0u; offset < REAL_CROP_BYTES; offset += 3u) memcpy(pixels + offset, colour, 3u);
    return real_hex(pixels, sizeof pixels, hex) && real_put(&real_kit.blob_fs, hex, (core_str_t){(const char *)pixels, sizeof pixels});
}

static bool real_put_book(const real_colour *colour, char hex[REAL_HEX + 1]) {
    core_buf_t out;
    char crop[REAL_HEX + 1];
    if (!real_put_crop(colour, crop) || !core_buf_init(&out, real_book, sizeof real_book)) return false;
    core_buf_put_str(&out, core_str_from_cstr(real_book_head));
    core_buf_put_str(&out, core_str_from_cstr(crop));
    core_buf_put_str(&out, core_str_from_cstr(real_book_tail));
    return !core_buf_overflow(&out) && real_hex(real_book, core_buf_len(&out), hex) &&
           real_put(&real_kit.settings_fs, "real.pb", core_buf_str(&out));
}

static bool real_put_settings(const char *hex) {
    core_buf_t out;
    if (!core_buf_init(&out, real_settings, sizeof real_settings)) return false;
    core_buf_put_str(&out, core_str_from_cstr("site 1 site_alpha\nsite_rest 3600 0 0\nconsole_settings 10 0\ninput_caps 64 5 2\n"
                                              "input_frame 1280 800\ninput_seed 42\nscreen_size 1280 800\nplaybook real.pb "));
    core_buf_put_str(&out, core_str_from_cstr(hex));
    core_buf_put_str(&out, core_str_from_cstr("\nconsole_landmark 1 "));
    core_buf_put_str(&out, core_str_from_cstr(hex));
    core_buf_put_str(&out, core_str_from_cstr(" 1\n"));
    return !core_buf_overflow(&out) && real_put(&real_kit.settings_fs, "desk.cfg", core_buf_str(&out));
}

static void real_allow(uint32_t row, const char *path) {
    desk_kit_stat_entry *entry = &real_kit.stat_rows[row];
    entry->used = 1u;
    entry->result = DESK_CTL_STAT_REGULAR;
    entry->info = (desk_ctl_stat_info){.owner_uid = DESK_KIT_LOCK_UID, .mode = 0600u, .mtime_sec = 1};
    memcpy(entry->path, path, strlen(path) + 1u);
}

static void real_places(void) {
    desk_kit_reset(&real_kit, 1800000000);
    real_kit.settings.settings_full = core_str_from_cstr("/etc/desk/desk.cfg");
    real_kit.settings.settings_dir = core_str_from_cstr("/etc/desk");
    real_kit.settings.settings_file = core_str_from_cstr("desk.cfg");
    real_kit.settings.status_dir = core_str_from_cstr("/run/desk");
    real_kit.settings.status_file = core_str_from_cstr("desk.status");
    real_kit.settings.owner_uid = DESK_KIT_LOCK_UID;
    real_kit.settings.has_owner_uid = 1u;
    real_allow(0u, "/etc/desk/desk.cfg");
    real_allow(1u, "/etc/desk/real.pb");
}

static bool real_begin(const real_colour *colour) {
    char hex[REAL_HEX + 1];
    real_places();
    if (!real_put_book(colour, hex) || !real_put_settings(hex) || !desk_kit_start(&real_kit)) return false;
    if (desk_root_open_ctl(&real_kit.world, &real_kit.app, &real_kit.ctl, &real_kit.settings) != DESK_APP_OK) return false;
    desk_kit_show_one_colour(&real_kit);
    desk_kit_bring_qmp_up(&real_kit);
    return true;
}

static bool real_turns(void) {
    for (uint32_t turn = 0u; turn < REAL_TURNS && desk_app_host_locked(&real_kit.app); turn++) {
        simclock_advance(&real_kit.clock, 1000u);
        desk_app_rc done = desk_root_turn_ctl(&real_kit.app, &real_kit.ctl);
        if (done != DESK_APP_OK && done != DESK_APP_E_LOW_SPACE) return false;
    }
    return true;
}

static void t_the_right_picture_opens_the_console_by_itself(ctest_t *test) {
    CHECK(test, real_begin(&real_shown));
    CHECK(test, desk_app_host_locked(&real_kit.app));
    CHECK(test, real_turns());
    CHECK_EQ_STR(test, real_kit.ctl.settings_error_reason, "");
    CHECK(test, desk_kit_count_qmp_substr(&real_kit, "\"screendump\"") >= 1u);
    CHECK(test, !desk_app_host_locked(&real_kit.app));
    CHECK_EQ_U64(test, real_kit.verifier_calls, 0);
}

static void t_another_picture_keeps_it_locked(ctest_t *test) {
    CHECK(test, real_begin(&real_other));
    CHECK(test, real_turns());
    CHECK_EQ_STR(test, real_kit.ctl.settings_error_reason, "");
    CHECK(test, desk_kit_count_qmp_substr(&real_kit, "\"screendump\"") >= 1u);
    CHECK(test, desk_app_host_locked(&real_kit.app));
    CHECK_EQ_U64(test, desk_kit_count_qmp_substr(&real_kit, "input-send-event"), 0);
    CHECK_EQ_U64(test, real_kit.verifier_calls, 0);
}

CTEST_SUITE("desk_root_real_check",
            {"the_right_picture_opens_the_console_by_itself", t_the_right_picture_opens_the_console_by_itself},
            {"another_picture_keeps_it_locked", t_another_picture_keeps_it_locked})
