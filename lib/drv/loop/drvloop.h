#ifndef LIB_DRV_LOOP_DRVLOOP_H
#define LIB_DRV_LOOP_DRVLOOP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"
#include "lib/io/reqtime/reqtime.h"

enum { DRVLOOP_DRIVERS = 16, DRVLOOP_BINDINGS = 192, DRVLOOP_WAIT_MAX_MS = 1000, DRVLOOP_WATCHES = 32 };

enum { DRVLOOP_RUN_STEPS = 64 };

enum { DRVLOOP_SLOW_MS = 50, DRVLOOP_SLOW_EVERY_MS = 60000 };

typedef enum { DRVLOOP_OK = 0, DRVLOOP_ARG, DRVLOOP_HOST, DRVLOOP_DRIVER, DRVLOOP_LOW_SPACE } drvloop_rc;

typedef struct drvloop_wait_ops {
    void (*wait)(void *context, drv_watch *watches, uint32_t count, uint32_t timeout_ms);
} drvloop_wait_ops;

typedef struct drvloop_wait_port {
    void *context;
    const drvloop_wait_ops *ops;
} drvloop_wait_port;

typedef struct drvloop_slow_port {
    void *context;
    void (*say)(void *context, uint8_t driver, uint32_t millis);
} drvloop_slow_port;

typedef struct drvloop_config {
    evhost *host;
    ports_clock_t mono;
    const drv *drivers;
    const drv_binding *bindings;
    uint8_t driver_count;
    uint8_t outside;
    uint16_t binding_count;
    drvloop_wait_port wait;
} drvloop_config;

typedef struct drvloop {
    drvloop_config config;
    drvloop_slow_port slow;
    reqtime *times;
    drv drivers[DRVLOOP_DRIVERS];
    drv_binding bindings[DRVLOOP_BINDINGS];
    drv_watch watches[DRVLOOP_WATCHES];
    uint32_t watch_offset[DRVLOOP_DRIVERS];
    uint32_t watch_count[DRVLOOP_DRIVERS];
    uint32_t watch_overflows;
    uint64_t last_seq[EV_MAX_SYSTEMS];
    uint64_t turn_ended_ms[DRVLOOP_DRIVERS];
    uint64_t slow_said_ms[DRVLOOP_DRIVERS];
    uint64_t outside_ms;
    uint64_t outside_told_ms[DRVLOOP_DRIVERS];
    evhost_rc host_rc;
    bool stopped;
    bool low_space;
    bool work_left;
    bool shut;
    bool hurry;
    bool indoors;
} drvloop;

__attribute__((warn_unused_result)) bool drvloop_init(drvloop *loop, const drvloop_config *config);
__attribute__((warn_unused_result)) bool drvloop_tell_slow(drvloop *loop, const drvloop_slow_port *slow);
void drvloop_time(drvloop *loop, reqtime *times);
__attribute__((warn_unused_result)) bool drvloop_take(drvloop *loop, const evhost_delivery *delivery);
__attribute__((warn_unused_result)) bool drvloop_deliver(const evhost_outlet *outlet, const evhost_delivery *delivery);
__attribute__((warn_unused_result)) drvloop_rc drvloop_turn(drvloop *loop);
void drvloop_stay_awake(drvloop *loop);
__attribute__((warn_unused_result)) uint32_t drvloop_wait_ms(const drvloop *loop);
void drvloop_shut(drvloop *loop, bool shut);
void drvloop_hurry(drvloop *loop, bool hurry);
void drvloop_indoors(drvloop *loop, bool indoors);
__attribute__((warn_unused_result)) bool drvloop_is_busy(const drvloop *loop);
__attribute__((warn_unused_result)) bool drvloop_calm(const drvloop *loop);
__attribute__((warn_unused_result)) bool drvloop_rests(const drvloop *loop);

#endif
