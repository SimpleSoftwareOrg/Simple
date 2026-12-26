#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>

#include "lib/io/posix_clock/posix_clock.h"
#include "tools/hwmeter/hwsys.h"

extern int32_t nanosleep(const struct timespec *request, struct timespec *left);
extern void (*sigset(int number, void (*handler)(int)))(int);

enum { HWSYS_SECOND_MS = 1000, HWSYS_MS_NS = 1000000 };

static volatile sig_atomic_t hwsys_stop;

static void hwsys_on_signal(int number) {
    (void)number;
    hwsys_stop = 1;
}

bool hwsys_catch_stop(void) {
    return sigset(SIGTERM, hwsys_on_signal) != SIG_ERR && sigset(SIGINT, hwsys_on_signal) != SIG_ERR;
}

static bool hwsys_stopping(void *ctx) {
    (void)ctx;
    return hwsys_stop != 0;
}

static int64_t hwsys_steady(posix_clock_t *clocks) {
    ports_clock_t steady = posix_clock_port(clocks);
    return (int64_t)steady.ops->now_ms(steady.ctx);
}

static bool hwsys_now(void *ctx, hwloop_now *now) {
    ports_wall_t wall = posix_wall_port(ctx);
    ports_wall_time_t utc;
    clock_t used = clock();
    if (used < 0 || wall.ops->now_utc(wall.ctx, &utc) != PORTS_WALL_OK) {
        return false;
    }
    now->steady_ms = hwsys_steady(ctx);
    now->utc_ms = utc.sec * HWSYS_SECOND_MS + utc.ms;
    now->self_us = (int64_t)used;
    return true;
}

static bool hwsys_wait_until(void *ctx, int64_t steady_ms) {
    int64_t left = steady_ms - hwsys_steady(ctx);
    while (left > 0 && hwsys_stop == 0) {
        struct timespec pause = {.tv_sec = left / HWSYS_SECOND_MS, .tv_nsec = left % HWSYS_SECOND_MS * HWSYS_MS_NS};
        if (nanosleep(&pause, NULL) != 0 && errno != EINTR) {
            return false;
        }
        left = steady_ms - hwsys_steady(ctx);
    }
    return true;
}

static bool hwsys_write(void *ctx, core_str_t text) {
    (void)ctx;
    return fwrite(text.ptr, 1, text.len, stdout) == text.len && fflush(stdout) == 0;
}

static bool hwsys_complain(void *ctx, core_str_t text) {
    (void)ctx;
    return fwrite(text.ptr, 1, text.len, stderr) == text.len;
}

_Static_assert(CLOCKS_PER_SEC == 1000000, "clock() counts microseconds");

const hwloop_ops hwsys_running = {hwsys_now, hwsys_wait_until, hwsys_write, hwsys_complain, hwsys_stopping};
