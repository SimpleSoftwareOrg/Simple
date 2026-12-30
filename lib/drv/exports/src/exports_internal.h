#ifndef LIB_DRV_EXPORTS_SRC_EXPORTS_INTERNAL_H
#define LIB_DRV_EXPORTS_SRC_EXPORTS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/exports/exports.h"

__attribute__((warn_unused_result)) bool exports_take(void *self, const evhost_delivery *delivery);
__attribute__((warn_unused_result)) bool exports_full(const exports *driver);
void exports_answer(exports *driver, const export_written *record);
void exports_flush(exports *driver);
void exports_empty(exports *driver);
void exports_remove(exports *driver, const uint8_t *hash);
void exports_sweep_owe(exports *driver);
void exports_keep(exports *driver, const uint8_t *hash);
__attribute__((warn_unused_result)) bool exports_writable(exports *driver);
__attribute__((warn_unused_result)) uint32_t exports_owed_wait(const exports *driver);
void exports_owed_turn(exports *driver);

#endif
