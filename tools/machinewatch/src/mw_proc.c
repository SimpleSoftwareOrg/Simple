#include "tools/machinewatch/src/mw_internal.h"
#include "tools/machinewatch/timerutil.h"

#include <dirent.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

extern ssize_t readlink(const char *path, char *buf, size_t size);

enum { STAT_ROOM = 4096, CMDLINE_ROOM = 8192, LINK_ROOM = 1024, BLOCK_BYTES = 512 };

static const double GB_BYTES = 1000000000.0;
static char stat_buf[STAT_ROOM];
static char cmdline_buf[CMDLINE_ROOM];
static char link_buf[LINK_ROOM];

static const char *base_name(const char *path) {
    const char *slash = strrchr(path, '/');
    return slash != NULL ? slash + 1 : path;
}

static bool is_interp_base(const char *name) {
    static const char *const INTERPS[] = {("py" "thon"), "bash", "sh", "dash", "node", "perl"};
    for (size_t idx = 0; idx < sizeof INTERPS / sizeof INTERPS[0]; idx++) {
        size_t plen = strlen(INTERPS[idx]);
        if (strncmp(name, INTERPS[idx], plen) != 0) continue;
        bool good = true;
        for (size_t pos = plen; name[pos] != '\0'; pos++) {
            unsigned char byte = (unsigned char)name[pos];
            if (!core_ascii_digit(byte) && byte != '.') good = false;
        }
        if (good) return true;
    }
    return false;
}

static void extract_script_name(mw_proc *proc, const char *buf, size_t start, size_t len) {
    size_t pos = start;
    while (pos < len) {
        size_t wlen = strlen(buf + pos);
        if (wlen > 0u && buf[pos] != '-') {
            (void)snprintf(proc->names[proc->name_count++], MW_COMM_ROOM, "%s", base_name(buf + pos));
            break;
        }
        pos += wlen + 1u;
    }
}

static void extract_cmdline_names(mw_proc *proc, const char *buf, size_t len) {
    static char first[MW_COMM_ROOM];
    if (len == 0u) return;
    size_t first_len = strlen(buf);
    const char *space = memchr(buf, ' ', first_len);
    size_t flen = space != NULL ? (size_t)(space - buf) : first_len;
    if (flen >= sizeof first) flen = sizeof first - 1u;
    memcpy(first, buf, flen);
    first[flen] = '\0';
    const char *prog = base_name(first);
    (void)snprintf(proc->names[proc->name_count++], MW_COMM_ROOM, "%s", prog);
    if (is_interp_base(prog) && proc->name_count < MW_PROC_NAMES) {
        extract_script_name(proc, buf, first_len + 1u, len);
    }
}

static const char *skip_field(const char *ptr) {
    while (*ptr == ' ' || *ptr == '\t') ptr++;
    while (*ptr != '\0' && !tk_is_ws(*ptr)) ptr++;
    return ptr;
}

static bool parse_stat_fields(const char *after, double *spent_s, double *start_s, double ticks) {
    double vals[3] = {0.0, 0.0, 0.0};
    size_t field = 0;
    const char *ptr = after;
    while (field <= 19u && *ptr != '\0') {
        if (field == 11u) vals[0] = strtod(ptr, NULL);
        if (field == 12u) vals[1] = strtod(ptr, NULL);
        if (field == 19u) vals[2] = strtod(ptr, NULL);
        ptr = skip_field(ptr);
        field++;
    }
    if (field <= 19u) return false;
    *spent_s = (vals[0] + vals[1]) / ticks;
    *start_s = vals[2] / ticks;
    return true;
}

