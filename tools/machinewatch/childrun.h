#ifndef TOOLS_MACHINEWATCH_CHILDRUN_H
#define TOOLS_MACHINEWATCH_CHILDRUN_H

#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { CHILDRUN_PATH_ROOM = 1024 };

typedef uint64_t (*childrun_clock_fn)(void *ctx);

typedef struct childrun_spec {
    char *const *argv;
    char *out;
    size_t out_cap;
    uint64_t timeout_ms;
    bool quiet;
    bool merge_err_if_blank;
    bool err_tail;
    childrun_clock_fn now_ms;
    void *now_ctx;
} childrun_spec;

typedef struct childrun_result {
    int32_t code;
    bool started;
    bool timed_out;
    size_t len;
} childrun_result;

typedef struct childrun_pair {
    char *const *give_argv;
    char *const *take_argv;
    uint64_t timeout_ms;
    const volatile sig_atomic_t *stop_sig;
    bool timed_out;
    childrun_clock_fn now_ms;
    void *now_ctx;
} childrun_pair;

bool childrun_find_exe(const char *name, char *out, size_t cap);
childrun_result childrun_run(const childrun_spec *spec);
int32_t childrun_pump(childrun_pair *pair);

#endif
