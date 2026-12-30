#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/loop/drvport.h"
#include "lib/drv/loop/src/drvloop_internal.h"

static bool has_host(const drv_inlet *inlet) { return inlet != NULL && inlet->host != NULL; }

static void stop(drv_inlet *inlet, evhost_rc cause) {
    inlet->last_rc = core_at_most_u8(cause, UINT8_MAX);
    evhost_stop(inlet->host);
}

static bool can_hold(const drv_inlet *inlet, const evhost_input *input) {
    if (inlet->bytes == NULL || input->len > inlet->capacity) return false;
    return input->payload != NULL || input->len == 0;
}

static void hold(drv_inlet *inlet, const evhost_input *input) {
    if (input->len > 0) memcpy(inlet->bytes, input->payload, input->len);
    inlet->held_len = input->len;
    inlet->held_system = input->system;
    inlet->held_kind = input->kind;
    inlet->holding = true;
}

static drv_push_rc said(const drv_inlet *inlet) {
    if (inlet->last_rc == EVHOST_OK) return DRV_PUSHED;
    return inlet->last_rc == EVHOST_FULL && inlet->holding ? DRV_HELD : DRV_STOPPED;
}

void drv_inlet_give(drv_inlet *inlet, const evhost_input *input) {
    evhost_rc pushed;
    if (!has_host(inlet)) return;
    if (input == NULL || inlet->holding) {
        stop(inlet, EVHOST_ARG);
        return;
    }
    pushed = evhost_push(inlet->host, input);
    inlet->last_rc = core_at_most_u8(pushed, UINT8_MAX);
    if (pushed == EVHOST_FULL && can_hold(inlet, input)) hold(inlet, input);
    else if (pushed != EVHOST_OK) stop(inlet, pushed);
}

static evhost_rc push_held(drv_inlet *inlet) {
    evhost_input input = {.system = inlet->held_system, .kind = inlet->held_kind, .len = inlet->held_len,
                          .payload = inlet->bytes};
    evhost_rc pushed = evhost_push(inlet->host, &input);
    inlet->last_rc = core_at_most_u8(pushed, UINT8_MAX);
    return pushed;
}

void drv_inlet_give_again(drv_inlet *inlet) {
    evhost_rc pushed;
    if (!has_host(inlet) || !inlet->holding) return;
    if (inlet->bytes == NULL || inlet->held_len > inlet->capacity) {
        stop(inlet, EVHOST_ARG);
        return;
    }
    pushed = push_held(inlet);
    if (pushed == EVHOST_FULL) return;
    if (pushed != EVHOST_OK) {
        stop(inlet, pushed);
        return;
    }
    inlet->holding = false;
    inlet->held_len = 0;
}

drv_push_rc drv_inlet_push(drv_inlet *inlet, const evhost_input *input) {
    if (!has_host(inlet)) return DRV_STOPPED;
    drv_inlet_give(inlet, input);
    return said(inlet);
}

drv_push_rc drv_inlet_retry(drv_inlet *inlet) {
    if (!has_host(inlet)) return DRV_STOPPED;
    if (!inlet->holding) return DRV_PUSHED;
    drv_inlet_give_again(inlet);
    return said(inlet);
}

bool drv_inlet_holding(const drv_inlet *inlet) {
    return inlet != NULL && inlet->holding;
}