static bool load_stat_file(const char *dir_path, mw_proc *proc, double *start_s, double ticks) {
    static char path[MW_PATH_ROOM];
    size_t len = 0;
    if (!tk_join_path(dir_path, "stat", path, sizeof path)) return false;
    if (!tk_read_text(path, stat_buf, sizeof stat_buf, &len)) return false;
    const char *open_p = strchr(stat_buf, '(');
    const char *close_p = strrchr(stat_buf, ')');
    if (open_p == NULL || close_p == NULL || close_p <= open_p) return false;
    size_t clen = (size_t)(close_p - open_p - 1);
    if (clen >= MW_COMM_ROOM) clen = MW_COMM_ROOM - 1u;
    memcpy(proc->comm, open_p + 1, clen);
    proc->comm[clen] = '\0';
    if (close_p[1] == '\0' || close_p[2] == '\0') return false;
    return parse_stat_fields(close_p + 2, &proc->spent_s, start_s, ticks);
}

static bool read_one_proc(mw_ctx *ctx, const char *pid_name, double uptime_s, double ticks) {
    static char dir_path[MW_PATH_ROOM];
    static char path[MW_PATH_ROOM];
    mw_proc *proc = &ctx->procs[ctx->proc_count];
    double start_s = 0.0;
    size_t len = 0;
    memset(proc, 0, sizeof *proc);
    if (!tk_join_path(ctx->proc_root, pid_name, dir_path, sizeof dir_path)) return false;
    if (!load_stat_file(dir_path, proc, &start_s, ticks)) return false;
    proc->pid = strtoll(pid_name, NULL, 10);
    proc->age_s = uptime_s - start_s;
    (void)snprintf(proc->names[0], MW_COMM_ROOM, "%s", proc->comm);
    proc->name_count = 1u;
    if (tk_join_path(dir_path, "cmdline", path, sizeof path) &&
        (tk_read_text(path, cmdline_buf, sizeof cmdline_buf, &len) || errno == EFBIG)) {
        extract_cmdline_names(proc, cmdline_buf, len);
    }
    ctx->proc_count++;
    return true;
}

static void scan_proc_entries(mw_ctx *ctx, DIR *dir, double uptime_s, double ticks) {
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (!tk_is_digits(entry->d_name)) continue;
        if (ctx->proc_count >= MW_MAX_PROCS) {
            ctx->procs_overflow = true;
            break;
        }
        (void)read_one_proc(ctx, entry->d_name, uptime_s, ticks);
    }
}

void mw_read_procs(mw_ctx *ctx) {
    static char path[MW_PATH_ROOM];
    size_t len = 0;
    ctx->proc_count = 0;
    ctx->procs_overflow = false;
    if (!tk_join_path(ctx->proc_root, "uptime", path, sizeof path)) return;
    if (!tk_read_text(path, stat_buf, sizeof stat_buf, &len)) return;
    double ticks = (double)sysconf(_SC_CLK_TCK);
    DIR *dir = ticks > 0.0 ? opendir(ctx->proc_root) : NULL;
    if (dir == NULL) return;
    scan_proc_entries(ctx, dir, strtod(stat_buf, NULL), ticks);
    (void)closedir(dir);
}

static void check_one_floor(mw_ctx *ctx, const mw_row *row) {
    static char words[ALARMLINE_WORDS_MOST + 1];
    static mw_alarm alarm;
    static struct statvfs room;
    double least = 0.0;
    (void)timerutil_parse_f64(row->args[1], &least);
    if (statvfs(row->args[0].ptr, &room) != 0) {
        mw_alarm_set(&alarm, "disk-unknown", row->args[0].ptr, "The free space cannot be read");
        mw_alarm_words(&alarm, strerror(errno));
        (void)mw_add_alarm(ctx, &alarm);
        return;
    }
    double free_bytes = (double)room.f_bavail * (double)room.f_frsize;
    if (free_bytes >= least * GB_BYTES) return;
    mw_alarm_set(&alarm, "disk-low", row->args[0].ptr, "A disk is nearly full");
    (void)snprintf(words, sizeof words, "%.1f GB free, the floor is %s GB", free_bytes / GB_BYTES, row->args[1].ptr);
    mw_alarm_words(&alarm, words);
    (void)mw_add_alarm(ctx, &alarm);
}

