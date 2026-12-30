#ifndef SYSTEMS_TRADE_SUPPLY_SUPPLY_STAFF_TESTS_SUPPLY_STAFF_KIT_H
#define SYSTEMS_TRADE_SUPPLY_SUPPLY_STAFF_TESTS_SUPPLY_STAFF_KIT_H

#include <stdint.h>

#include "systems/trade/foreign/trade_foreign.h"
#include "systems/trade/supply/supply_staff/supply_staff.h"

typedef struct staff_kit_shift {
    uint8_t event;
    uint8_t position;
    uint8_t slot;
    uint8_t reserved;
    int32_t pay_cents;
} staff_kit_shift;

__attribute__((warn_unused_result)) supply_staff_book *staff_kit_book(void);
void staff_kit_reset(void);
void staff_kit_time(int64_t time_us);
void staff_kit_fold(uint16_t kind, const void *payload, uint32_t bytes);
void staff_kit_event(uint8_t event, int32_t night);
void staff_kit_frozen(uint8_t event, int32_t night);
void staff_kit_removed(uint8_t event);
void staff_kit_shift_put(const staff_kit_shift *shift, uint8_t flags, uint32_t person);
void staff_kit_shift_set(const staff_kit_shift *shift);
void staff_kit_shift_dropped(uint8_t event, uint8_t position, uint8_t slot);
__attribute__((warn_unused_result)) int64_t staff_kit_night_start(int32_t night);

#endif
