#ifndef TOOLS_HWWARN_HWWARN_H
#define TOOLS_HWWARN_HWWARN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/ds/fillrule/fillrule.h"
#include "lib/ds/harmrule/harmrule.h"
#include "lib/fmt/alarmline/alarmline.h"
#include "lib/fmt/hwline/hwline.h"

enum {
    HWWARN_DISKS = 2,
    HWWARN_HEATS = 3,
    HWWARN_WEARS = 16,
    HWWARN_PAGE = 8,
    HWWARN_ALARMS = HWWARN_DISKS + HWWARN_HEATS + HWWARN_WEARS,
    HWWARN_LINES_BYTES = HWWARN_ALARMS * ALARMLINE_LONGEST + 1,
    HWWARN_LOOK_BYTES = ALARMLINE_HEAD_LONGEST + HWWARN_LINES_BYTES,
    HWWARN_FILE_BYTES = 8388608,
    HWWARN_SMALL_BYTES = 65536
};

typedef enum {
    HWWARN_DONE = 0,
    HWWARN_USAGE = 1,
    HWWARN_SETTINGS = 2,
    HWWARN_OLD = 3,
    HWWARN_INPUT = 4,
    HWWARN_OUTPUT = 6
} hwwarn_code;

typedef struct hwwarn_rules {
    harmrule_heat_rule heat[HWWARN_HEATS];
    uint64_t floor[HWWARN_DISKS];
} hwwarn_rules;

typedef struct hwwarn_disk {
    fillrule state;
    fillrule_answer answer;
    uint64_t floor;
    uint64_t since_ms;
} hwwarn_disk;

typedef struct hwwarn_heat {
    harmrule_heat state;
    harmrule_verdict verdict;
    uint64_t since_ms;
} hwwarn_heat;

typedef struct hwwarn_wear {
    core_str_t label;
    harmrule_wear state;
    harmrule_answer answer;
    uint64_t at_s;
    uint64_t known_s;
    uint64_t since_ms;
} hwwarn_wear;

typedef struct hwwarn_counts {
    uint32_t used;
    uint32_t skipped;
    uint32_t ahead;
    uint32_t renamed;
    uint32_t odd_wear;
    uint32_t alarms;
    uint32_t wrong_setting;
} hwwarn_counts;

typedef struct hwwarn {
    ports_kfs_t folder;
    core_str_t settings;
    core_str_t wear_text;
    uint64_t now_ms;
    hwwarn_counts counts;
    hwwarn_rules rules;
    hwwarn_disk disks[HWWARN_DISKS];
    hwwarn_heat heats[HWWARN_HEATS];
    hwwarn_wear wears[HWWARN_WEARS];
    uint32_t wear_count;
    uint32_t machine_len;
    char machine[HWLINE_MACHINE_MAX];
    uint64_t newest_ms;
    hwline line;
    ports_kfs_dirent_t entry[HWWARN_PAGE];
    core_buf_t header;
    core_buf_t lines;
    char header_text[HWLINE_LONGEST];
    char name_text[ALARMLINE_SUBJECT_MOST + 1];
    char subject_text[ALARMLINE_SUBJECT_MOST + 1];
    char title_text[ALARMLINE_TITLE_MOST + 1];
    char words_text[ALARMLINE_WORDS_MOST + 1];
    char lines_text[HWWARN_LINES_BYTES];
    char text[HWWARN_FILE_BYTES];
} hwwarn;

hwwarn_code hwwarn_look(hwwarn *warn, core_buf_t *look);

#endif
