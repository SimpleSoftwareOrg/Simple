#ifndef LIB_DRV_ROOTAPP_ROOTAPP_EXPORT_H
#define LIB_DRV_ROOTAPP_ROOTAPP_EXPORT_H

#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/drv/rootapp/rootapp_shape.h"

enum { ROOTAPP_CONTRACT = 1, ROOTAPP_NUMBERS = 3 };

typedef struct rootapp_export {
    uint32_t contract;
    uint32_t shape;
    uint32_t text;
    uint32_t reserved;
    const root_config *config;
} rootapp_export;

extern const rootapp_export simple_application;

#endif
