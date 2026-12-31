#include "tools/machinewatch/src/mw_internal.h"
#include "tools/machinewatch/timerutil.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "lib/io/posix_flock/posix_flock.h"
#include "lib/io/posix_fs/posix_fs.h"

static pflock gather_lock;
static char cause_key_buf[MW_TABLE_KEY];
static char gather_stamp[TIMERUTIL_STAMP_BYTES];
static char gather_line[ALARMLINE_LONGEST + 128];

typedef struct mw_log_sink {
    int32_t desc;
    bool failed;
} mw_log_sink;

static bool key_pair(const char *mach, const char *tag, char *out) {
    int32_t len = snprintf(out, MW_TABLE_KEY, "%s\t%s", mach, tag);
    return len >= 0 && (size_t)len < MW_TABLE_KEY;
}

static bool key_cause(const char *mach, const mw_alarm *alarm, char *out) {
    int32_t len = snprintf(out, MW_TABLE_KEY, "%s\t%s\t%s", mach, alarm->kind, alarm->subject);
    return len >= 0 && (size_t)len < MW_TABLE_KEY;
}

static void log_put(mw_log_sink *sink, const char *text) {
    if (!sink->failed && !tk_write_all(sink->desc, text, strlen(text))) sink->failed = true;
}

static bool has_too_many(const mw_alarm *alarms, uint32_t count) {
    for (uint32_t idx = 0u; idx < count; idx++) {
        if (strcmp(alarms[idx].kind, "too-many") == 0) return true;
    }
    return false;
}

static uint64_t parse_machine_look(mw_ctx *ctx, const mw_row *row, char *why) {
    mw_cmd_opt opt = {1u, mw_one_f64(&ctx->settings, "answer", MW_ANSWER_DEFAULT_S), true};
    childrun_result ran = mw_run_cmd(row, &opt, ctx->cmd_buf);
    uint64_t looked = 0u;
    uint32_t count = 0u;
    ctx->cur_count = 0u;
    if (!ran.started || ran.timed_out || ran.code != 0) {
        mw_pick_line(ctx->cmd_buf, true, why, ALARMLINE_WORDS_MOST + 1u);
        if (why[0] == '\0') (void)snprintf(why, ALARMLINE_WORDS_MOST + 1u, "exit code %d", (int)ran.code);
        return 0u;
    }
    if (!mw_parse_look((core_str_t){ctx->cmd_buf, ran.len}, &looked, ctx->cur_alarms, &count)) {
        (void)snprintf(why, ALARMLINE_WORDS_MOST + 1u, "this is no list of alarms");
        return 0u;
    }
    (void)snprintf(why, ALARMLINE_WORDS_MOST + 1u, "its last list is old");
    ctx->cur_count = count;
    return looked;
}

static void record_silent(mw_ctx *ctx, const char *name, int64_t age_ms, const char *why) {
    static char age_txt[64];
    mw_spoken((double)age_ms / 1000.0, age_txt, sizeof age_txt);
    int32_t plen = snprintf(gather_line, sizeof gather_line, "for %s: ", age_txt);
    size_t room = plen > 0 && (size_t)plen < ALARMLINE_WORDS_MOST ? ALARMLINE_WORDS_MOST - (size_t)plen : 0u;
    size_t wlen = strlen(why);
    const char *tail = wlen > room ? why + (wlen - room) : why;
    if (plen > 0) (void)snprintf(gather_line + plen, sizeof gather_line - (size_t)plen, "%s", tail);
    mw_alarm_set(&ctx->cur_alarms[0], "machine-silent", name, "A machine is silent");
    mw_alarm_words(&ctx->cur_alarms[0], gather_line);
    ctx->cur_count = 1u;
}