void mw_check_floors(mw_ctx *ctx) {
    for (uint32_t idx = 0; idx < ctx->settings.row_count; idx++) {
        if (core_str_eq(ctx->settings.rows[idx].name, core_str_from_cstr("floor"))) {
            check_one_floor(ctx, &ctx->settings.rows[idx]);
        }
    }
}

static bool seen_held_before(mw_ctx *ctx, uint64_t dev, uint64_t ino) {
    for (uint32_t idx = 0; idx < ctx->held_count; idx++) {
        if (ctx->seen_held[idx].dev == dev && ctx->seen_held[idx].ino == ino) return true;
    }
    if (ctx->held_count < MW_MAX_HELD) {
        ctx->seen_held[ctx->held_count].dev = dev;
        ctx->seen_held[ctx->held_count].ino = ino;
        ctx->held_count++;
    }
    return false;
}

static bool is_deleted_target(const char *target) {
    size_t len = strlen(target);
    const char *suffix = " (deleted)";
    size_t slen = strlen(suffix);
    if (len < slen || strcmp(target + len - slen, suffix) != 0) return false;
    return strncmp(target, "/memfd:", 7u) != 0 && strncmp(target, "/dev/", 5u) != 0 && strncmp(target, "/SYSV", 5u) != 0;
}

static void check_one_fd(mw_ctx *ctx, const mw_proc *proc, const char *link_path, double least_bytes) {
    static char label[ALARMLINE_SUBJECT_MOST + 1];
    static char words[ALARMLINE_WORDS_MOST + 1];
    static mw_alarm alarm;
    ssize_t tlen = readlink(link_path, link_buf, sizeof link_buf - 1u);
    if (tlen <= 0) return;
    link_buf[tlen] = '\0';
    if (!is_deleted_target(link_buf)) return;
    struct stat info;
    if (stat(link_path, &info) != 0) return;
    double bytes = (double)info.st_blocks * (double)BLOCK_BYTES;
    if (bytes < least_bytes || seen_held_before(ctx, (uint64_t)info.st_dev, (uint64_t)info.st_ino)) return;
    (void)snprintf(label, sizeof label, "%s %lld", proc->comm, (long long)proc->pid);
    (void)snprintf(words, sizeof words, "%.1f GB, freed when process %lld ends", bytes / GB_BYTES, (long long)proc->pid);
    mw_alarm_set(&alarm, "deleted-file", label, "A deleted file still takes room");
    mw_alarm_words(&alarm, words);
    (void)mw_add_alarm(ctx, &alarm);
}

static void scan_proc_fds(mw_ctx *ctx, const mw_proc *proc, double least_bytes) {
    static char fd_dir[MW_PATH_ROOM];
    static char link_path[MW_PATH_ROOM];
    int32_t flen = snprintf(fd_dir, sizeof fd_dir, "%s/%lld/fd", ctx->proc_root, (long long)proc->pid);
    if (flen < 0 || (size_t)flen >= sizeof fd_dir) return;
    DIR *dir = opendir(fd_dir);
    if (dir == NULL) return;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (entry->d_name[0] != '.' && tk_join_path(fd_dir, entry->d_name, link_path, sizeof link_path)) {
            check_one_fd(ctx, proc, link_path, least_bytes);
        }
    }
    (void)closedir(dir);
}

void mw_check_held(mw_ctx *ctx) {
    core_str_t least_str = mw_one(&ctx->settings, "held");
    double least_gb = 0.0;
    if (least_str.ptr == NULL) return;
    (void)timerutil_parse_f64(least_str, &least_gb);
    ctx->held_count = 0;
    for (uint32_t idx = 0; idx < ctx->proc_count; idx++) {
        scan_proc_fds(ctx, &ctx->procs[idx], least_gb * GB_BYTES);
    }
}

