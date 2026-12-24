#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/guestmon/catalog/guestmon_catalog.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/tests/model_rows.h"
#include "systems/desk/guest/catalog/guest_catalog.h"

enum { OWN_ENTRIES = 56, PAYLOAD_CAP = 2100, HEADER_BYTES = 2, MODEL_ROWS_MAX = 64, RANGE_ROWS = 28 };

_Static_assert(OWN_ENTRIES == GUEST_ENTRIES, "guest_values_fuzz covers every entry");

typedef struct span {
    uint8_t offset;
    uint8_t bytes;
} span;

typedef struct shape {
    uint16_t fixed;
    uint16_t tail_max;
    span reserved;
    span part;
} shape;

typedef struct range_row {
    uint8_t entry;
    uint8_t offset;
    uint8_t bytes;
    int64_t low;
    int64_t high;
} range_row;

static const shape shapes[OWN_ENTRIES] = {
    {16, 0, {12, 4}, {0, 0}},   {8, 2048, {2, 6}, {0, 2}}, {8, 0, {6, 2}, {0, 0}},
    {24, 0, {20, 4}, {0, 0}},   {16, 0, {14, 2}, {0, 0}},  {16, 0, {15, 1}, {0, 0}},
    {8, 0, {0, 0}, {0, 0}},     {16, 0, {12, 4}, {0, 0}},  {8, 0, {4, 4}, {0, 0}},
    {16, 0, {12, 4}, {0, 0}},   {8, 0, {0, 0}, {0, 0}},    {16, 0, {8, 8}, {0, 0}},
    {16, 0, {10, 6}, {0, 0}},   {8, 0, {5, 3}, {0, 0}},    {48, 0, {44, 4}, {0, 0}},
    {8, 0, {4, 4}, {0, 0}},     {64, 0, {57, 7}, {0, 0}},  {8, 0, {4, 4}, {0, 0}},
    {16, 0, {8, 8}, {0, 0}},    {8, 0, {0, 8}, {0, 0}},    {8, 0, {0, 8}, {0, 0}},
    {16, 0, {9, 7}, {0, 0}},    {8, 0, {4, 4}, {0, 0}},    {16, 0, {8, 8}, {0, 0}},
    {40, 0, {38, 2}, {0, 0}},   {48, 0, {46, 2}, {0, 0}},  {16, 0, {11, 5}, {0, 0}},
    {8, 0, {4, 4}, {0, 0}},     {24, 0, {20, 4}, {0, 0}},  {16, 0, {14, 2}, {0, 0}},
    {16, 0, {15, 1}, {0, 0}},     {16, 0, {10, 6}, {0, 0}},
    {8, 0, {0, 0}, {0, 0}},       {8, 0, {5, 3}, {0, 0}},     {8, 0, {0, 0}, {0, 0}},
    {16, 0, {9, 7}, {0, 0}},      {16, 0, {9, 7}, {0, 0}},    {16, 0, {12, 4}, {0, 0}},
    {8, 0, {0, 0}, {0, 0}},
    {48, 0, {47, 1}, {0, 0}},
    {56, 0, {0, 0}, {0, 0}},
    {56, 0, {0, 0}, {0, 0}},
    {16, 0, {12, 4}, {0, 0}},
    {16, 0, {10, 6}, {0, 0}},
    {16, 0, {11, 5}, {0, 0}},
    {8, 0, {0, 0}, {0, 0}},
    {16, 0, {0, 0}, {0, 0}},
    {56, 0, {20, 4}, {0, 0}},
    {24, 0, {17, 7}, {0, 0}},
    {8, 0, {0, 0}, {0, 0}},
    {16, 0, {9, 7}, {0, 0}},
    {16, 0, {9, 7}, {0, 0}},
    {8, 0, {0, 0}, {0, 0}},
    {16, 0, {9, 7}, {0, 0}},
    {8, 0, {0, 0}, {0, 0}},
    {8, 0, {0, 8}, {0, 0}},
};

