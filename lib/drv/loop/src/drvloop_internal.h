#ifndef LIB_DRV_LOOP_SRC_DRVLOOP_INTERNAL_H
#define LIB_DRV_LOOP_SRC_DRVLOOP_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/loop/drvloop.h"
#include "lib/drv/loop/drvport.h"

enum { DRVLOOP_SECOND_MS = 1000 };

__attribute__((warn_unused_result)) drv_push_rc drvport_offer(drv_inlet *inlet, const evhost_input *input, evhost_rc *result);
__attribute__((warn_unused_result)) drv_push_rc drvport_resend(drv_inlet *inlet, evhost_rc *result);

__attribute__((warn_unused_result)) int64_t drvloop_now(const drvloop *loop);
__attribute__((warn_unused_result)) drvloop_rc drvloop_stop(drvloop *loop, evhost_rc result);
__attribute__((warn_unused_result)) drvloop_rc drvloop_stopped_code(evhost_rc result);
void drvloop_offer_first(drvloop *loop);

#endif
