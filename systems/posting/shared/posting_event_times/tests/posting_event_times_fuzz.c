#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/shared/posting_event_times/tests/posting_event_times_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 4, EVENTS = 6, NUMBERS = 8, TIMES = 5 };

static const int64_t fuzz_times[TIMES] = {INT64_MIN, 0, 1800000000000000, 3377836800000000, INT64_MAX};

typedef struct model_event {
    uint64_t fact_seq[6];
    uint64_t removed_seq;
} model_event;

static model_event model[EVENTS];

static void model_reset(void) {
    memset(model, 0, sizeof model);
}

static void model_take(uint32_t event, uint32_t kind, uint64_t source_seq) {
    model_event *held = &model[event];
    if (source_seq < held->removed_seq) return;
    if (kind < 6) {
        if (source_seq >= held->fact_seq[kind]) held->fact_seq[kind] = source_seq;
        return;
    }
    held->removed_seq = source_seq;
    for (uint32_t index = 0; index < 6; index++) {
        if (held->fact_seq[index] <= source_seq) held->fact_seq[index] = 0;
    }
}

static void model_check(uint32_t event) {
    for (uint32_t kind = 0; kind < 6; kind++) {
        bool held = model[event].fact_seq[kind] != 0;
        if (times_kit_holds(event, (posting_event_fact_kind)kind) != held) abort();
        if (held && times_kit_news(event, (posting_event_fact_kind)kind, model[event].fact_seq[kind] - 1)) abort();
        if (held && !times_kit_news(event, (posting_event_fact_kind)kind, model[event].fact_seq[kind])) abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    times_kit_reset();
    model_reset();
    for (size_t place = 0; place + STEP_BYTES <= size; place += STEP_BYTES) {
        uint32_t event = data[place] % EVENTS;
        uint32_t kind = data[place + 1u] % 7u;
        uint64_t source_seq = data[place + 2u] % NUMBERS + 1u;
        bool news;
        bool taken;
        times_kit_at(fuzz_times[data[place + 3u] % TIMES]);
        news = times_kit_news(event, (posting_event_fact_kind)kind, source_seq);
        taken = kind == 0 ? times_kit_set(event, source_seq, INT64_MAX)
                          : times_kit_put(event, (posting_event_fact_kind)kind, source_seq);
        if (news && !taken) abort();
        if (kind < 6 && taken != news) abort();
        model_take(event, kind, source_seq);
        model_check(event);
    }
    return 0;
}
