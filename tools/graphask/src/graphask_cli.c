#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/graphask/src/graphask_internal.h"

static bool parse_mode(const char *word, graphask_mode *out) {
    if (strcmp(word, "all") == 0) {
        *out = GRAPHASK_MODE_ALL;
        return true;
    }
    if (strcmp(word, "release") == 0) {
        *out = GRAPHASK_MODE_RELEASE;
        return true;
    }
    if (strcmp(word, "sanitizer") == 0 || strcmp(word, "san") == 0) {
        *out = GRAPHASK_MODE_SANITIZER;
        return true;
    }
    if (strcmp(word, "fuzz") == 0) {
        *out = GRAPHASK_MODE_FUZZ;
        return true;
    }
    return false;
}

static int run_required(graphask_state *state, int count, const char *const *words, const graphask_writer *out) {
    graphask_mode mode = GRAPHASK_MODE_ALL;
    if (count == 0) return graphask_ask_required(state, mode, out);
    if (count != 2 || strcmp(words[0], "--mode") != 0) {
        return graphask_fail(state, GRAPHASK_EXIT_USAGE, "usage: required [--mode M]", (core_str_t){0});
    }
    if (!parse_mode(words[1], &mode)) {
        return graphask_fail(state, GRAPHASK_EXIT_USAGE, "unknown mode", core_str_from_cstr(words[1]));
    }
    return graphask_ask_required(state, mode, out);
}

static int run_single_pkg(graphask_state *state, int count, const char *const *words, const graphask_writer *out) {
    if (count != 2) return graphask_fail(state, GRAPHASK_EXIT_USAGE, "expected one package", (core_str_t){0});
    if (strcmp(words[0], "parents") == 0) return graphask_ask_parents(state, core_str_from_cstr(words[1]), out);
    return graphask_ask_users(state, core_str_from_cstr(words[1]), out);
}

static int dispatch_query(graphask_state *state, int count, const char *const *words, const graphask_writer *out) {
    const char *command = words[0];
    if (strcmp(command, "parents") == 0 || strcmp(command, "users") == 0) {
        return run_single_pkg(state, count, words, out);
    }
    if (strcmp(command, "touched") == 0) {
        return count >= 2 ? graphask_ask_touched(state, count - 1, words + 1, out)
                          : graphask_fail(state, GRAPHASK_EXIT_USAGE, "usage: touched FILE...", (core_str_t){0});
    }
    if (strcmp(command, "tests") == 0) {
        return count >= 2 ? graphask_ask_tests(state, count - 1, words + 1, out)
                          : graphask_fail(state, GRAPHASK_EXIT_USAGE, "usage: tests PACKAGE...", (core_str_t){0});
    }
    return graphask_fail(state, GRAPHASK_EXIT_USAGE, "unknown command", core_str_from_cstr(command));
}

static int dispatch_info(graphask_state *state, int count, const char *const *words, const graphask_writer *out) {
    const char *command = words[0];
    if (strcmp(command, "required") == 0) return run_required(state, count - 1, words + 1, out);
    if (strcmp(command, "digest") == 0) {
        return count == 2 ? graphask_ask_digest(state, core_str_from_cstr(words[1]), out)
                          : graphask_fail(state, GRAPHASK_EXIT_USAGE, "usage: digest TARGET", (core_str_t){0});
    }
    if (strcmp(command, "targets") == 0) {
        return count == 1 ? graphask_ask_targets(state, out)
                          : graphask_fail(state, GRAPHASK_EXIT_USAGE, "usage: targets", (core_str_t){0});
    }
    if (strcmp(command, "deps") == 0) return graphask_ask_deps(state, count - 1, words + 1, out);
    return dispatch_query(state, count, words, out);
}

int graphask_run_args(graphask_state *state, int count, const char *const *words, const graphask_writer *out) {
    if (state == NULL || out == NULL || out->write == NULL) return GRAPHASK_EXIT_USAGE;
    state->error_buf[0] = '\0';
    if (count < 1 || words == NULL || words[0] == NULL) {
        return graphask_fail(state, GRAPHASK_EXIT_USAGE, "missing command", (core_str_t){0});
    }
    return dispatch_info(state, count, words, out);
}

int graphask_command(graphask_state *state, int count, const char *const *words, const graphask_writer *out) {
    int status;
    if (state == NULL || out == NULL || out->write == NULL) return GRAPHASK_EXIT_USAGE;
    if (count < 3 || words == NULL) {
        return graphask_fail(state, GRAPHASK_EXIT_USAGE,
                             "usage: graphask DIR COMMAND [ARG...]", (core_str_t){0});
    }
    status = graphask_load_dir(state, words[1], NULL);
    if (status != GRAPHASK_OK) return status;
    return graphask_run_args(state, count - 2, words + 2, out);
}
