#ifndef TOOLS_MACHINEWATCH_MACHINEWATCH_H
#define TOOLS_MACHINEWATCH_MACHINEWATCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/alarmline/alarmline.h"

enum {
    MW_DONE = 0,
    MW_FAILED = 1,
    MW_USAGE = 2,
    MW_LOCKED = 3,
    MW_MAX_ROWS = 2048,
    MW_MAX_WORDS = 32,
    MW_WORD_ROOM = 4096,
    MW_PATH_ROOM = 1024,
    MW_ERR_ROOM = 512,
    MW_TEXT_ROOM = 524288,
    MW_MAX_ALARMS = 256,
    MW_MAX_PROCS = 32768,
    MW_MAX_HELD = 65536,
    MW_MAX_TABLE = 65536,
    MW_TABLE_SLOTS = 131072,
    MW_TABLE_KEY = 256,
    MW_LOOK_ROOM = 262144,
    MW_PROC_NAMES = 3,
    MW_COMM_ROOM = 128
};

typedef struct mw_row {
    core_str_t name;
    core_str_t args[MW_MAX_WORDS];
    uint32_t arg_count;
} mw_row;

typedef struct mw_settings {
    mw_row rows[MW_MAX_ROWS];
    uint32_t row_count;
    char storage[MW_TEXT_ROOM];
    size_t storage_used;
    char state_dir[MW_PATH_ROOM];
    char error[MW_ERR_ROOM];
} mw_settings;

typedef struct mw_alarm {
    char kind[ALARMLINE_NAME_MOST + 1];
    char subject[ALARMLINE_SUBJECT_MOST + 1];
    char title[ALARMLINE_TITLE_MOST + 1];
    char words[ALARMLINE_WORDS_MOST + 1];
    uint64_t since_ms;
    char until[ALARMLINE_SUBJECT_MOST + 1];
} mw_alarm;

typedef struct mw_proc {
    int64_t pid;
    char comm[MW_COMM_ROOM];
    char names[MW_PROC_NAMES][MW_COMM_ROOM];
    uint32_t name_count;
    double spent_s;
    double age_s;
} mw_proc;

typedef struct mw_dev_ino {
    uint64_t dev;
    uint64_t ino;
} mw_dev_ino;

typedef struct mw_table_entry {
    char key[MW_TABLE_KEY];
    int64_t value;
} mw_table_entry;

typedef struct mw_table {
    mw_table_entry entries[MW_MAX_TABLE];
    int32_t slots[MW_TABLE_SLOTS];
    uint32_t count;
    uint32_t tombstones;
    bool overflow;
    bool key_too_long;
} mw_table;

typedef struct mw_ctx {
    mw_settings settings;
    mw_proc procs[MW_MAX_PROCS];
    uint32_t proc_count;
    bool procs_overflow;
    mw_dev_ino seen_held[MW_MAX_HELD];
    uint32_t held_count;
    mw_alarm alarms[MW_MAX_ALARMS + 1];
    uint32_t alarm_count;
    mw_table seen_tab;
    mw_table open_tab;
    mw_table told_tab;
    mw_alarm cur_alarms[MW_MAX_ALARMS];
    uint32_t cur_count;
    bool cur_whole;
    char look_buf[MW_LOOK_ROOM];
    char cmd_buf[MW_LOOK_ROOM];
    char proc_root[MW_PATH_ROOM];
    int64_t now_ms;
    double now_s;
} mw_ctx;

bool mw_settings_load(mw_settings *settings, const char *path);
int32_t mw_run_look(mw_ctx *ctx);
int32_t mw_run_tell(mw_ctx *ctx);
int32_t mw_run_gather(mw_ctx *ctx);
void mw_spoken(double seconds, char *out, size_t cap);
void mw_clean_utf8(const char *src, char *out, size_t most_bytes);

#endif
