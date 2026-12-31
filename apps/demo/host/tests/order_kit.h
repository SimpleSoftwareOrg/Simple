#ifndef APPS_DEMO_HOST_TESTS_ORDER_KIT_H
#define APPS_DEMO_HOST_TESTS_ORDER_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootload/rootload.h"

typedef struct order_kit_file {
    const unsigned char *bytes;
    size_t size;
    uint32_t number;
} order_kit_file;

extern char order_kit_folder[];
extern char order_kit_hex[];

__attribute__((warn_unused_result)) bool order_kit_put(const char *name, const void *bytes, size_t size);
__attribute__((warn_unused_result)) void *order_kit_shared(const char *name, size_t size);
__attribute__((warn_unused_result)) bool order_kit_give(order_kit_file wanted);
__attribute__((warn_unused_result)) bool order_kit_give_without_file(order_kit_file wanted);

#endif
