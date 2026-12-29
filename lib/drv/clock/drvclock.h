#ifndef LIB_DRV_CLOCK_DRVCLOCK_H
#define LIB_DRV_CLOCK_DRVCLOCK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/mod/clock/catalog/clock_catalog.h"

enum { DRVCLOCK_BINDINGS = 32, DRVCLOCK_SECOND_MS = 1000, DRVCLOCK_NO_BINDING = 0xFFFF };

typedef struct drvclock_binding {
    uint16_t system;
    uint16_t tick_kind;
    uint16_t wake_kind;
    uint16_t reserved;
} drvclock_binding;

typedef struct drvclock_config {
    evhost *host;
    ports_clock_t mono;
    const drvclock_binding *bindings;
    uint16_t binding_count;
    uint8_t reserved[6];
} drvclock_config;

typedef struct drvclock_state {
    uint32_t due_s;
    uint32_t last_s;
    uint32_t asked_s;
    bool holding;
    bool ticked;
    uint8_t reserved[2];
} drvclock_state;

typedef struct drvclock {
    drvclock_config config;
    drvclock_binding bindings[DRVCLOCK_BINDINGS];
    drvclock_state states[DRVCLOCK_BINDINGS];
    drv_inlet inlet;
    _Alignas(8) unsigned char held[CLOCK_TICK_BYTES];
    uint64_t origin_ms;
    uint64_t reading_ms;
    uint32_t now_s;
    uint16_t front;
    bool started;
    bool stopped;
} drvclock;

__attribute__((warn_unused_result)) bool drvclock_init(drvclock *clock_driver, const drvclock_config *config);
__attribute__((warn_unused_result)) drv drvclock_driver(drvclock *clock_driver);
__attribute__((warn_unused_result)) uint32_t drvclock_due(const drvclock *clock_driver, uint16_t binding);
__attribute__((warn_unused_result)) uint32_t drvclock_last(const drvclock *clock_driver, uint16_t binding);
__attribute__((warn_unused_result)) bool drvclock_holding(const drvclock *clock_driver, uint16_t binding);

#endif
