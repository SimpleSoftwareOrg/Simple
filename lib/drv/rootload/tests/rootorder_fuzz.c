#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/rootload/rootorder.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char text[ROOTORDER_TEXT_BYTES * 2];
    rootorder order;
    size_t length = size < sizeof text ? size : sizeof text;
    memcpy(text, data, length);
    if (!rootorder_read((core_str_t){text, length}, &order)) return 0;
    if (order.number == 0 || length >= ROOTORDER_TEXT_BYTES || text[length - 1u] != '\n') abort();
    if (strlen(order.name) != ROOTORDER_NAME_BYTES - 1u || strchr(order.name, '/') != NULL) abort();
    return 0;
}
