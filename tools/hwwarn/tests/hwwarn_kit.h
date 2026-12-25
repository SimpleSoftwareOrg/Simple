#ifndef TOOLS_HWWARN_TESTS_HWWARN_KIT_H
#define TOOLS_HWWARN_TESTS_HWWARN_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/sim/simfs/simfs.h"
#include "tools/hwwarn/hwwarn.h"

enum {
    HWWARN_KIT_SECOND_MS = 1000,
    HWWARN_KIT_MINUTE_MS = 60000,
    HWWARN_KIT_MINUTES = 420,
    HWWARN_KIT_CALM_FREE_KIB = 700000000,
    HWWARN_KIT_FALL_BASE_KIB = 400000000,
    HWWARN_KIT_FALL_STEP_KIB = 1000000,
    HWWARN_KIT_DISK_SIZE_KIB = 976562500,
    HWWARN_KIT_CPU_HEAT = 60,
    HWWARN_KIT_DISK_HEAT = 40
};

static const uint64_t HWWARN_KIT_NOW_MS = UINT64_C(1800000000000);

extern hwwarn hwwarn_kit_warn;
extern char hwwarn_kit_look_text[HWWARN_LOOK_BYTES];
extern const char *const hwwarn_kit_first_file;
extern const char *const hwwarn_kit_usual_wear;

void hwwarn_kit_reset(const char *wear_text);
void hwwarn_kit_reset_plain(const char *wear_text);
void hwwarn_kit_set_file(const char *name);
void hwwarn_kit_header(void);
void hwwarn_kit_header_text(const char *text);
void hwwarn_kit_raw(const char *text);
void hwwarn_kit_raw_len(const char *text, size_t length);
void hwwarn_kit_put_file(const char *name, const char *text);
void hwwarn_kit_put_huge(void);
void hwwarn_kit_minute(int64_t ago, int64_t free_kib);
void hwwarn_kit_minute_heat(int64_t ago, int64_t cpu_heat, int64_t disk_heat);
void hwwarn_kit_minute_machine(int64_t ago, const char *machine, int64_t free_kib);
void hwwarn_kit_series(int64_t first_ago, int64_t last_ago, int64_t free_kib);
void hwwarn_kit_falling(int64_t first_ago, int64_t last_ago, int64_t extra_kib);
void hwwarn_kit_die(void);
hwwarn_code hwwarn_kit_run(core_buf_t *look);
core_str_t hwwarn_kit_line(hwline_fold fold, int64_t ago, const char *machine, int64_t free_kib);
core_str_t hwwarn_kit_header_str(void);
void hwwarn_kit_format_name(int64_t ago, char *into, size_t capacity);

#endif