static void hear_one(mw_ctx *ctx, const mw_row *row, double silent_ms) {
    static char seen_key[MW_TABLE_KEY];
    static char list_key[MW_TABLE_KEY];
    static char why[ALARMLINE_WORDS_MOST + 1];
    const char *name = row->args[0].ptr;
    uint64_t looked = parse_machine_look(ctx, row, why);
    if (!key_pair(name, "seen", seen_key) || !key_pair(name, "list", list_key)) {
        ctx->seen_tab.key_too_long = true;
        return;
    }
    if (mw_table_find(&ctx->seen_tab, seen_key) < 0 ||
        (looked != 0u && (int64_t)looked != mw_table_get(&ctx->seen_tab, list_key, -1))) {
        (void)mw_table_set(&ctx->seen_tab, seen_key, ctx->now_ms);
        (void)mw_table_set(&ctx->seen_tab, list_key, (int64_t)looked);
    }
    int64_t age_ms = ctx->now_ms - mw_table_get(&ctx->seen_tab, seen_key, ctx->now_ms);
    ctx->cur_whole = looked > 0u && (double)age_ms <= silent_ms && !has_too_many(ctx->cur_alarms, ctx->cur_count);
    if ((double)age_ms > silent_ms) record_silent(ctx, name, age_ms, why);
}

static bool entry_still_open(const mw_ctx *ctx, const char *name, const char *entry_key) {
    for (uint32_t pos = 0u; pos < ctx->cur_count; pos++) {
        if (key_cause(name, &ctx->cur_alarms[pos], cause_key_buf) && strcmp(cause_key_buf, entry_key) == 0) return true;
    }
    return false;
}

static void emit_over_entry(mw_log_sink *log, const char *name, const char *entry_key, int64_t age_ms) {
    static char kind_buf[ALARMLINE_NAME_MOST + 1];
    static char age_txt[64];
    size_t nlen = strlen(name);
    if (strlen(entry_key) <= nlen + 1u) return;
    const char *kind = entry_key + nlen + 1u;
    const char *subj = strchr(kind, '\t');
    if (subj == NULL) return;
    size_t klen = (size_t)(subj - kind) < ALARMLINE_NAME_MOST ? (size_t)(subj - kind) : ALARMLINE_NAME_MOST;
    memcpy(kind_buf, kind, klen);
    kind_buf[klen] = '\0';
    mw_spoken((double)age_ms / 1000.0, age_txt, sizeof age_txt);
    (void)snprintf(gather_line, sizeof gather_line, "%s\t%s\tover\t%s\t%s\tafter %s\n", gather_stamp, name, kind_buf, subj + 1, age_txt);
    log_put(log, gather_line);
}

static void emit_over_for_machine(mw_ctx *ctx, const char *name, mw_log_sink *log) {
    size_t nlen = strlen(name);
    for (uint32_t idx = 0u; idx < ctx->open_tab.count;) {
        const char *entry_key = ctx->open_tab.entries[idx].key;
        if (strncmp(entry_key, name, nlen) != 0 || entry_key[nlen] != '\t' || entry_still_open(ctx, name, entry_key)) {
            idx++;
            continue;
        }
        emit_over_entry(log, name, entry_key, ctx->now_ms - ctx->open_tab.entries[idx].value);
        mw_table_remove_at(&ctx->open_tab, idx);
    }
}

static bool need_leading_nl(int32_t dst, off_t orig, off_t plen) {
    char last = '\n';
    if (plen <= 0 || orig <= 0) return false;
    return lseek(dst, orig - 1, SEEK_SET) == orig - 1 && read(dst, &last, 1u) == 1 && last != '\n';
}

static bool append_src_to_log(int32_t src, const char *log_path, off_t plen) {
    int32_t dst = open(log_path, O_RDWR | O_CREAT, 0600);
    if (dst < 0) return false;
    off_t orig = lseek(dst, 0, SEEK_END);
    bool good = orig >= 0 && (!need_leading_nl(dst, orig, plen) || tk_write_all(dst, "\n", 1u)) &&
                (plen == 0 || tk_copy_fd(src, dst, 0u, false));
    if (!good && orig >= 0) (void)posix_fs_sys_libc.ftruncate(NULL, dst, (uint64_t)orig);
    return close(dst) == 0 && good;
}

