#include "lib/fmt/jutf8/jutf8.h"
#include "tools/machinewatch/src/mw_internal.h"
#include "tools/machinewatch/timerutil.h"

#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>

static const char WATCHER_NAME[] = "machinewatch";
static const char TOO_MANY_KIND[] = "too-many";

void mw_spoken(double seconds, char *out, size_t cap) {
    static const double MAX_SPOKEN_S = 9000000000000000.0;
    double clamped = (!isfinite(seconds) || seconds < 0.0) ? 0.0 : seconds;
    if (clamped > MAX_SPOKEN_S) clamped = MAX_SPOKEN_S;
    int64_t whole = (int64_t)clamped;
    if (whole >= 3600) {
        (void)snprintf(out, cap, "%lld h %lld min", (long long)(whole / 3600), (long long)((whole % 3600) / 60));
    } else {
        (void)snprintf(out, cap, "%lld min %lld s", (long long)(whole / 60), (long long)(whole % 60));
    }
}

static size_t put_replacement(char *out, size_t used, size_t most_bytes) {
    if (used + 3u > most_bytes) return used;
    out[used] = (char)0xefu;
    out[used + 1u] = (char)0xbfu;
    out[used + 2u] = (char)0xbdu;
    return used + 3u;
}

static bool is_ctrl_seq(const unsigned char *cur, size_t seq) {
    if (seq == 1u) return cur[0] < 0x20u || cur[0] == 0x7fu;
    return seq == 2u && cur[0] == 0xc2u && cur[1] < 0xa0u;
}

static size_t emit_clean_seq(const unsigned char *cur, size_t seq, char *out, size_t most) {
    if (is_ctrl_seq(cur, seq)) {
        out[0] = ' ';
        return 1u;
    }
    if (seq > most) return 0u;
    memcpy(out, cur, seq);
    return seq;
}

void mw_clean_utf8(const char *src, char *out, size_t most_bytes) {
    size_t len = strlen(src);
    size_t pos = 0;
    size_t used = 0;
    while (pos < len && used < most_bytes) {
        const unsigned char *cur = (const unsigned char *)src + pos;
        size_t seq = json_utf8_seq_len(cur, len - pos);
        size_t step = seq == 0u ? 1u : seq;
        size_t wrote = seq == 0u ? put_replacement(out, used, most_bytes) - used
                                 : emit_clean_seq(cur, seq, out + used, most_bytes - used);
        if (wrote == 0u) break;
        used += wrote;
        pos += step;
    }
    out[used] = '\0';
}

void mw_alarm_set(mw_alarm *alarm, const char *kind, const char *subject, const char *title) {
    memset(alarm, 0, sizeof *alarm);
    mw_clean_utf8(kind, alarm->kind, ALARMLINE_NAME_MOST);
    mw_clean_utf8(subject, alarm->subject, ALARMLINE_SUBJECT_MOST);
    mw_clean_utf8(title, alarm->title, ALARMLINE_TITLE_MOST);
}

void mw_alarm_words(mw_alarm *alarm, const char *words) {
    mw_clean_utf8(words, alarm->words, ALARMLINE_WORDS_MOST);
}

bool mw_alarm_same_cause(const mw_alarm *left, const mw_alarm *right) {
    return strcmp(left->kind, right->kind) == 0 && strcmp(left->subject, right->subject) == 0;
}

bool mw_add_alarm(mw_ctx *ctx, const mw_alarm *alarm) {
    for (uint32_t idx = 0; idx < ctx->alarm_count; idx++) {
        if (mw_alarm_same_cause(&ctx->alarms[idx], alarm)) {
            ctx->alarms[idx] = *alarm;
            return true;
        }
    }
    if (ctx->alarm_count > MW_MAX_ALARMS) return false;
    ctx->alarms[ctx->alarm_count++] = *alarm;
    return true;
}

