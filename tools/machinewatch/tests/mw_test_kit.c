#include "tools/machinewatch/tests/mw_test_kit.h"

#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

mw_ctx mwk_ctx;
char mwk_room[MW_PATH_ROOM];
char mwk_proc[MW_PATH_ROOM];
char mwk_state[MW_PATH_ROOM];
char mwk_log[MW_PATH_ROOM];
char mwk_buf[MW_LOOK_ROOM];

static uint64_t room_seq;

void mwk_put_bytes(const char *path, const char *data, size_t len) {
    int32_t desc = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (desc < 0) return;
    (void)tk_write_all(desc, data, len);
    (void)close(desc);
}

void mwk_put_text(const char *path, const char *text) {
    mwk_put_bytes(path, text, strlen(text));
}

static bool make_unique_room(const char *tag) {
    const char *base = getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') base = "/tmp";
    for (uint32_t idx = 0; idx < 32u; idx++) {
        (void)snprintf(mwk_room, sizeof mwk_room, "%s/mwk-%s-%ld-%llu",
                       base, tag, (long)getpid(), (unsigned long long)(++room_seq));
        if (mkdir(mwk_room, MWK_DIR_MODE) == 0) return true;
    }
    return false;
}

bool mwk_setup(const char *tag) {
    static char uptime_path[MW_PATH_ROOM];
    static char uptime_txt[64];
    if (!make_unique_room(tag)) return false;
    (void)tk_join_path(mwk_room, "proc", mwk_proc, sizeof mwk_proc);
    (void)tk_join_path(mwk_room, "state", mwk_state, sizeof mwk_state);
    (void)tk_join_path(mwk_room, "log", mwk_log, sizeof mwk_log);
    if (!tk_mkdir_p(mwk_proc, MWK_DIR_MODE) || !tk_mkdir_p(mwk_state, MWK_DIR_MODE)) return false;
    (void)tk_join_path(mwk_proc, "uptime", uptime_path, sizeof uptime_path);
    (void)snprintf(uptime_txt, sizeof uptime_txt, "%d.00 0.00\n", MWK_UPTIME_S);
    mwk_put_text(uptime_path, uptime_txt);
    memset(&mwk_ctx, 0, sizeof mwk_ctx);
    (void)snprintf(mwk_ctx.proc_root, sizeof mwk_ctx.proc_root, "%s", mwk_proc);
    mwk_ctx.now_s = (double)MWK_NOW_S;
    mwk_ctx.now_ms = (int64_t)MWK_NOW_S * 1000;
    return true;
}

void mwk_add_proc(const mwk_proc_spec *spec) {
    static char pdir[MW_PATH_ROOM];
    static char fdir[MW_PATH_ROOM];
    static char spath[MW_PATH_ROOM];
    static char stat_line[1024];
    double ticks = (double)sysconf(_SC_CLK_TCK);
    (void)snprintf(pdir, sizeof pdir, "%s/%d", mwk_proc, spec->pid);
    (void)tk_join_path(pdir, "fd", fdir, sizeof fdir);
    (void)tk_mkdir_p(fdir, MWK_DIR_MODE);
    (void)tk_join_path(pdir, "stat", spath, sizeof spath);
    (void)snprintf(stat_line, sizeof stat_line,
                   "%d (%s) S 0 0 0 0 0 0 0 0 0 0 %.0f 0 0 0 0 0 0 0 %.0f 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n",
                   spec->pid, spec->comm, spec->spent_s * ticks, ((double)MWK_UPTIME_S - spec->age_s) * ticks);
    mwk_put_text(spath, stat_line);
    (void)tk_join_path(pdir, "cmdline", spath, sizeof spath);
    mwk_put_bytes(spath, spec->cmdline, spec->cmd_len);
}

bool mwk_look(const char *rules, double now_s) {
    static char spath[MW_PATH_ROOM];
    static char content[4096];
    (void)tk_join_path(mwk_room, "settings-look", spath, sizeof spath);
    (void)snprintf(content, sizeof content, "state %s\n%s\n", mwk_state, rules);
    mwk_put_text(spath, content);
    mwk_ctx.now_s = now_s;
    mwk_ctx.now_ms = (int64_t)(now_s * 1000.0);
    return mw_settings_load(&mwk_ctx.settings, spath) && mw_run_look(&mwk_ctx) == MW_DONE;
}

void mwk_write_told(const char *name, int64_t at_s, const char *body, uint32_t count) {
    static char path[MW_PATH_ROOM];
    static char text[8192];
    (void)tk_join_path(mwk_room, name, path, sizeof path);
    (void)snprintf(text, sizeof text, "look-1\tmachinewatch\t%lld\t%u\n%s", (long long)(at_s * 1000), count, body);
    mwk_put_text(path, text);
}

int32_t mwk_gather(const char *rules, int64_t now_s) {
    static char spath[MW_PATH_ROOM];
    static char content[131072];
    (void)tk_join_path(mwk_room, "settings-gather", spath, sizeof spath);
    (void)snprintf(content, sizeof content, "state %s\n%s\n", mwk_state, rules);
    mwk_put_text(spath, content);
    mwk_ctx.now_s = (double)now_s;
    mwk_ctx.now_ms = now_s * 1000;
    if (!mw_settings_load(&mwk_ctx.settings, spath)) return MW_USAGE;
    return mw_run_gather(&mwk_ctx);
}

void mwk_clear_log(void) {
    mwk_put_text(mwk_log, "");
}

uint32_t mwk_count_substr(const char *hay, const char *needle) {
    uint32_t total = 0;
    size_t nlen = strlen(needle);
    const char *cur = hay;
    while (nlen > 0u && (cur = strstr(cur, needle)) != NULL) {
        total++;
        cur += nlen;
    }
    return total;
}
