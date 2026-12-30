#ifndef LIB_DRV_LOOP_DRVPORT_H
#define LIB_DRV_LOOP_DRVPORT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evhost/evhost.h"

typedef enum { DRV_PUSHED = 0, DRV_HELD, DRV_STOPPED } drv_push_rc;

typedef struct drv_watch {
    int32_t descriptor;
    uint8_t interest;
    uint8_t ready;
    uint8_t reserved[2];
} drv_watch;

typedef enum {
    DRV_WATCH_READ = 1,
    DRV_WATCH_WRITE = 2,
    DRV_WATCH_BOTH = 3,
    DRV_WATCH_HANGUP = 4
} drv_watch_interest;

typedef uint32_t (*drv_report_fn)(const void *self, drv_watch *watches, uint32_t capacity);

typedef struct drv_turn {
    uint32_t wait_ms;
    uint32_t away_ms;
    uint64_t starts;
    bool accept;
    bool low_space;
    bool indoors;
    bool shut;
    uint32_t outside_ms;
    const drv_watch *watches;
    uint32_t watch_count;
} drv_turn;

typedef struct drv_inlet {
    evhost *host;
    unsigned char *bytes;
    uint32_t capacity;
    uint32_t held_len;
    uint16_t held_system;
    uint16_t held_kind;
    bool holding;
    uint8_t last_rc;
    uint8_t reserved[2];
} drv_inlet;

typedef enum { DRV_WAITS = 0, DRV_WAITS_FOR_NO_REQUEST, DRV_WAITS_FOR_NO_ANSWER, DRV_WAITS_FOR_NO_UPLOAD } drv_patience;

typedef struct drv {
    void *self;
    bool (*take)(void *self, const evhost_delivery *delivery);
    uint32_t (*idle_ms)(const void *self);
    void (*turn)(void *self, const drv_turn *turn);
    bool (*busy)(const void *self);
    drv_inlet *inlet;
    drv_report_fn report;
    uint32_t watch_max;
    bool (*rests)(const void *self);
    bool (*calm)(const void *self, drv_patience patience);
    void (*let_go)(void *self, drv_patience patience);
} drv;

typedef struct drv_open {
    uint32_t fresh;
    uint32_t answered;
} drv_open;

typedef struct drv_binding {
    uint16_t system;
    uint16_t kind;
    uint8_t driver;
    uint8_t reserved[3];
} drv_binding;

__attribute__((warn_unused_result)) drv_push_rc drv_inlet_push(drv_inlet *inlet, const evhost_input *input);
__attribute__((warn_unused_result)) drv_push_rc drv_inlet_retry(drv_inlet *inlet);
void drv_inlet_give(drv_inlet *inlet, const evhost_input *input);
void drv_inlet_give_again(drv_inlet *inlet);
__attribute__((warn_unused_result)) bool drv_inlet_holding(const drv_inlet *inlet);

#endif