static bool open_one_alarm(mw_ctx *ctx, const char *name, const mw_alarm *alarm, mw_log_sink *log) {
    double quiet_ms = mw_one_f64(&ctx->settings, "quiet", MW_QUIET_DEFAULT_S) * 1000.0;
    if (!key_cause(name, alarm, cause_key_buf)) {
        ctx->open_tab.key_too_long = true;
        return false;
    }
    if (mw_table_find(&ctx->open_tab, cause_key_buf) < 0 &&
        (double)(ctx->now_ms - mw_table_get(&ctx->told_tab, cause_key_buf, 0)) >= quiet_ms) {
        (void)mw_table_set(&ctx->open_tab, cause_key_buf, ctx->now_ms);
        (void)mw_table_set(&ctx->told_tab, cause_key_buf, ctx->now_ms);
        const char *sep = alarm->words[0] != '\0' ? ": " : "";
        (void)snprintf(gather_line, sizeof gather_line, "%s\t%s\topen\t%s\t%s\t%s%s%s\n",
                       gather_stamp, name, alarm->kind, alarm->subject, alarm->title, sep, alarm->words);
        log_put(log, gather_line);
    }
    return true;
}

static bool stage_one(const mw_table *tab, const char *dir, const char *name, char *next_path) {
    static char full[MW_PATH_ROOM];
    return tk_join_path(dir, name, full, sizeof full) && mw_table_write(tab, full, next_path, MW_PATH_ROOM);
}

static bool commit_one(const char *dir, const char *name, const char *next_path) {
    static char full[MW_PATH_ROOM];
    return tk_join_path(dir, name, full, sizeof full) && rename(next_path, full) == 0;
}

static bool append_pending_log(const char *pending_path, const char *log_path) {
    int32_t src = open(pending_path, O_RDONLY);
    if (src < 0) return false;
    off_t plen = lseek(src, 0, SEEK_END);
    bool app_ok = plen >= 0 && lseek(src, 0, SEEK_SET) == 0 && append_src_to_log(src, log_path, plen);
    (void)close(src);
    return app_ok;
}

static bool stage_and_commit(const mw_ctx *ctx, const char *pending_path, const char *log_path) {
    static char seen_next[MW_PATH_ROOM];
    static char open_next[MW_PATH_ROOM];
    static char told_next[MW_PATH_ROOM];
    const char *dir = ctx->settings.state_dir;
    if (!stage_one(&ctx->seen_tab, dir, "seen", seen_next) || !stage_one(&ctx->open_tab, dir, "open", open_next) ||
        !stage_one(&ctx->told_tab, dir, "told", told_next)) return false;
    return append_pending_log(pending_path, log_path) && commit_one(dir, "seen", seen_next) &&
           commit_one(dir, "open", open_next) && commit_one(dir, "told", told_next);
}

static bool load_gather_tables(mw_ctx *ctx) {
    static char path[MW_PATH_ROOM];
    (void)tk_join_path(ctx->settings.state_dir, "seen", path, sizeof path);
    bool good = mw_table_read(&ctx->seen_tab, path);
    (void)tk_join_path(ctx->settings.state_dir, "open", path, sizeof path);
    good = mw_table_read(&ctx->open_tab, path) && good;
    (void)tk_join_path(ctx->settings.state_dir, "told", path, sizeof path);
    return mw_table_read(&ctx->told_tab, path) && good;
}

static bool table_problem(const mw_ctx *ctx, bool *too_long) {
    *too_long = ctx->seen_tab.key_too_long || ctx->open_tab.key_too_long || ctx->told_tab.key_too_long;
    return *too_long || ctx->seen_tab.overflow || ctx->open_tab.overflow || ctx->told_tab.overflow;
}

