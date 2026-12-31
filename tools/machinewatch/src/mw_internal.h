#ifndef TOOLS_MACHINEWATCH_SRC_MW_INTERNAL_H
#define TOOLS_MACHINEWATCH_SRC_MW_INTERNAL_H

#include "lib/base/core/parse.h"
#include "tools/machinewatch/childrun.h"
#include "tools/machinewatch/machinewatch.h"
#include "tools/machinewatch/timerkit.h"

enum { MW_ANSWER_DEFAULT_S = 25, MW_SILENT_DEFAULT_S = 600, MW_QUIET_DEFAULT_S = 1800, MW_FILE_MODE = 0700 };

void mw_set_err(mw_settings *settings, const char *text);
core_str_t mw_one(const mw_settings *settings, const char *name);
double mw_one_f64(const mw_settings *settings, const char *name, double fallback);
void mw_alarm_set(mw_alarm *alarm, const char *kind, const char *subject, const char *title);
void mw_alarm_words(mw_alarm *alarm, const char *words);
bool mw_alarm_same_cause(const mw_alarm *left, const mw_alarm *right);
bool mw_add_alarm(mw_ctx *ctx, const mw_alarm *alarm);
typedef struct mw_cmd_opt {
    uint32_t skip;
    double timeout_s;
    bool err_tail;
} mw_cmd_opt;

childrun_result mw_run_cmd(const mw_row *row, const mw_cmd_opt *opt, char *out);
void mw_read_procs(mw_ctx *ctx);
void mw_check_floors(mw_ctx *ctx);
void mw_check_held(mw_ctx *ctx);
void mw_check_late(mw_ctx *ctx);
bool mw_parse_look(core_str_t text, uint64_t *at_ms, mw_alarm *out, uint32_t *count);
void mw_pick_line(const char *src, bool want_last, char *out, size_t cap);
bool mw_table_read(mw_table *table, const char *path);
int32_t mw_table_find(const mw_table *table, const char *key);
int64_t mw_table_get(const mw_table *table, const char *key, int64_t fallback);
bool mw_table_set(mw_table *table, const char *key, int64_t value);
void mw_table_remove_at(mw_table *table, uint32_t pos);
bool mw_table_write(const mw_table *table, const char *path, char *beside, size_t cap);

#endif
