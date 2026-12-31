#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/drv/alivebeat/alivebeat.h"

enum { STEP_BITS = 3, STEP_MASK = 7, TIMES = 5, BEGIN_MS = 1000 };

typedef enum { READY, TURN, APPEND_GOOD, APPEND_FAILED, SEND, SEND_AGAIN, STOPPING, REFUSE } step;

typedef struct asked {
    const char *watchdog_us;
    uint64_t least_ms;
} asked;

typedef struct facts {
    uint64_t least_ms;
    uint64_t now_ms;
    uint64_t taken_ms;
    uint32_t attempts;
    bool ready_asked;
    bool ready_taken;
    bool stopping_tried;
    bool turned;
    bool failed;
    bool refuse;
} facts;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool beat_owed(const facts *seen) {
    return seen->ready_taken && !seen->stopping_tried && seen->turned && !seen->failed && seen->least_ms != 0 &&
           seen->now_ms - seen->taken_ms >= seen->least_ms;
}

static bool ready_owed(const facts *seen) {
    return seen->ready_asked && !seen->ready_taken && !seen->stopping_tried;
}

static bool hear(void *context, core_str_t place, core_str_t words) {
    facts *seen = context;
    bool taken = !seen->refuse;
    bool ready = core_str_eq(words, core_str_from_cstr("READY=1"));
    bool stopping = core_str_eq(words, core_str_from_cstr("STOPPING=1"));
    require(core_str_eq(place, core_str_from_cstr("@alive")) && !seen->stopping_tried);
    if (ready) require(ready_owed(seen));
    if (!ready && !stopping) require(core_str_eq(words, core_str_from_cstr("WATCHDOG=1")) && beat_owed(seen));
    seen->attempts++;
    seen->refuse = false;
    seen->stopping_tried = stopping;
    if (!taken) return false;
    seen->ready_taken = seen->ready_taken || ready;
    seen->taken_ms = seen->now_ms;
    seen->turned = false;
    return true;
}

static void send_now(alivebeat *beat, facts *seen) {
    bool owed = ready_owed(seen) || beat_owed(seen);
    alivebeat_send(beat, seen->now_ms);
    require(seen->attempts == (owed ? 1u : 0u));
}

static void stop_now(alivebeat *beat, facts *seen) {
    bool owed = !seen->stopping_tried;
    bool expected = owed && !seen->refuse;
    require(alivebeat_stopping(beat) == expected);
    require(seen->attempts == (owed ? 1u : 0u));
}

static void append_now(alivebeat *beat, facts *seen, bool good) {
    seen->failed = !good;
    alivebeat_appended(beat, good);
}

static void take_step(alivebeat *beat, facts *seen, step kind) {
    if (kind == READY) {
        seen->ready_asked = true;
        alivebeat_ready(beat);
    }
    if (kind == TURN) {
        seen->turned = true;
        alivebeat_turn_done(beat);
    }
    if (kind == APPEND_GOOD || kind == APPEND_FAILED) append_now(beat, seen, kind == APPEND_GOOD);
    if (kind == SEND || kind == SEND_AGAIN) send_now(beat, seen);
    if (kind == STOPPING) stop_now(beat, seen);
    if (kind == REFUSE) seen->refuse = true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const asked times[TIMES] = {{"0", 0}, {"1", 1}, {"2000", 1}, {"4000", 2}, {"30s", 0}};
    facts seen = {.now_ms = BEGIN_MS};
    alivebeat_settings settings = {.place = core_str_from_cstr("@alive"), .port = {&seen, hear}};
    alivebeat beat;
    if (size == 0) return 0;
    seen.least_ms = times[data[0] % TIMES].least_ms;
    settings.watchdog_us = core_str_from_cstr(times[data[0] % TIMES].watchdog_us);
    alivebeat_init(&beat, &settings);
    for (size_t index = 1; index < size; index++) {
        step kind = (step)(data[index] & STEP_MASK);
        seen.now_ms += data[index] >> STEP_BITS;
        seen.attempts = 0;
        take_step(&beat, &seen, kind);
        if (kind != SEND && kind != SEND_AGAIN && kind != STOPPING) require(seen.attempts == 0);
    }
    return 0;
}