static bool match_proc_rule(const mw_settings *settings, const mw_proc *proc, const char *rule, double *best_out) {
    bool found = false;
    double best = INFINITY;
    for (uint32_t ridx = 0; ridx < settings->row_count; ridx++) {
        const mw_row *row = &settings->rows[ridx];
        if (!core_str_eq(row->name, core_str_from_cstr(rule))) continue;
        for (uint32_t nidx = 0; nidx < proc->name_count; nidx++) {
            if (!core_str_eq(row->args[0], core_str_from_cstr(proc->names[nidx]))) continue;
            double val = 0.0;
            if (best_out != NULL) (void)timerutil_parse_f64(row->args[1], &val);
            if (!found || val < best) {
                found = true;
                best = val;
            }
        }
    }
    if (best_out != NULL) *best_out = best;
    return found;
}

static bool find_late_name(const mw_settings *settings, const mw_proc *proc, double lim, const char **picked) {
    for (uint32_t ridx = 0; ridx < settings->row_count; ridx++) {
        const mw_row *row = &settings->rows[ridx];
        if (!core_str_eq(row->name, core_str_from_cstr("late"))) continue;
        double val = 0.0;
        (void)timerutil_parse_f64(row->args[1], &val);
        if (val != lim) continue;
        for (uint32_t nidx = 0; nidx < proc->name_count; nidx++) {
            if (core_str_eq(row->args[0], core_str_from_cstr(proc->names[nidx]))) {
                *picked = row->args[0].ptr;
                return true;
            }
        }
    }
    return false;
}

static void emit_proc_alarm(mw_ctx *ctx, const char *kind, const char *label, const char *words) {
    static mw_alarm alarm;
    const char *title = strcmp(kind, "command-long") == 0 ? "A command takes far too long"
                                                          : "A command used very much processor time";
    mw_alarm_set(&alarm, kind, label, title);
    mw_alarm_words(&alarm, words);
    (void)mw_add_alarm(ctx, &alarm);
}

static void emit_long_alarm(mw_ctx *ctx, const mw_proc *proc, const char *picked, double lim) {
    static char label[ALARMLINE_SUBJECT_MOST + 1];
    static char words[ALARMLINE_WORDS_MOST + 1];
    static char age_txt[64];
    static char lim_txt[64];
    (void)snprintf(label, sizeof label, "%s %lld", picked, (long long)proc->pid);
    mw_spoken(proc->age_s, age_txt, sizeof age_txt);
    mw_spoken(lim, lim_txt, sizeof lim_txt);
    (void)snprintf(words, sizeof words, "open for %s, the limit is %s", age_txt, lim_txt);
    emit_proc_alarm(ctx, "command-long", label, words);
}

void mw_check_late(mw_ctx *ctx) {
    static char label[ALARMLINE_SUBJECT_MOST + 1];
    static char words[ALARMLINE_WORDS_MOST + 1];
    static char age_txt[64];
    double spent_lim = mw_one_f64(&ctx->settings, "spent", INFINITY);
    for (uint32_t idx = 0; idx < ctx->proc_count; idx++) {
        const mw_proc *proc = &ctx->procs[idx];
        double lim = 0.0;
        const char *picked = proc->comm;
        if (match_proc_rule(&ctx->settings, proc, "late", &lim) && proc->age_s > lim) {
            (void)find_late_name(&ctx->settings, proc, lim, &picked);
            emit_long_alarm(ctx, proc, picked, lim);
        } else if (proc->spent_s > spent_lim && !match_proc_rule(&ctx->settings, proc, "fine", NULL)) {
            (void)snprintf(label, sizeof label, "%s %lld", proc->comm, (long long)proc->pid);
            mw_spoken(proc->spent_s, age_txt, sizeof age_txt);
            (void)snprintf(words, sizeof words, "%s of processor time", age_txt);
            emit_proc_alarm(ctx, "command-busy", label, words);
        }
    }
}
