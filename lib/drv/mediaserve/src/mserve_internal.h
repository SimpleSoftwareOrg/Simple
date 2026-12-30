#ifndef LIB_DRV_MEDIASERVE_SRC_MSERVE_INTERNAL_H
#define LIB_DRV_MEDIASERVE_SRC_MSERVE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/drv/mediaserve/mediaserve.h"

__attribute__((warn_unused_result)) uint64_t mserve_now(const mserve *driver);
__attribute__((warn_unused_result)) uint64_t mserve_later(uint64_t moment, uint64_t span);
__attribute__((warn_unused_result)) uint32_t mserve_find(const mserve *driver, uint64_t conn);
__attribute__((warn_unused_result)) bool mserve_crowded(const mserve *driver, uint32_t index);
void mserve_accept(mserve *driver);
void mserve_close(mserve *driver, uint32_t index);
void mserve_restart(mserve *driver, uint64_t starts);

void mserve_read(mserve *driver, uint32_t index);
void mserve_want_file(mserve *driver, uint32_t index);
void mserve_ask(mserve *driver, uint32_t index);
__attribute__((warn_unused_result)) bool mserve_waits(const mserve *driver, uint32_t index);

__attribute__((warn_unused_result)) bool mserve_body_early(mserve_slot *slot);
void mserve_body_begin(mserve *driver, uint32_t index);
void mserve_body_read(mserve *driver, uint32_t index);

__attribute__((warn_unused_result)) bool mserve_wish_read(const unsigned char *bytes, size_t len, mserve_wish *wish);
__attribute__((warn_unused_result)) bool mserve_nothing_read(const unsigned char *bytes, size_t len);

void mserve_upload_want(mserve *driver, uint32_t index);
void mserve_upload_received(mserve *driver, uint32_t index);
void mserve_upload_unasked(mserve *driver, uint64_t conn);

void mserve_upload_answered(mserve *driver, uint32_t row, const upload_answer *record);
void mserve_upload_tell(mserve *driver, uint32_t row, uint8_t outcome);
void mserve_upload_kept(mserve *driver, uint32_t row, media_outcome outcome);
void mserve_upload_untold(mserve *driver, uint32_t row);
__attribute__((warn_unused_result)) uint32_t mserve_told_write(mserve *driver, uint32_t row);

typedef enum mserve_left { MSERVE_NOTHING_LEFT = 0, MSERVE_LEFT_HELD, MSERVE_LEFT_ON_DISK } mserve_left;

__attribute__((warn_unused_result)) mserve_left mserve_let_go(mserve *driver, const unsigned char *hash);
__attribute__((warn_unused_result)) bool mserve_owe(mserve *driver, const unsigned char *hash, mserve_left left);
void mserve_owed_pass(mserve *driver);
__attribute__((warn_unused_result)) uint32_t mserve_owed_files(const mserve *driver);

void mserve_owed_arm(mserve *driver, uint64_t now);
__attribute__((warn_unused_result)) bool mserve_owed_due(const mserve *driver, uint64_t now);
void mserve_sure(mserve *driver);
__attribute__((warn_unused_result)) bool mserve_storing(const mserve *driver);
void mserve_sweep_begin(mserve *driver);
void mserve_store_turn(mserve *driver);
void mserve_store_restart(mserve *driver);

void mserve_answer(mserve *driver, uint32_t index, const media_answer *answer);
void mserve_refuse(mserve *driver, uint32_t index, uint16_t status);
void mserve_said(mserve *driver, uint32_t index, uint16_t status);
void mserve_json(mserve *driver, uint32_t index, const core_buf_t *text);
void mserve_static(mserve *driver, uint32_t index, media_answer_kind kind);
void mserve_send(mserve *driver, uint32_t index);

void mserve_stream_file(mserve *driver, uint32_t index, uint32_t permit);
__attribute__((warn_unused_result)) bool mserve_stream_next(mserve *driver, uint32_t index);
void mserve_stream_end(mserve *driver, uint32_t index, mbook_end end);

void mserve_push_waiting(mserve *driver);
void mserve_flights_clear(mserve *driver);
__attribute__((warn_unused_result)) bool mserve_take(void *self, const evhost_delivery *delivery);

void mserve_service(mserve *driver, uint32_t index);

__attribute__((warn_unused_result)) bool mserve_open_slot(mserve *driver, uint32_t handle);
__attribute__((warn_unused_result)) bool mserve_is_fresh(const mserve_slot *slot);
__attribute__((warn_unused_result)) bool mserve_rests(const void *self);
__attribute__((warn_unused_result)) bool mserve_calm(const void *self, drv_patience patience);
void mserve_give_way(void *self, drv_patience patience);

#endif
