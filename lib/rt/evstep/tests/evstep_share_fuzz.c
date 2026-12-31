#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evstep/tests/share.h"

enum { TAIL_VALUES = OUT_TAIL_MAX + 3 };

typedef struct share_model {
    ev_refusal reason;
    uint32_t count;
    uint32_t bytes;
    uint32_t swollen;
} share_model;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static lab_kit *share_kit;

static void require(bool holds) {
    if (!holds) abort();
}

static void model_one(share_model *model, uint8_t tail_bytes) {
    uint32_t len = (uint32_t)sizeof(pump_order) + tail_bytes;
    if (model->reason != EV_REFUSED_NONE) return;
    if (model->count == SHARE_MOST || model->bytes + len > SHARE_BYTES) {
        model->reason = EV_REFUSED_TOO_MANY_EMITS;
        return;
    }
    if (tail_bytes > OUT_TAIL_MAX) {
        model->reason = EV_REFUSED_BAD_LENGTH;
        return;
    }
    model->count++;
    model->bytes += len;
    model->swollen += (len + 7u) / 8u * 8u;
}

static share_model model_of(const share_order *order) {
    share_model model = {EV_REFUSED_NONE, 0, 0, 0};
    for (uint32_t index = 0; index < order->count; index++) model_one(&model, order->tails[index]);
    if (model.reason == EV_REFUSED_NONE && order->swell && model.swollen > SHARE_BYTES) model.reason = EV_REFUSED_INVALID_EMIT;
    return model;
}

static share_order order_of(const uint8_t *data, size_t size) {
    share_order order = {.swell = data[0] % 2u == 1u, .count = 0, .tails = {0}};
    for (size_t index = 1; index < size && order.count < GO_TAIL_MAX; index++) {
        order.tails[order.count] = data[index] % TAIL_VALUES;
        order.count++;
    }
    return order;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    share_order order;
    share_model model;
    evstep_rc result;
    if (size < 1) return 0;
    if (share_kit == NULL) share_kit = evstep_kit_open(&fill_application, EVWIRE_STRICT);
    require(share_kit->built == EVPLAN_OK);
    evstep_kit_reset(share_kit);
    order = order_of(data, size);
    model = model_of(&order);
    share_input(share_kit, &order);
    share_kit->area.cap = SHARE_BOUND + EV_STEP_REFUSAL_BYTES;
    result = evstep_kit_run(share_kit);
    require(result == (model.reason == EV_REFUSED_NONE ? EVSTEP_DONE : EVSTEP_REFUSED));
    require(share_kit->result.reason == model.reason);
    if (result == EVSTEP_DONE) require(share_kit->result.records == 1u + model.count && share_kit->area.used <= SHARE_BOUND);
    require(kit_guards_hold(share_kit));
    return 0;
}
