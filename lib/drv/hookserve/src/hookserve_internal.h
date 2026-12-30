#ifndef LIB_DRV_HOOKSERVE_SRC_HOOKSERVE_INTERNAL_H
#define LIB_DRV_HOOKSERVE_SRC_HOOKSERVE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/hookserve/hookserve.h"

__attribute__((warn_unused_result)) uint64_t hookserve_now(const hookserve *driver);
__attribute__((warn_unused_result)) uint64_t hookserve_later(uint64_t moment, uint64_t span);
__attribute__((warn_unused_result)) bool hookserve_late(const hookserve *driver, uint32_t index);
void hookserve_close(hookserve *driver, uint32_t index);
void hookserve_service(hookserve *driver, uint32_t index);
void hookserve_accept(hookserve *driver);
void hookserve_wipe_key(hookserve *driver);
void hookserve_restart(hookserve *driver, uint64_t starts);
void hookserve_timeout_close(hookserve *driver, uint32_t index);
void hookserve_note_result(hookserve *driver, uint8_t product, hooks_result_t result);
void hookserve_note_limited(hookserve *driver, uint8_t product);
void hookserve_note_timeout(hookserve *driver, uint8_t product);
__attribute__((warn_unused_result)) uint8_t hookserve_product_byte(hooks_product_t product);
void hookserve_answer_stored(hookserve *driver, uint32_t index);
void hookserve_answer_challenge(hookserve *driver, uint32_t index, size_t length);
void hookserve_refuse_with(hookserve *driver, uint32_t index, uint16_t status, uint8_t product);
void hookserve_refuse_limited(hookserve *driver, uint32_t index, uint8_t product);
void hookserve_send(hookserve *driver, uint32_t index);
void hookserve_check_body(hookserve *driver, uint32_t index);
void hookserve_check_handshake(hookserve *driver, uint32_t index);
void hookserve_store_body(hookserve *driver, uint32_t index, uint8_t product);
void hookserve_read_head(hookserve *driver, uint32_t index);
void hookserve_begin_body(hookserve *driver, uint32_t index);
void hookserve_read_body(hookserve *driver, uint32_t index);

__attribute__((warn_unused_result)) bool hookserve_open_slot(hookserve *driver, uint32_t handle);
__attribute__((warn_unused_result)) bool hookserve_is_fresh(const hookserve_slot_t *slot);
__attribute__((warn_unused_result)) bool hookserve_rests(const void *self);
__attribute__((warn_unused_result)) bool hookserve_calm(const void *self, drv_patience patience);
void hookserve_let_go(void *self, drv_patience patience);

#endif
