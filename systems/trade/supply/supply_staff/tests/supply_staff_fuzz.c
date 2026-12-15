#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/trade/supply/supply_staff/tests/supply_staff_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 5, NIGHT = 20000, EVENTS = 6, MODEL_PLACES = 4 };

static int64_t model_pay[EVENTS][MODEL_PLACES][MODEL_PLACES];
static int32_t model_night[EVENTS];
static bool model_removed[EVENTS];

static void model_reset(void) {
    for (uint32_t event = 0; event < EVENTS; event++) {
        model_night[event] = 0;
        model_removed[event] = false;
        for (uint32_t position = 0; position < MODEL_PLACES; position++) {
            for (uint32_t slot = 0; slot < MODEL_PLACES; slot++) model_pay[event][position][slot] = 0;
        }
    }
}

static void place(uint8_t event, int32_t night, bool frozen) {
    if (frozen) staff_kit_frozen(event, night);
    else staff_kit_event(event, night);
    model_night[event] = night;
    model_removed[event] = false;
}

static void step(const uint8_t *bytes) {
    uint8_t event = (bytes[1] % EVENTS) & UINT8_MAX;
    uint8_t position = (bytes[2] % MODEL_PLACES) & UINT8_MAX;
    uint8_t slot = (bytes[3] % MODEL_PLACES) & UINT8_MAX;
    int32_t pay = bytes[4] * 100;
    switch (bytes[0] % 5u) {
    case 0: place(event, NIGHT + bytes[4] % 3, false); break;
    case 1: place(event, NIGHT + bytes[4] % 3, true); break;
    case 2: staff_kit_removed(event); model_removed[event] = model_night[event] != 0 || model_removed[event]; break;
    case 3:
        staff_kit_shift_set(&(staff_kit_shift){.event = event, .position = position, .slot = slot, .pay_cents = pay});
        if (position != 0 && slot != 0) model_pay[event][position][slot] = pay;
        break;
    default: staff_kit_shift_dropped(event, position, slot); model_pay[event][position][slot] = 0; break;
    }
}

static int64_t model_on(int32_t night) {
    int64_t sum = 0;
    for (uint32_t event = 0; event < EVENTS; event++) {
        if (model_night[event] != night || model_removed[event]) continue;
        for (uint32_t position = 0; position < MODEL_PLACES; position++) {
            for (uint32_t slot = 0; slot < MODEL_PLACES; slot++) sum += model_pay[event][position][slot];
        }
    }
    return sum;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    staff_kit_reset();
    model_reset();
    for (size_t place = 0; place + STEP_BYTES <= size; place += STEP_BYTES) step(data + place);
    for (int32_t night = NIGHT; night < NIGHT + 3; night++) {
        if (supply_staff_pay_on(staff_kit_book(), night).cents != model_on(night)) abort();
    }
    if (staff_kit_book()->row_count > SUPPLY_STAFF_ROWS || staff_kit_book()->event_count > SUPPLY_STAFF_EVENTS) abort();
    return 0;
}
