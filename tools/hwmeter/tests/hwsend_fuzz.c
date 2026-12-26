#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tools/hwmeter/tests/hwhub.h"
#include "tools/hwmeter/tests/hwtree.h"

enum { FUZZ_START_MS = 7300, FUZZ_STOP_MS = 10300, FUZZ_UTC_MS = 1000000, FUZZ_WISH_CAP = 128 };

static hwline fuzz_in;
static hwline fuzz_out;
static hwevent fuzz_event;
static unsigned char fuzz_frame[MEASUREFRAME_MOST_BYTES];
static unsigned char fuzz_again[MEASUREFRAME_MOST_BYTES];
static int64_t fuzz_steady_ms;
static int64_t fuzz_last_ms;
static hwhub fuzz_hub;
static hwloop fuzz_loop;
static hwsend fuzz_send;
static char fuzz_wish[FUZZ_WISH_CAP];
static char fuzz_usage[128];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void hwsend_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool fuzz_now(void *ctx, hwloop_now *now) {
    (void)ctx;
    *now = (hwloop_now){fuzz_steady_ms, FUZZ_UTC_MS + fuzz_steady_ms, fuzz_steady_ms * 4};
    return true;
}

static bool fuzz_wait(void *ctx, int64_t steady_ms) {
    int64_t diff = steady_ms - fuzz_last_ms;
    (void)ctx;
    hwsend_fuzz_require(steady_ms % 100 == 0 && diff > 0 && diff <= 1000);
    fuzz_last_ms = steady_ms;
    fuzz_steady_ms = steady_ms;
    (void)snprintf(fuzz_usage, sizeof fuzz_usage, "usage_usec %lld\nnr_periods 0\nnr_throttled 0\n", (long long)steady_ms * 1500);
    hwtree_put("/sys/fs/cgroup/work/box/cpu.stat", fuzz_usage);
    return true;
}

static bool fuzz_ignore(void *ctx, core_str_t text) {
    (void)ctx;
    (void)text;
    return true;
}

static bool fuzz_stop(void *ctx) {
    (void)ctx;
    return fuzz_steady_ms >= FUZZ_STOP_MS;
}

static const hwloop_ops fuzz_ops = {fuzz_now, fuzz_wait, fuzz_ignore, fuzz_ignore, fuzz_stop};

static void hwsend_fuzz_fill(const uint8_t *data, size_t size) {
    uint64_t raw = 0;
    memset(&fuzz_in, 0, sizeof fuzz_in);
    fuzz_in.fold = (hwline_fold)(1u + (size > 0u ? data[0] % 4u : 0u));
    fuzz_in.seen = size > 1u ? data[1] : 1u;
    fuzz_in.span_ms = size > 2u ? (uint32_t)data[2] * 10u : 1000u;
    if (size >= 8u) {
        memcpy(&raw, data, sizeof raw);
    }
    fuzz_in.at_ms = (int64_t)(raw & ((UINT64_C(1) << 50u) - 1u));
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        size_t offset = (size_t)(column + 1u) * sizeof(int64_t);
        int64_t value = HWLINE_UNKNOWN;
        if (offset + sizeof value <= size) {
            memcpy(&value, data + offset, sizeof value);
        }
        fuzz_in.value[column] = value < 0 ? HWLINE_UNKNOWN : value;
    }
}

static void hwsend_fuzz_line(const uint8_t *data, size_t size) {
    measureframe_record record;
    uint32_t written = 0;
    hwsend_fuzz_fill(data, size);
    hwsend_fuzz_require(hwevent_write(&fuzz_in, 1, &fuzz_event, &record));
    hwsend_fuzz_require(measureframe_write(fuzz_frame, &written, &record) == MEASUREFRAME_OK);
    hwsend_fuzz_require(measureframe_read(fuzz_frame, written, &record) == MEASUREFRAME_OK);
    hwsend_fuzz_require(hwevent_read(&record, &fuzz_out));
    hwsend_fuzz_require(fuzz_out.at_ms == fuzz_in.at_ms && fuzz_out.span_ms == fuzz_in.span_ms);
    hwsend_fuzz_require(fuzz_out.seen == fuzz_in.seen && fuzz_out.fold == fuzz_in.fold);
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        hwsend_fuzz_require(fuzz_out.value[column] == fuzz_in.value[column]);
    }
}

static void hwsend_fuzz_frame(const uint8_t *data, size_t size) {
    measureframe_record record;
    uint32_t written = 0;
    if (size > sizeof fuzz_frame) {
        size = sizeof fuzz_frame;
    }
    if (measureframe_read(data, (uint32_t)size, &record) != MEASUREFRAME_OK) {
        return;
    }
    if (!hwevent_read(&record, &fuzz_out) || record.time_us < 0 || record.time_us % 1000 != 0) {
        return;
    }
    measure_machine fixed;
    memcpy(&fixed, record.bytes, sizeof fixed);
    hwsend_fuzz_require(hwevent_write(&fuzz_out, fixed.source, &fuzz_event, &record));
    hwsend_fuzz_require(measureframe_write(fuzz_again, &written, &record) == MEASUREFRAME_OK);
    hwsend_fuzz_require(written == size && memcmp(fuzz_again, data, size) == 0);
}

static void hwsend_fuzz_wish_run(const uint8_t *data, size_t size) {
    static char words[5][16] = {"hwmeter", "send", "1", "hub.sock", "/work/box"};
    char *arguments[5] = {words[0], words[1], words[2], words[3], words[4]};
    size_t copy = size < FUZZ_WISH_CAP - 1u ? size : FUZZ_WISH_CAP - 1u;
    memset(&fuzz_hub, 0, sizeof fuzz_hub);
    memset(fuzz_wish, 0, sizeof fuzz_wish);
    if (copy > 0u) {
        memcpy(fuzz_wish, data, copy);
    }
    fuzz_hub.is_there = true;
    fuzz_hub.takes = true;
    fuzz_hub.wish = fuzz_wish;
    fuzz_hub.piece = size > 0u ? (size_t)data[0] + 1u : 1u;
    fuzz_steady_ms = FUZZ_START_MS;
    fuzz_last_ms = FUZZ_START_MS;
    memset(&fuzz_loop.heat, 0, sizeof fuzz_loop.heat);
    fuzz_loop.ops = &fuzz_ops;
    fuzz_loop.reader.ops = &hwtree_ops;
    fuzz_send.loop = &fuzz_loop;
    fuzz_send.sys = &hwhub_sys;
    fuzz_send.sys_context = &fuzz_hub;
    hwtree_host();
    hwsend_fuzz_require(hwsend_main(5, arguments, &fuzz_send) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    hwsend_fuzz_line(data, size);
    hwsend_fuzz_frame(data, size);
    hwsend_fuzz_wish_run(data, size);
    return 0;
}
