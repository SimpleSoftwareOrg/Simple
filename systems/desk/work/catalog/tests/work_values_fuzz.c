#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/desk/work/catalog/work_catalog.h"

enum { OWN_ENTRIES = 12, PAYLOAD_CAP = 7800, HEADER_BYTES = 2, RANGE_ROWS = 19 };

typedef struct span {
    uint8_t offset;
    uint8_t bytes;
} span;

typedef struct shape {
    uint16_t fixed;
    uint16_t tail_max;
    uint16_t record_bytes;
    span reserved;
    span count;
} shape;

typedef struct range_row {
    uint8_t entry;
    uint8_t offset;
    uint8_t bytes;
    int64_t low;
    int64_t high;
} range_row;

static const shape shapes[OWN_ENTRIES] = {
    {48, 7680, 120, {44, 4}, {40, 2}}, {104, 0, 0, {99, 5}, {0, 0}},
    {112, 0, 0, {105, 7}, {0, 0}},     {16, 0, 0, {12, 4}, {0, 0}},
    {16, 0, 0, {8, 8}, {0, 0}},        {48, 0, 0, {39, 9}, {0, 0}},
    {48, 0, 0, {44, 4}, {0, 0}},       {40, 0, 0, {38, 2}, {0, 0}},
    {40, 0, 0, {39, 1}, {0, 0}},       {48, 0, 0, {41, 7}, {0, 0}},
    {16, 0, 0, {8, 8}, {0, 0}},        {8, 0, 0, {4, 4}, {0, 0}},
};

static const range_row ranges[RANGE_ROWS] = {
    {0, 40, 2, 0, 64}, {2, 100, 2, 1, 64}, {2, 104, 1, 0, 3},
    {3, 4, 2, 0, 63},  {3, 6, 1, 1, 6},    {3, 7, 1, 1, 3},
    {4, 4, 2, 0, 63},  {4, 6, 1, 1, 4},    {4, 7, 1, 0, 7},
    {5, 36, 2, 0, 63}, {5, 38, 1, 1, 8},   {7, 36, 2, 0, 63},
    {8, 36, 2, 0, 63}, {8, 38, 1, 1, 4},   {9, 36, 2, 0, 63},
    {9, 38, 1, 1, 4},  {9, 39, 1, 0, 7},   {9, 40, 1, 0, 2},
    {10, 4, 2, 1, 9},
};

static unsigned char buffer[PAYLOAD_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t load_le(const unsigned char *bytes, uint32_t offset, uint32_t width) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < width; index++) {
        value |= (uint64_t)bytes[offset + index] << (8u * index);
    }
    return value;
}

static bool reserved_nonzero(const shape *model, uint32_t length) {
    for (uint32_t byte = 0; byte < model->reserved.bytes && model->reserved.offset + byte < length; byte++) {
        if (buffer[model->reserved.offset + byte] != 0) return true;
    }
    return false;
}

static bool records_reserved_nonzero(const shape *model, uint32_t length) {
    uint32_t offset = model->fixed;
    while (offset + model->record_bytes <= length) {
        if (buffer[offset + 21] != 0 || buffer[offset + 22] != 0 || buffer[offset + 23] != 0) return true;
        offset += model->record_bytes;
    }
    return false;
}

static evcat_validity model_layout(const shape *model, uint32_t length) {
    uint64_t remaining;
    if (length < model->fixed) return EVCAT_SHORT;
    if (length > (uint32_t)model->fixed + model->tail_max) return EVCAT_LONG;
    if (reserved_nonzero(model, length)) return EVCAT_NOT_ZERO;
    remaining = length - model->fixed;
    if (model->count.bytes != 0) {
        uint64_t count = load_le(buffer, model->count.offset, model->count.bytes);
        if (count * model->record_bytes != remaining) return EVCAT_TAIL_MISMATCH;
        if (records_reserved_nonzero(model, length)) return EVCAT_NOT_ZERO;
    }
    return EVCAT_VALID;
}

static evcat_validity model_values(uint8_t entry) {
    for (size_t index = 0; index < RANGE_ROWS; index++) {
        if (ranges[index].entry == entry) {
            int64_t value = (int64_t)load_le(buffer, ranges[index].offset, ranges[index].bytes);
            if (value < ranges[index].low || value > ranges[index].high) return EVCAT_OUT_OF_RANGE;
        }
    }
    return EVCAT_VALID;
}

static void shape_payload(const shape *model, uint32_t *length) {
    uint32_t tail = *length > model->fixed ? *length - model->fixed : 0;
    uint32_t count = 0;
    if (tail > model->tail_max) tail = model->tail_max;
    if (model->record_bytes != 0) {
        count = tail / model->record_bytes;
        tail = count * model->record_bytes;
    }
    *length = model->fixed + tail;
    memset(buffer + model->reserved.offset, 0, model->reserved.bytes);
    if (model->count.bytes == 2) {
        buffer[model->count.offset] = (unsigned char)(count & 0xFFu);
        buffer[model->count.offset + 1] = (unsigned char)(count >> 8u);
    }
    for (uint32_t rec = 0; rec < count; rec++) {
        memset(buffer + model->fixed + rec * model->record_bytes + 21u, 0, 3u);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t entry;
    uint32_t length;
    evcat_validity layout;
    if (size < HEADER_BYTES) return 0;
    entry = data[0] % OWN_ENTRIES;
    length = (uint32_t)(size - HEADER_BYTES > PAYLOAD_CAP ? PAYLOAD_CAP : size - HEADER_BYTES);
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, data + HEADER_BYTES, length);
    if ((data[1] & 1u) != 0u) shape_payload(&shapes[entry], &length);
    layout = evcat_layout(work_catalog.entries[entry], buffer, length);
    require(layout == model_layout(&shapes[entry], length));
    if (layout == EVCAT_VALID) require(evcat_values(work_catalog.entries[entry], buffer, length) == model_values(entry));
    else require((uint32_t)evcat_values(work_catalog.entries[entry], buffer, length) <= EVCAT_OUT_OF_RANGE);
    return 0;
}
