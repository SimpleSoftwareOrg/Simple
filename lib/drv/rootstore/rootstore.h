#ifndef LIB_DRV_ROOTSTORE_ROOTSTORE_H
#define LIB_DRV_ROOTSTORE_ROOTSTORE_H

#include <stdint.h>

#include "lib/drv/rootsetup/rootsetup.h"

int32_t root_store_take(const root_crew *crew, const root_key_store *plan);
int32_t root_store_seat(const root_crew *crew, const root_driver_spec *drivers, uint8_t count);
keystore *root_store_of(root_memory *memory);
void root_store_end(const root_crew *crew);

#endif