static void pick_first_bounds(const char *src, size_t *start_out, size_t *end_out) {
    size_t start = 0;
    while (tk_is_ws(src[start])) start++;
    size_t end = start;
    while (src[end] != '\0' && src[end] != '\n' && src[end] != '\r') end++;
    *start_out = start;
    *end_out = end;
}

void mw_pick_line(const char *src, bool want_last, char *out, size_t cap) {
    size_t len = strlen(src);
    size_t start = 0;
    if (!want_last) {
        pick_first_bounds(src, &start, &len);
    } else {
        while (len > 0u && tk_is_ws(src[len - 1u])) len--;
        start = len;
        while (start > 0u && src[start - 1u] != '\n') start--;
        if (len - start >= cap) start = len - (cap - 1u);
    }
    size_t slice = len - start < cap ? len - start : cap - 1u;
    memcpy(out, src + start, slice);
    out[slice] = '\0';
}

static void copy_alarm_field(char *dst, size_t cap, core_str_t src) {
    static char tmp[ALARMLINE_WORDS_MOST + 1];
    size_t len = src.len < sizeof tmp - 1u ? src.len : sizeof tmp - 1u;
    if (len > 0u) memcpy(tmp, src.ptr, len);
    tmp[len] = '\0';
    mw_clean_utf8(tmp, dst, cap - 1u);
}

bool mw_parse_look(core_str_t text, uint64_t *at_ms, mw_alarm *out, uint32_t *count) {
    alarmline_look look;
    if (!alarmline_read_look(text, &look)) return false;
    *at_ms = look.at_ms;
    *count = 0;
    core_str_t rest = look.alarms;
    alarmline parsed;
    for (uint32_t idx = 0; idx < look.count; idx++) {
        if (!alarmline_next(&rest, &parsed)) return false;
        copy_alarm_field(out[idx].kind, sizeof out[idx].kind, parsed.kind);
        copy_alarm_field(out[idx].subject, sizeof out[idx].subject, parsed.subject);
        copy_alarm_field(out[idx].title, sizeof out[idx].title, parsed.title);
        copy_alarm_field(out[idx].words, sizeof out[idx].words, parsed.words);
        out[idx].since_ms = parsed.since_ms;
        out[idx].until[0] = '\0';
        if (parsed.until_ms != 0u) (void)snprintf(out[idx].until, sizeof out[idx].until, "%llu", (unsigned long long)parsed.until_ms);
        (*count)++;
    }
    return true;
}

static void check_asks(mw_ctx *ctx) {
    static char line[ALARMLINE_WORDS_MOST + 1];
    static mw_alarm alarm;
    double timeout_s = mw_one_f64(&ctx->settings, "answer", MW_ANSWER_DEFAULT_S);
    for (uint32_t idx = 0; idx < ctx->settings.row_count; idx++) {
        const mw_row *row = &ctx->settings.rows[idx];
        if (!core_str_eq(row->name, core_str_from_cstr("ask"))) continue;
        mw_cmd_opt opt = {1u, timeout_s, false};
        childrun_result ran = mw_run_cmd(row, &opt, ctx->cmd_buf);
        if (ran.started && !ran.timed_out && ran.code == 0) continue;
        mw_pick_line(ctx->cmd_buf, false, line, sizeof line);
        if (line[0] == '\0') (void)snprintf(line, sizeof line, "exit code %d", (int)ran.code);
        mw_alarm_set(&alarm, "check-says-no", row->args[0].ptr, "A check says no");
        mw_alarm_words(&alarm, line);
        (void)mw_add_alarm(ctx, &alarm);
    }
}

static void add_watcher_fail(mw_ctx *ctx, const char *prog, const char *words) {
    static mw_alarm alarm;
    mw_alarm_set(&alarm, "watcher-fails", prog, "A watcher gives no list");
    mw_alarm_words(&alarm, words);
    (void)mw_add_alarm(ctx, &alarm);
}