static const range_row ranges[RANGE_ROWS] = {
    {1, 0, 2, 0, 2048},       {4, 12, 1, 1, 3},      {4, 13, 1, 0, 1},
    {5, 12, 2, 1, GUEST_KEY_MAX},        {5, 14, 1, 0, 1},      {8, 0, 2, 1, 12},
    {16, 12, 4, 1, 16777216}, {16, 16, 4, 1, 16384}, {16, 20, 4, 1, 16384},
    {16, 56, 1, 0, 1},        {17, 0, 2, 1, 9},      {27, 0, 2, 1, 1},
    {29, 12, 1, 1, 3},        {29, 13, 1, 0, 1},     {30, 12, 2, 1, GUEST_KEY_MAX},
    {30, 14, 1, 0, 1},        {33, 4, 1, 0, 1},
    {42, 8, 2, 0, 32767},     {42, 10, 2, 0, 32767},  {43, 8, 1, 1, 3},
    {43, 9, 1, 0, 1},         {44, 8, 2, 1, GUESTMON_KEY_CODE_MAX},      {44, 10, 1, 0, 1},
    {47, 16, 4, 1, 1048576},  {48, 16, 1, 1, 11},     {50, 8, 1, 1, 8},
    {51, 8, 1, 1, 3},         {53, 8, 1, 1, 6},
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

static evcat_validity model_layout(const shape *model, uint32_t length) {
    uint32_t byte;
    uint64_t remaining;
    if (length < model->fixed) return EVCAT_SHORT;
    if (length > (uint32_t)model->fixed + model->tail_max) return EVCAT_LONG;
    for (byte = 0; byte < model->reserved.bytes && model->reserved.offset + byte < length; byte++) {
        if (buffer[model->reserved.offset + byte] != 0) return EVCAT_NOT_ZERO;
    }
    remaining = length - model->fixed;
    if (model->part.bytes != 0) {
        uint64_t part = load_le(buffer, model->part.offset, model->part.bytes);
        if (part != remaining) return EVCAT_TAIL_MISMATCH;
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
    if (tail > model->tail_max) tail = model->tail_max;
    *length = model->fixed + tail;
    for (uint32_t byte = 0; byte < model->reserved.bytes; byte++) {
        buffer[model->reserved.offset + byte] = 0;
    }
    if (model->part.bytes == 2) {
        buffer[model->part.offset] = (unsigned char)(tail & 0xFFu);
        buffer[model->part.offset + 1] = (unsigned char)(tail >> 8u);
    }
}

static model_row catalog_rows[MODEL_ROWS_MAX];

static void require_model_rows(uint8_t entry) {
    const ev_entry *catalog = guest_catalog.entries[entry];
    size_t used = 0;
    for (size_t index = 0; index < RANGE_ROWS; index++) {
        if (ranges[index].entry != entry) continue;
        require(used < MODEL_ROWS_MAX);
        catalog_rows[used++] = (model_row){ranges[index].offset, ranges[index].bytes, 1u, ranges[index].low, ranges[index].high};
    }
    require(model_rows_equal(&(model_part){catalog->name, catalog->fields, catalog->field_count, catalog_rows, used}));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t entry;
    uint32_t length;
    evcat_validity layout;
    if (size < HEADER_BYTES) return 0;
    entry = data[0] % OWN_ENTRIES;
    require_model_rows(entry);
    length = (uint32_t)(size - HEADER_BYTES > PAYLOAD_CAP ? PAYLOAD_CAP : size - HEADER_BYTES);
    memset(buffer, 0, sizeof buffer);
    memcpy(buffer, data + HEADER_BYTES, length);
    if ((data[1] & 1u) != 0u) shape_payload(&shapes[entry], &length);
    layout = evcat_layout(guest_catalog.entries[entry], buffer, length);
    require(layout == model_layout(&shapes[entry], length));
    if (layout == EVCAT_VALID) require(evcat_values(guest_catalog.entries[entry], buffer, length) == model_values(entry));
    else require((uint32_t)evcat_values(guest_catalog.entries[entry], buffer, length) <= EVCAT_OUT_OF_RANGE);
    return 0;
}
