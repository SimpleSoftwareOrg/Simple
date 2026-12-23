#include <string.h>

#include "apps/factory/out/factory_out.h"

enum { OPT_SOCKET = 1, OPT_LOG = 3, OPT_MOST = 5, OPT_FIRST_SEP = 7, OPT_EACH = 8, OPT_DIGITS_MAX = 7 };

static bool opt_abs_path(const char *path) {
    return path != NULL && path[0] == '/';
}

static bool opt_is(char *const *argv, int32_t place, const char *word) {
    return argv[place] != NULL && strcmp(argv[place], word) == 0;
}

static bool opt_most(const char *text, uint64_t *out) {
    uint64_t value = 0u;
    if (text == NULL || text[0] == '0' || text[0] == '\0' || strlen(text) > OPT_DIGITS_MAX) {
        return false;
    }
    for (size_t idx = 0u; text[idx] != '\0'; idx++) {
        unsigned char symbol = (unsigned char)text[idx];
        if (symbol < (unsigned char)'0' || symbol > (unsigned char)'9') {
            return false;
        }
        value = value * 10u + ((uint64_t)symbol - (uint64_t)'0');
    }
    *out = value;
    return value <= FOUT_MOST_MAX;
}

static bool opt_head(char *const *argv, fout_options_t *out) {
    if (!opt_is(argv, OPT_SOCKET, "--socket") || !opt_is(argv, OPT_LOG, "--log")) {
        return false;
    }
    if (!opt_is(argv, OPT_MOST, "--most") || !opt_is(argv, OPT_FIRST_SEP, "--")) {
        return false;
    }
    out->socket_path = argv[OPT_SOCKET + 1];
    out->log_path = argv[OPT_LOG + 1];
    if (!opt_abs_path(out->socket_path) || strlen(out->socket_path) > FOUT_PATH_MAX) {
        return false;
    }
    return opt_abs_path(out->log_path) && opt_most(argv[OPT_MOST + 1], &out->most);
}

static int32_t opt_each(int32_t argc, char *const *argv, fout_options_t *out) {
    int32_t count = 0;
    while (OPT_EACH + count < argc && !opt_is(argv, OPT_EACH + count, "--")) {
        if (count >= FOUT_MAX_EACH || argv[OPT_EACH + count] == NULL) {
            return 0;
        }
        out->each_argv[count] = argv[OPT_EACH + count];
        count++;
    }
    out->each_argv[count] = NULL;
    return opt_abs_path(out->each_argv[0]) ? count : 0;
}

bool fout_options_read(int32_t argc, char *const *argv, fout_options_t *out) {
    if (argv == NULL || out == NULL || argc <= OPT_EACH || !opt_head(argv, out)) {
        return false;
    }
    int32_t each = opt_each(argc, argv, out);
    int32_t program = OPT_EACH + each + 1;
    if (each == 0 || program >= argc || argc - program > FOUT_MAX_ARGS || !opt_abs_path(argv[program])) {
        return false;
    }
    out->program_argv = argv + program;
    out->program_argc = argc - program;
    return true;
}
