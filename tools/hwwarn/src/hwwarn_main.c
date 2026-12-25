#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/hwmeter/hwsys.h"
#include "tools/hwwarn/hwwarn.h"

enum { WORDS_LEAST = 3, WORDS_MOST = 4 };

static posix_clock_t main_clock;
static posix_fs_t main_folder;
static hwwarn main_warn;
static char main_settings[HWWARN_SMALL_BYTES];
static char main_wear[HWWARN_SMALL_BYTES];
static char main_look[HWWARN_LOOK_BYTES];

static bool load(const char *path, char *into, core_str_t *text) {
    int64_t length = hwsys_reading.read_text(NULL, path, into, HWWARN_SMALL_BYTES);
    if (length < 0 || length >= HWWARN_SMALL_BYTES) return false;
    *text = (core_str_t){into, (size_t)length};
    return true;
}

static int refuse(hwwarn_code code, const char *reason) {
    (void)fprintf(stderr, "hwwarn: %s\n", reason);
    return (int)code;
}

static int finish(hwwarn_code code, const core_buf_t *look) {
    const hwwarn_counts *counts = &main_warn.counts;
    (void)fprintf(stderr, "hwwarn: lines %u, skipped %u, ahead %u, renamed %u, odd wear %u, alarms %u\n", counts->used, counts->skipped,
                  counts->ahead, counts->renamed, counts->odd_wear, counts->alarms);
    if (code == HWWARN_SETTINGS) (void)fprintf(stderr, "hwwarn: settings line %u is wrong\n", counts->wrong_setting);
    if (code == HWWARN_OLD) return refuse(code, "no line of the last five minutes, so no look");
    if (code != HWWARN_DONE) return refuse(code, "no look");
    return hwsys_running.write(NULL, core_buf_str(look)) ? HWWARN_DONE : HWWARN_OUTPUT;
}

static bool read_clock(hwloop_now *now) {
    return posix_clock_init_real(&main_clock) && hwsys_running.now(&main_clock, now) && now->utc_ms >= 0;
}

int main(int count, char **arguments) {
    hwloop_now now;
    core_buf_t look;
    if (count < WORDS_LEAST || count > WORDS_MOST) return refuse(HWWARN_USAGE, "usage: hwwarn LINES WEAR [SETTINGS]");
    if (!read_clock(&now)) return refuse(HWWARN_OUTPUT, "no clock");
    if (!hwsys_open_folder(&main_folder, arguments[1], &main_warn.folder)) return refuse(HWWARN_INPUT, "LINES is a folder that exists");
    if (count == WORDS_MOST && !load(arguments[3], main_settings, &main_warn.settings)) {
        return refuse(HWWARN_SETTINGS, "SETTINGS cannot be read");
    }
    if (!load(arguments[2], main_wear, &main_warn.wear_text)) main_warn.wear_text = (core_str_t){NULL, 0};
    main_warn.now_ms = (uint64_t)now.utc_ms;
    (void)core_buf_init(&look, main_look, sizeof main_look);
    return finish(hwwarn_look(&main_warn, &look), &look);
}