static void check_one_look(mw_ctx *ctx, const mw_row *row, double timeout_s) {
    static mw_alarm parsed[MW_MAX_ALARMS];
    static char tail[ALARMLINE_WORDS_MOST + 1];
    static char words[ALARMLINE_WORDS_MOST + 1];
    mw_cmd_opt opt = {0u, timeout_s, true};
    childrun_result ran = mw_run_cmd(row, &opt, ctx->cmd_buf);
    uint64_t looked = 0;
    uint32_t count = 0;
    const char *slash = strrchr(row->args[0].ptr, '/');
    const char *prog = slash != NULL ? slash + 1 : row->args[0].ptr;
    if (!ran.started || ran.timed_out || ran.code != 0) {
        mw_pick_line(ctx->cmd_buf, true, tail, sizeof tail);
        (void)snprintf(words, sizeof words, "exit code %d: %s", (int)ran.code, tail);
        add_watcher_fail(ctx, prog, words);
    } else if (!mw_parse_look((core_str_t){ctx->cmd_buf, ran.len}, &looked, parsed, &count)) {
        add_watcher_fail(ctx, prog, "this is no list of alarms");
    } else {
        for (uint32_t pos = 0; pos < count; pos++) (void)mw_add_alarm(ctx, &parsed[pos]);
    }
}

static bool touch_asked(const char *mark, double now_s) {
    int32_t desc = open(mark, O_WRONLY | O_CREAT, 0600);
    if (desc < 0) return false;
    (void)close(desc);
    struct utimbuf times = {(time_t)now_s, (time_t)now_s};
    (void)utime(mark, &times);
    return true;
}

static bool ensure_asked_mark(const char *mark, double now_s, struct stat *info) {
    if (stat(mark, info) == 0) return true;
    return touch_asked(mark, now_s) && stat(mark, info) == 0;
}

static void emit_nobody_asks(mw_ctx *ctx, double age_s) {
    static char words[ALARMLINE_WORDS_MOST + 1];
    static char age_txt[64];
    static mw_alarm alarm;
    mw_spoken(age_s, age_txt, sizeof age_txt);
    (void)snprintf(words, sizeof words, "for %s", age_txt);
    mw_alarm_set(&alarm, "nobody-asks", "gather", "Nobody asked this machine for its alarms");
    mw_alarm_words(&alarm, words);
    (void)mw_add_alarm(ctx, &alarm);
}

static void check_asked(mw_ctx *ctx) {
    static char mark[MW_PATH_ROOM];
    core_str_t most_str = mw_one(&ctx->settings, "asked");
    double most_s = 0.0;
    struct stat info;
    if (most_str.ptr == NULL) return;
    (void)timerutil_parse_f64(most_str, &most_s);
    if (!tk_join_path(ctx->settings.state_dir, "asked", mark, sizeof mark)) return;
    if (!ensure_asked_mark(mark, ctx->now_s, &info)) return;
    double age_s = ctx->now_s - (double)info.st_mtime;
    if (age_s > most_s) emit_nobody_asks(ctx, age_s);
}

static uint64_t find_old_since(const mw_alarm *old_alarms, uint32_t old_count, const mw_alarm *alarm) {
    for (uint32_t pos = 0; pos < old_count; pos++) {
        if (mw_alarm_same_cause(alarm, &old_alarms[pos])) return old_alarms[pos].since_ms;
    }
    return 0;
}

static void cap_and_keep_begin(mw_ctx *ctx, const char *now_path) {
    static mw_alarm old_alarms[MW_MAX_ALARMS];
    size_t len = 0;
    uint64_t old_at = 0;
    uint32_t old_count = 0;
    if (ctx->alarm_count > MW_MAX_ALARMS) {
        ctx->alarm_count = MW_MAX_ALARMS;
        mw_alarm_set(&ctx->alarms[MW_MAX_ALARMS - 1u], TOO_MANY_KIND, WATCHER_NAME, "More alarms than the list can hold");
        ctx->alarms[MW_MAX_ALARMS - 1u].since_ms = 0;
    }
    if (tk_read_text(now_path, ctx->look_buf, sizeof ctx->look_buf, &len)) {
        if (!mw_parse_look((core_str_t){ctx->look_buf, len}, &old_at, old_alarms, &old_count)) old_count = 0;
    }
    for (uint32_t idx = 0; idx < ctx->alarm_count; idx++) {
        uint64_t prev = find_old_since(old_alarms, old_count, &ctx->alarms[idx]);
        if (prev != 0u) ctx->alarms[idx].since_ms = prev;
        else if (ctx->alarms[idx].since_ms == 0u) ctx->alarms[idx].since_ms = (uint64_t)ctx->now_ms;
    }
}

