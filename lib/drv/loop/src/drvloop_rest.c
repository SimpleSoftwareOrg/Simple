#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/loop/drvloop.h"

void drvloop_shut(drvloop *loop, bool shut) {
    if (loop != NULL) loop->shut = shut;
}

void drvloop_hurry(drvloop *loop, bool hurry) {
    if (loop != NULL) loop->hurry = hurry;
}

void drvloop_indoors(drvloop *loop, bool indoors) {
    if (loop != NULL) loop->indoors = indoors;
}

bool drvloop_is_busy(const drvloop *loop) {
    if (loop == NULL) return false;
    for (uint8_t index = 0; index < loop->config.driver_count; index++) {
        const drv *driver = &loop->drivers[index];
        if (driver->busy(driver->self)) return true;
    }
    return false;
}

void drvloop_let_go(drvloop *loop, drv_patience patience) {
    if (loop == NULL) return;
    for (uint8_t index = 0; index < loop->config.driver_count; index++) {
        const drv *driver = &loop->drivers[index];
        if (driver->let_go != NULL) driver->let_go(driver->self, patience);
    }
}

bool drvloop_calm(const drvloop *loop, drv_patience patience) {
    if (loop == NULL || drvloop_is_busy(loop)) return false;
    for (uint8_t index = 0; index < loop->config.driver_count; index++) {
        const drv *driver = &loop->drivers[index];
        if (driver->calm != NULL && !driver->calm(driver->self, patience)) return false;
    }
    return true;
}

static bool host_rests(const drvloop *loop) {
    if (loop->stopped || loop->work_left || loop->low_space) return false;
    return loop->host_rc == EVHOST_IDLE && !evhost_has_input(loop->config.host);
}

bool drvloop_rests(const drvloop *loop) {
    if (loop == NULL || loop->config.host == NULL || !host_rests(loop) || drvloop_is_busy(loop)) return false;
    for (uint8_t index = 0; index < loop->config.driver_count; index++) {
        const drv *driver = &loop->drivers[index];
        if (driver->rests != NULL && !driver->rests(driver->self)) return false;
    }
    return true;
}
