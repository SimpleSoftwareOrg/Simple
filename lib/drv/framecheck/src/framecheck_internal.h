#ifndef LIB_DRV_FRAMECHECK_SRC_FRAMECHECK_INTERNAL_H
#define LIB_DRV_FRAMECHECK_SRC_FRAMECHECK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/framecheck/framecheck.h"

enum { FRAMECHECK_STEP_OK = 0 };

typedef struct framecheck_work {
    const framecheck_wanted *wanted;
    pngrows_info_t info;
    const unsigned char *frame;
    uint32_t frame_len;
    const unsigned char *reference;
    uint32_t reference_len;
} framecheck_work;

__attribute__((warn_unused_result)) drv_push_rc framecheck_push_entry(framecheck *driver, const framecheck_pending *entry);
void framecheck_answers_flush(framecheck *driver);
void framecheck_emit_done(framecheck *driver, const framecheck_done *record);
void framecheck_failure(framecheck_done *done, uint64_t request_num, uint8_t outcome);
void framecheck_execute(framecheck *driver, const framecheck_wanted *wanted, framecheck_done *done);
void framecheck_take_wanted(framecheck *driver, const evhost_delivery *delivery);
__attribute__((warn_unused_result)) bool framecheck_take(void *self, const evhost_delivery *delivery);
void framecheck_turn(void *self, const drv_turn *turn);
__attribute__((warn_unused_result)) uint32_t framecheck_idle_ms(const void *self);
__attribute__((warn_unused_result)) bool framecheck_busy(const void *self);

#endif
