#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "systems/trade/supply/supply_staff/tests/supply_staff_kit.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 6, NIGHT = 20000, EVENTS = 6, MODEL_PLACES = 4, TIMES = 4 };

static int64_t model_pay[EVENTS][MODEL_PLACES][MODEL_PLACES];
static int64_t model_row_time[EVENTS][MODEL_PLACES][MODEL_PLACES];
static int32_t model_night[EVENTS];
static bool model_removed[EVENTS];
static int64_t model_event_time[EVENTS];

static void model_reset(void) {
    for (uint32_t event = 0; event < EVENTS; event++) {
        model_night[event] = 0;
        model_removed[event] = false;
        model_event_time[event] = 0;
        for (uint32_t position = 0; position < MODEL_PLACES; position++) {
            for (uint32_t slot = 0; slot < MODEL_PLACES; slot++) {
                model_pay[event][position][slot] = 0;
                model_row_time[event][position][slot] = INT64_MIN;
            }
        }
    }
}

static void place(uint8_t event, int32_t night, bool frozen, int64_t time_us) {
    if (frozen) staff_kit_frozen(event, night);
    else staff_kit_event(event, night);
    if (time_us < model_event_time[event]) return;
    model_event_time[event] = time_us;
    model_night[event] = night;
    model_removed[event] = false;
}

static void remove_event(uint8_t event, int64_t time_us) {
    staff_kit_removed(event);
    if (time_us < model_event_time[event]) return;
    model_event_time[event] = time_us;
    model_removed[event] = true;
}

static void put_row(const staff_kit_shift *shift, bool dropped, int64_t time_us) {
    if (dropped) staff_kit_shift_dropped(shift->event, shift->position, shift->slot);
    else staff_kit_shift_set(shift);
    if (shift->position == 0 || shift->slot == 0 || time_us < model_row_time[shift->event][shift->position][shift->slot]) return;
    model_row_time[shift->event][shift->position][shift->slot] = time_us;
    model_pay[shift->event][shift->position][shift->slot] = dropped ? 0 : shift->pay_cents;
}

static void step(const uint8_t *bytes) {
    uint8_t event = (bytes[1] % EVENTS) & UINT8_MAX;
    int32_t pay_cents = bytes[4] == 0 ? STAFF_PAY_NONE : (bytes[4] == 1 ? 0 : bytes[4] * 100);
    staff_kit_shift shift = {.event = event, .position = (bytes[2] % MODEL_PLACES) & UINT8_MAX,
                             .slot = (bytes[3] % MODEL_PLACES) & UINT8_MAX, .pay_cents = pay_cents};
    int64_t time_us = bytes[5] % TIMES;
    staff_kit_time(time_us);
    switch (bytes[0] % 5u) {
    case 0: place(event, NIGHT + bytes[4] % 3, false, time_us); break;
    case 1: place(event, NIGHT + bytes[4] % 3, true, time_us); break;
    case 2: remove_event(event, time_us); break;
    case 3: put_row(&shift, false, time_us); break;
    default: put_row(&shift, true, time_us); break;
    }
}

static void model_event_on(uint32_t event, int64_t *cents, uint32_t *no_pay) {
    for (uint32_t position = 0; position < MODEL_PLACES; position++) {
        for (uint32_t slot = 0; slot < MODEL_PLACES; slot++) {
            int64_t pay = model_pay[event][position][slot];
            if (pay < 0) (*no_pay)++;
            else *cents += pay;
        }
    }
}

static void model_on(int32_t night, int64_t *cents, uint32_t *no_pay) {
    *cents = 0;
    *no_pay = 0;
    for (uint32_t event = 0; event < EVENTS; event++) {
        if (model_night[event] != night || model_removed[event]) continue;
        model_event_on(event, cents, no_pay);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    staff_kit_reset();
    model_reset();
    for (size_t place = 0; place + STEP_BYTES <= size; place += STEP_BYTES) step(data + place);
    for (int32_t night = NIGHT; night < NIGHT + 3; night++) {
        supply_staff_pay got = supply_staff_pay_on(staff_kit_book(), night);
        int64_t want_cents = 0;
        uint32_t want_no_pay = 0;
        model_on(night, &want_cents, &want_no_pay);
        if (got.cents != want_cents || got.no_pay != want_no_pay) abort();
    }
    if (staff_kit_book()->row_count > SUPPLY_STAFF_ROWS || staff_kit_book()->event_count > SUPPLY_STAFF_EVENTS) abort();
    return 0;
}