static void process_machine(mw_ctx *ctx, const mw_row *row, mw_log_sink *log) {
    (void)timerutil_format_utc(ctx->now_ms / 1000, gather_stamp);
    hear_one(ctx, row, mw_one_f64(&ctx->settings, "silent", MW_SILENT_DEFAULT_S) * 1000.0);
    if (ctx->seen_tab.key_too_long) return;
    const char *name = row->args[0].ptr;
    for (uint32_t aidx = 0u; aidx < ctx->cur_count; aidx++) {
        if (!open_one_alarm(ctx, name, &ctx->cur_alarms[aidx], log)) return;
    }
    if (ctx->cur_whole) emit_over_for_machine(ctx, name, log);
}

static bool gather_all(mw_ctx *ctx, mw_log_sink *sink) {
    bool too_long = false;
    double quiet_ms = mw_one_f64(&ctx->settings, "quiet", MW_QUIET_DEFAULT_S) * 1000.0;
    for (uint32_t ridx = 0u; ridx < ctx->settings.row_count; ridx++) {
        if (core_str_eq(ctx->settings.rows[ridx].name, core_str_from_cstr("from"))) process_machine(ctx, &ctx->settings.rows[ridx], sink);
    }
    for (uint32_t tidx = 0u; tidx < ctx->told_tab.count;) {
        if (mw_table_find(&ctx->open_tab, ctx->told_tab.entries[tidx].key) < 0 &&
            (double)(ctx->now_ms - ctx->told_tab.entries[tidx].value) >= quiet_ms) mw_table_remove_at(&ctx->told_tab, tidx);
        else tidx++;
    }
    return !sink->failed && close(sink->desc) == 0 && !table_problem(ctx, &too_long);
}

static int32_t run_gather_locked(mw_ctx *ctx, const char *log_path) {
    static char pending_path[MW_PATH_ROOM];
    mw_log_sink sink = {-1, false};
    bool too_long = false;
    if (!load_gather_tables(ctx) || !tk_join_path(ctx->settings.state_dir, "pending-log", pending_path, sizeof pending_path)) {
        (void)table_problem(ctx, &too_long);
        mw_set_err(&ctx->settings, too_long ? "alarm key is too long" : "alarm table is full");
        return MW_USAGE;
    }
    sink.desc = open(pending_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (sink.desc < 0) return MW_USAGE;
    bool good = gather_all(ctx, &sink) && stage_and_commit(ctx, pending_path, log_path);
    (void)unlink(pending_path);
    if (good) return MW_DONE;
    mw_set_err(&ctx->settings, table_problem(ctx, &too_long) ? (too_long ? "alarm key is too long" : "alarm table is full") : "cannot write state or log");
    return MW_USAGE;
}

int32_t mw_run_gather(mw_ctx *ctx) {
    static char log_path[MW_PATH_ROOM];
    static char lock_path[MW_PATH_ROOM];
    bool has_from = false;
    for (uint32_t idx = 0u; idx < ctx->settings.row_count; idx++) {
        if (core_str_eq(ctx->settings.rows[idx].name, core_str_from_cstr("from"))) has_from = true;
    }
    if (mw_one(&ctx->settings, "log").ptr == NULL || !has_from) {
        mw_set_err(&ctx->settings, "the settings of gather need a line log and a line from");
        return MW_USAGE;
    }
    if (!timerutil_expand_home(mw_one(&ctx->settings, "log"), getenv("HOME"), log_path, sizeof log_path) ||
        !tk_join_path(ctx->settings.state_dir, "lock", lock_path, sizeof lock_path) || !pflock_init_real(&gather_lock)) return MW_USAGE;
    ports_lock_t lock = pflock_port(&gather_lock);
    ports_lock_err_t locked = lock.ops->acquire(lock.ctx, core_str_from_cstr(lock_path), 1u);
    if (locked != PORTS_LOCK_OK) return locked == PORTS_LOCK_E_BUSY ? MW_LOCKED : MW_USAGE;
    int32_t code = run_gather_locked(ctx, log_path);
    (void)lock.ops->release(lock.ctx);
    return code;
}
