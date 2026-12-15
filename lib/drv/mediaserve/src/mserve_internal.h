#ifndef LIB_DRV_MEDIASERVE_SRC_MSERVE_INTERNAL_H
#define LIB_DRV_MEDIASERVE_SRC_MSERVE_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/mediaserve/mediaserve.h"

uint64_t mserve_now(const mserve *driver);
uint64_t mserve_later(uint64_t moment, uint64_t span);
uint32_t mserve_find(const mserve *driver, uint64_t conn);
void mserve_accept(mserve *driver);
void mserve_close(mserve *driver, uint32_t index);
void mserve_restart(mserve *driver, uint64_t starts);

void mserve_read(mserve *driver, uint32_t index);
void mserve_want_file(mserve *driver, uint32_t index);

void mserve_answer(mserve *driver, uint32_t index, const media_answer *answer);
void mserve_refuse(mserve *driver, uint32_t index, uint16_t status);
void mserve_static(mserve *driver, uint32_t index, media_answer_kind kind);
void mserve_send(mserve *driver, uint32_t index);

void mserve_stream_file(mserve *driver, uint32_t index, uint32_t permit);
bool mserve_stream_next(mserve *driver, uint32_t index);
void mserve_stream_end(mserve *driver, uint32_t index, mbook_end end);

void mserve_push_waiting(mserve *driver);
void mserve_flights_clear(mserve *driver);
bool mserve_take(void *self, const evhost_delivery *delivery);

void mserve_service(mserve *driver, uint32_t index);

#endif
