#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/posting/shared/posting_event_times/tests/posting_event_times_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 3, EVENTS = 6, TIMES = 8 };

typedef struct model_event {
    int64_t time_us[6];
    int64_t removed_us;
} model_event;

static model_event model[EVENTS];

static void model_reset(void) {
    for (uint32_t event = 0; event < EVENTS; event++) {
        model[event].removed_us = -1;
        for (uint32_t kind = 0; kind < 6; kind++) model[event].time_us[kind] = -1;
    }
}

static void model_take(uint32_t event, uint32_t kind, int64_t time_us) {
    model_event *held = &model[event];
    if (time_us < held->removed_us) return;
    if (kind < 6) {
        if (time_us >= held->time_us[kind]) held->time_us[kind] = time_us;
        return;
    }
    held->removed_us = time_us;
    for (uint32_t index = 0; index < 6; index++) {
        if (held->time_us[index] <= time_us) held->time_us[index] = -1;
    }
}

static void model_check(uint32_t event) {
    for (uint32_t kind = 0; kind < 6; kind++) {
        bool held = model[event].time_us[kind] >= 0;
        if (times_kit_holds(event, (posting_event_fact_kind)kind) != held) abort();
        if (held && times_kit_news(event, (posting_event_fact_kind)kind, model[event].time_us[kind] - 1)) abort();
        if (held && !times_kit_news(event, (posting_event_fact_kind)kind, model[event].time_us[kind])) abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    times_kit_reset();
    model_reset();
    for (size_t place = 0; place + STEP_BYTES <= size; place += STEP_BYTES) {
        uint32_t event = data[place] % EVENTS;
        uint32_t kind = data[place + 1u] % 7u;
        int64_t time_us = data[place + 2u] % TIMES;
        bool news = times_kit_news(event, (posting_event_fact_kind)kind, time_us);
        bool taken = kind == 0 ? times_kit_set(event, time_us, INT64_MAX)
                               : times_kit_put(event, (posting_event_fact_kind)kind, time_us);
        if (news && !taken) abort();
        if (kind < 6 && taken != news) abort();
        model_take(event, kind, time_us);
        model_check(event);
    }
    return 0;
}