static bool save_look(mw_ctx *ctx, const char *now_path) {
    core_buf_t out;
    alarmline_look head = {core_str_from_cstr(WATCHER_NAME), {NULL, 0}, (uint64_t)ctx->now_ms, ctx->alarm_count};
    if (!core_buf_init(&out, ctx->look_buf, sizeof ctx->look_buf) || !alarmline_write_head(&out, &head)) return false;
    for (uint32_t idx = 0; idx < ctx->alarm_count; idx++) {
        const mw_alarm *src = &ctx->alarms[idx];
        uint64_t until_val = 0;
        if (src->until[0] != '\0') (void)core_parse_u64(core_str_from_cstr(src->until), &until_val);
        alarmline line = {core_str_from_cstr(src->kind), core_str_from_cstr(src->subject),
                          core_str_from_cstr(src->title), core_str_from_cstr(src->words), src->since_ms, until_val, 0};
        if (!alarmline_write(&out, &line)) return false;
    }
    return tk_replace_file(now_path, core_buf_cstr(&out), core_buf_len(&out), false);
}

static void check_looks(mw_ctx *ctx) {
    double timeout_s = mw_one_f64(&ctx->settings, "answer", MW_ANSWER_DEFAULT_S);
    for (uint32_t idx = 0; idx < ctx->settings.row_count; idx++) {
        if (core_str_eq(ctx->settings.rows[idx].name, core_str_from_cstr("look"))) {
            check_one_look(ctx, &ctx->settings.rows[idx], timeout_s);
        }
    }
}

int32_t mw_run_look(mw_ctx *ctx) {
    static char now_path[MW_PATH_ROOM];
    static mw_alarm cap_alarm;
    ctx->alarm_count = 0;
    mw_read_procs(ctx);
    if (ctx->procs_overflow) {
        mw_alarm_set(&cap_alarm, TOO_MANY_KIND, "processes", "More processes than can be checked");
        (void)mw_add_alarm(ctx, &cap_alarm);
    }
    mw_check_floors(ctx);
    mw_check_held(ctx);
    mw_check_late(ctx);
    check_asks(ctx);
    check_looks(ctx);
    check_asked(ctx);
    if (!tk_join_path(ctx->settings.state_dir, "now", now_path, sizeof now_path)) return MW_USAGE;
    cap_and_keep_begin(ctx, now_path);
    if (!save_look(ctx, now_path)) mw_set_err(&ctx->settings, "cannot write alarm list");
    return ctx->settings.error[0] == '\0' ? MW_DONE : MW_USAGE;
}

int32_t mw_run_tell(mw_ctx *ctx) {
    static char mark[MW_PATH_ROOM];
    static char now_path[MW_PATH_ROOM];
    size_t len = 0;
    if (!tk_join_path(ctx->settings.state_dir, "asked", mark, sizeof mark)) return MW_USAGE;
    if (!tk_join_path(ctx->settings.state_dir, "now", now_path, sizeof now_path)) return MW_USAGE;
    if (!touch_asked(mark, ctx->now_s)) {
        mw_set_err(&ctx->settings, "cannot touch asked");
        return MW_USAGE;
    }
    if (!tk_read_text(now_path, ctx->look_buf, sizeof ctx->look_buf, &len)) {
        mw_set_err(&ctx->settings, "cannot read now");
        return MW_USAGE;
    }
    return fwrite(ctx->look_buf, 1u, len, stdout) == len && fflush(stdout) == 0 ? MW_DONE : MW_USAGE;
}
