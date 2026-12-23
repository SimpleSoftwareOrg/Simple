#include <string.h>

#include "apps/factory/out/factory_out.h"

enum {
    OPT_MIN_ARGC = 11,
    OPT_FIXED_ARGS = 10,
    OPT_SOCK_FLAG = 1,
    OPT_SOCK_VAL = 2,
    OPT_HOSTS_FLAG = 3,
    OPT_HOSTS_VAL = 4,
    OPT_LOG_FLAG = 5,
    OPT_LOG_VAL = 6,
    OPT_PROXY_FLAG = 7,
    OPT_PROXY_VAL = 8,
    OPT_SEP = 9,
    OPT_PROG = 10
};

static bool opt_abs_path(const char *path) {
    return path != NULL && path[0] == '/';
}

static bool opt_flags_ok(char *const *argv) {
    if (argv[OPT_SOCK_FLAG] == NULL || strcmp(argv[OPT_SOCK_FLAG], "--socket") != 0) {
        return false;
    }
    if (argv[OPT_HOSTS_FLAG] == NULL || strcmp(argv[OPT_HOSTS_FLAG], "--hosts") != 0) {
        return false;
    }
    if (argv[OPT_LOG_FLAG] == NULL || strcmp(argv[OPT_LOG_FLAG], "--log") != 0) {
        return false;
    }
    if (argv[OPT_PROXY_FLAG] == NULL || strcmp(argv[OPT_PROXY_FLAG], "--proxy") != 0) {
        return false;
    }
    return argv[OPT_SEP] != NULL && strcmp(argv[OPT_SEP], "--") == 0;
}

static bool opt_paths_ok(char *const *argv) {
    if (!opt_abs_path(argv[OPT_SOCK_VAL]) || strlen(argv[OPT_SOCK_VAL]) > FOUT_PATH_MAX) {
        return false;
    }
    if (!opt_abs_path(argv[OPT_HOSTS_VAL]) || !opt_abs_path(argv[OPT_LOG_VAL])) {
        return false;
    }
    return opt_abs_path(argv[OPT_PROXY_VAL]) && opt_abs_path(argv[OPT_PROG]);
}

bool fout_options_read(int32_t argc, char *const *argv, fout_options_t *out) {
    if (argv == NULL || out == NULL || argc < OPT_MIN_ARGC) {
        return false;
    }
    if (argc - OPT_FIXED_ARGS > FOUT_MAX_ARGS) {
        return false;
    }
    if (!opt_flags_ok(argv) || !opt_paths_ok(argv)) {
        return false;
    }
    out->socket_path = argv[OPT_SOCK_VAL];
    out->hosts_path = argv[OPT_HOSTS_VAL];
    out->log_path = argv[OPT_LOG_VAL];
    out->proxy_path = argv[OPT_PROXY_VAL];
    out->program_argv = argv + OPT_PROG;
    out->program_argc = argc - OPT_FIXED_ARGS;
    return true;
}
