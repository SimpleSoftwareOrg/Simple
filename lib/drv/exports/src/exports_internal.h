#ifndef LIB_DRV_EXPORTS_SRC_EXPORTS_INTERNAL_H
#define LIB_DRV_EXPORTS_SRC_EXPORTS_INTERNAL_H

#include <stdbool.h>

#include "lib/drv/exports/exports.h"

bool exports_take(void *self, const evhost_delivery *delivery);
bool exports_full(const exports *driver);
void exports_answer(exports *driver, const export_written *record);
void exports_flush(exports *driver);

#endif
