#include "tools/machinewatch/machinewatch.h"
#include "tools/machinewatch/timerutil.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "lib/io/posix_clock/posix_clock.h"

static mw_ctx main_ctx;

static int refuse(const char *reason) {
    (void)fprintf(stderr, "machinewatch: %s\n", reason);
    return MW_USAGE;
}

static bool init_clock(mw_ctx *ctx) {
    static const double MAX_EPOCH_S = 253402214400.0;
    const char *env_now = getenv("MACHINEWATCH_NOW");
    if (env_now != NULL && env_now[0] != '\0') {
        if (!timerutil_parse_f64(core_str_from_cstr(env_now), &ctx->now_s)) return false;
        if (ctx->now_s < 0.0 || ctx->now_s > MAX_EPOCH_S) return false;
    } else {
        posix_clock_t clk;
        if (!posix_clock_init_real(&clk)) return false;
        ctx->now_s = (double)posix_clock_utc_us(&clk) / 1000000.0;
    }
    ctx->now_ms = (int64_t)(ctx->now_s * 1000.0);
    return true;
}

static int32_t dispatch(const char *cmd) {
    if (strcmp(cmd, "look") == 0) return mw_run_look(&main_ctx);
    if (strcmp(cmd, "tell") == 0) return mw_run_tell(&main_ctx);
    if (strcmp(cmd, "gather") == 0) return mw_run_gather(&main_ctx);
    return -1;
}

int main(int count, char **words) {
    (void)signal(SIGPIPE, SIG_IGN);
    (void)umask(0077);
    if (count != 3) return refuse("usage: machinewatch look SETTINGS | tell SETTINGS | gather SETTINGS");
    if (!init_clock(&main_ctx)) return refuse("invalid MACHINEWATCH_NOW");
    const char *env_proc = getenv("MACHINEWATCH_PROC");
    (void)snprintf(main_ctx.proc_root, sizeof main_ctx.proc_root, "%s",
                   (env_proc != NULL && env_proc[0] != '\0') ? env_proc : "/proc");
    if (!mw_settings_load(&main_ctx.settings, words[2])) return refuse(main_ctx.settings.error);
    int32_t code = dispatch(words[1]);
    if (code < 0) return refuse("usage: machinewatch look SETTINGS | tell SETTINGS | gather SETTINGS");
    if (code == MW_USAGE && main_ctx.settings.error[0] != '\0') {
        (void)fprintf(stderr, "machinewatch: %s\n", main_ctx.settings.error);
    }
    return (int)code;
}
