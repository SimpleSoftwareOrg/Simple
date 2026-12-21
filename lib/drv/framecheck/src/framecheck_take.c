#include <string.h>

#include "lib/drv/framecheck/src/framecheck_internal.h"

static uint64_t framecheck_peek_request_num(const evhost_delivery *delivery) {
    uint64_t request_num = 0u;
    if (delivery->payload != NULL && delivery->head.len >= sizeof request_num) {
        memcpy(&request_num, delivery->payload, sizeof request_num);
    }
    return request_num;
}

void framecheck_take_wanted(framecheck *driver, const evhost_delivery *delivery) {
    framecheck_done done;
    framecheck_wanted wanted;
    uint64_t request_num = framecheck_peek_request_num(delivery);
    if (delivery->payload == NULL || delivery->head.len != sizeof wanted) {
        framecheck_failure(&done, request_num, FRAMECHECK_REQUEST_BAD);
        framecheck_emit_done(driver, &done);
        return;
    }
    memcpy(&wanted, delivery->payload, sizeof wanted);
    framecheck_execute(driver, &wanted, &done);
    framecheck_emit_done(driver, &done);
}

bool framecheck_take(void *self, const evhost_delivery *delivery) {
    framecheck *driver = self;
    if (driver == NULL || !driver->ready || delivery == NULL) {
        return false;
    }
    if (delivery->again || delivery->system != driver->config.kinds.system) {
        return true;
    }
    if (delivery->head.kind == driver->config.kinds.wanted_kind) {
        framecheck_take_wanted(driver, delivery);
    }
    return true;
}
