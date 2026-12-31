#include "lib/base/core/parse.h"
#include "tools/eventcopy/eventcopy.h"

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int refuse(const char *msg) {
    (void)fprintf(stderr, "eventcopy: %s\n", msg);
    return EC_USAGE;
}

static bool read_env_now(ec_options *opts) {
    static const uint64_t MAX_EPOCH_S = 253402214400u;
    const char *env_now = getenv("EVENTCOPY_NOW");
    uint64_t val = 0;
    if (env_now == NULL || env_now[0] == '\0') return true;
    if (!core_parse_u64(core_str_from_cstr(env_now), &val) || val > MAX_EPOCH_S) return false;
    opts->now_s = (int64_t)val;
    opts->has_now = true;
    return true;
}

static bool parse_flag(int count, char **words, int *idx, ec_options *opts) {
    if (*idx + 1 >= count) return false;
    const char *flag = words[*idx];
    const char *val = words[*idx + 1];
    (*idx)++;
    if (strcmp(flag, "--scan") == 0 && opts->scan_count < EC_MAX_SCANS) {
        opts->scans[opts->scan_count++] = val;
        return true;
    }
    if (strcmp(flag, "--room") == 0) opts->room = val;
    else if (strcmp(flag, "--prove") == 0) opts->prove = val;
    else if (strcmp(flag, "--most") == 0) return ec_parse_most(val, &opts->most_age_s);
    else return false;
    return true;
}

static int32_t dispatch_cmd(const char *cmd, ec_options *opts) {
    if (strcmp(cmd, "give") == 0) return ec_cmd_give(opts);
    if (strcmp(cmd, "take") == 0) return ec_cmd_take(opts);
    if (strcmp(cmd, "join") == 0) return ec_cmd_join(opts);
    if (strcmp(cmd, "age") == 0) return ec_cmd_age(opts);
    if (strcmp(cmd, "check") == 0) return ec_cmd_check(opts);
    return refuse("unknown command");
}

static ec_options main_opts;

int main(int count, char **words) {
    (void)signal(SIGPIPE, SIG_IGN);
    memset(&main_opts, 0, sizeof main_opts);
    main_opts.most_age_s = EC_AGE_DEFAULT;
    (void)umask(0077);
    if (!read_env_now(&main_opts)) return refuse("invalid EVENTCOPY_NOW");
    if (count < 3) return refuse("usage: eventcopy give|take|join|age|check ...");
    main_opts.folder = words[2];
    main_opts.settings = words[2];
    for (int idx = 3; idx < count; idx++) {
        if (!parse_flag(count, words, &idx, &main_opts)) return refuse("wrong option");
    }
    return dispatch_cmd(words[1], &main_opts);
}
