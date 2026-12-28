#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evcat/tests/model_rows.h"
#include "systems/money/money/catalog/money_catalog.h"

enum {
    OWN_ENTRIES = 35,
    FIRST_OWN = 23,
    LIBRARY_ENTRIES = 5,
    PAYLOAD_CAP = 4300,
    HEADER_BYTES = 2,
    SPAN_MAX = 2,
    MODEL_ROWS_MAX = 64,
    RANGE_ROWS = 193,
    FIGURES_ENTRY = 7,
    HOURS_OFFSET = 6,
    HOUR_BYTES = 8,
    HOUR_RESERVED = 2,
    BILL_ENTRY = 32,
    BILL_COUNT_OFFSET = 24,
    BILL_ROW_BYTES = 32,
    BILL_ROW_RESERVED = 5,
    BILL_ROW_RESERVED_BYTES = 3,
    BILL_ROW_CENTS = 24,
    BILL_ROW_CENTS_MAX = 1000000000
};

typedef struct span {
    uint8_t offset;
    uint8_t bytes;
} span;

typedef struct shape {
    uint16_t fixed;
    uint16_t tail_max;
    span reserved[SPAN_MAX];
    span parts[SPAN_MAX];
} shape;

typedef struct range_row {
    uint8_t entry;
    uint8_t offset;
    uint8_t bytes;
    uint8_t count;
    bool is_signed;
    int64_t low;
    int64_t high;
} range_row;

static const shape shapes[OWN_ENTRIES] = {
    {40, 0, {{35, 5}, {0, 0}}, {{0, 0}, {0, 0}}}, {8, 0, {{0, 0}, {0, 0}}, {{0, 0}, {0, 0}}},
    {40, 0, {{35, 5}, {0, 0}}, {{0, 0}, {0, 0}}}, {24, 0, {{4, 4}, {0, 0}}, {{0, 0}, {0, 0}}},
    {24, 0, {{4, 4}, {0, 0}}, {{0, 0}, {0, 0}}}, {8, 0, {{0, 0}, {0, 0}}, {{0, 0}, {0, 0}}},
    {16, 0, {{11, 5}, {0, 0}}, {{0, 0}, {0, 0}}}, {8, 384, {{0, 0}, {0, 0}}, {{0, 0}, {0, 0}}},
    {80, 0, {{15, 1}, {37, 3}}, {{0, 0}, {0, 0}}}, {48, 0, {{6, 2}, {0, 0}}, {{0, 0}, {0, 0}}},
    {8, 0, {{4, 4}, {0, 0}}, {{0, 0}, {0, 0}}}, {8, 0, {{7, 1}, {0, 0}}, {{0, 0}, {0, 0}}},
    {56, 800, {{15, 1}, {53, 3}}, {{48, 2}, {50, 2}}}, {40, 52, {{15, 1}, {38, 2}}, {{37, 1}, {0, 0}}},
    {72, 768, {{15, 1}, {65, 7}}, {{62, 2}, {0, 0}}}, {40, 800, {{34, 6}, {0, 0}}, {{28, 2}, {30, 2}}},
    {16, 52, {{12, 4}, {0, 0}}, {{11, 1}, {0, 0}}}, {64, 768, {{58, 6}, {0, 0}}, {{54, 2}, {0, 0}}},
    {16, 0, {{0, 0}, {0, 0}}, {{0, 0}, {0, 0}}}, {72, 4096, {{15, 1}, {68, 4}}, {{62, 2}, {0, 0}}},
    {56, 4096, {{15, 1}, {55, 1}}, {{48, 2}, {0, 0}}}, {56, 4096, {{15, 1}, {53, 3}}, {{48, 2}, {0, 0}}},
    {8, 0, {{0, 0}, {0, 0}}, {{0, 0}, {0, 0}}}, {56, 0, {{15, 1}, {0, 0}}, {{0, 0}, {0, 0}}},
    {8, 0, {{0, 0}, {0, 0}}, {{0, 0}, {0, 0}}}, {64, 0, {{15, 1}, {59, 5}}, {{0, 0}, {0, 0}}},
    {16, 48, {{0, 0}, {0, 0}}, {{14, 2}, {0, 0}}},
    {16, 48, {{14, 2}, {0, 0}}, {{12, 2}, {0, 0}}},
    {20, 0, {{18, 2}, {0, 0}}, {{0, 0}, {0, 0}}},
    {104, 200, {{45, 3}, {0, 0}}, {{22, 2}, {0, 0}}},
    {48, 0, {{42, 6}, {0, 0}}, {{0, 0}, {0, 0}}},
    {56, 200, {{0, 0}, {0, 0}}, {{50, 2}, {0, 0}}},
    {232, 1984, {{0, 0}, {0, 0}}, {{0, 0}, {0, 0}}},
    {24, 200, {{18, 6}, {0, 0}}, {{16, 2}, {0, 0}}},
    {24, 0, {{0, 0}, {0, 0}}, {{0, 0}, {0, 0}}}
};

static const range_row ranges[RANGE_ROWS] = {
    {2, 0, 4, 1, false, 1, 4294967295LL}, {2, 4, 4, 1, true, 10957, 47481}, {2, 8, 8, 1, true, 0, INT64_MAX},
    {2, 16, 4, 1, true, 0, 10000000}, {2, 20, 4, 1, true, 0, 10000000}, {2, 24, 4, 1, true, 0, 10000000},
    {2, 28, 4, 1, true, 0, 10000000}, {2, 32, 1, 1, false, 1, 3}, {2, 33, 1, 1, false, 1, 3},
    {2, 34, 1, 1, false, 1, 2}, {3, 0, 4, 1, true, 10957, 47481}, {3, 8, 8, 1, true, 0, 100000000},
    {3, 16, 8, 1, true, 0, 100000000}, {4, 0, 4, 1, true, 10957, 47481}, {4, 8, 8, 1, true, 0, 100000000},
    {4, 16, 8, 1, true, 0, 100000000}, {5, 0, 8, 1, true, 1, 4102480799LL}, {6, 8, 2, 1, false, 1, 3},
    {6, 10, 1, 1, false, 1, 7}, {7, 0, 4, 1, true, 10957, 47481}, {7, 4, 1, 1, false, 0, 2},
    {7, 5, 1, 1, false, 0, 1}, {7, 6, 2, 1, false, 48, 48}, {8, 12, 2, 1, false, 0, 159},
    {8, 14, 1, 1, false, 1, 3}, {8, 24, 2, 1, false, 1, 16}, {8, 26, 2, 1, false, 1, 5},
    {8, 28, 4, 1, false, 0, 65472}, {9, 0, 4, 1, true, 10957, 47481}, {9, 4, 1, 1, false, 0, 15},
    {9, 5, 1, 1, false, 1, 2}, {9, 8, 8, 1, true, 0, 100000000}, {9, 16, 8, 1, true, 0, 100000000},
    {9, 24, 8, 1, true, 0, 100000000}, {9, 32, 8, 1, true, 0, 100000000}, {9, 40, 8, 1, true, 0, 100000000},
    {10, 0, 4, 1, true, 10957, 47481}, {11, 4, 2, 1, false, 1, 2}, {11, 6, 1, 1, false, 1, 5},
    {12, 12, 2, 1, false, 0, 159}, {12, 14, 1, 1, false, 1, 3}, {12, 24, 2, 1, false, 1, 16},
    {12, 26, 2, 1, false, 1, 5}, {12, 28, 4, 1, false, 0, 65472}, {12, 48, 2, 1, false, 0, 32},
    {12, 50, 2, 1, false, 0, 768}, {13, 12, 2, 1, false, 0, 159}, {13, 14, 1, 1, false, 1, 3},
    {13, 24, 2, 1, false, 1, 16}, {13, 26, 2, 1, false, 1, 5}, {13, 28, 4, 1, false, 0, 65472},
    {13, 37, 1, 1, false, 0, 52}, {14, 12, 2, 1, false, 0, 159}, {14, 14, 1, 1, false, 1, 3},
    {14, 24, 2, 1, false, 1, 16}, {14, 26, 2, 1, false, 1, 5}, {14, 28, 4, 1, false, 0, 65472},
    {14, 62, 2, 1, false, 0, 768}, {15, 0, 4, 1, false, 1, 6144}, {15, 4, 4, 1, true, 10957, 47481},
    {15, 8, 4, 1, true, 0, 2000000}, {15, 20, 4, 1, false, 0, 6144}, {15, 24, 1, 1, false, 1, 2},
    {15, 25, 1, 1, false, 1, 6}, {15, 26, 1, 1, false, 1, 10}, {15, 27, 1, 1, false, 0, 3},
    {15, 28, 2, 1, false, 0, 32}, {15, 30, 2, 1, false, 0, 768}, {15, 32, 1, 1, false, 0, 15},
    {15, 33, 1, 1, false, 0, 1}, {16, 0, 4, 1, false, 1, 6144}, {16, 8, 2, 1, false, 1, 512},
    {16, 10, 1, 1, false, 0, 2}, {16, 11, 1, 1, false, 1, 52}, {17, 0, 4, 1, false, 1, 512},
    {17, 4, 4, 1, true, 10957, 47481}, {17, 8, 4, 1, true, 0, 10000000}, {17, 28, 4, 1, false, 0, 6144},
    {17, 32, 4, 1, true, 0, 10000000}, {17, 36, 2, 9, false, 0, 9999}, {17, 54, 2, 1, false, 0, 768},
    {17, 56, 1, 1, false, 0, 15}, {17, 57, 1, 1, false, 0, 1}, {18, 8, 2, 1, false, 1, 6},
    {18, 10, 1, 1, false, 1, 15}, {18, 11, 1, 1, false, 0, 4}, {19, 12, 2, 1, false, 0, 159},
    {19, 14, 1, 1, false, 1, 3}, {19, 24, 2, 1, false, 1, 16}, {19, 26, 2, 1, false, 1, 5},
    {19, 28, 4, 1, false, 0, 65472}, {19, 52, 4, 1, true, 0, 47481}, {19, 56, 4, 1, true, 0, 47481},
    {19, 60, 2, 1, false, 0, 62}, {19, 62, 2, 1, false, 0, 4096}, {19, 64, 1, 1, false, 1, 6},
    {19, 66, 1, 1, false, 0, 1}, {20, 12, 2, 1, false, 0, 159}, {20, 14, 1, 1, false, 1, 3},
    {20, 24, 2, 1, false, 1, 16}, {20, 26, 2, 1, false, 1, 5}, {20, 28, 4, 1, false, 0, 65472},
    {20, 32, 4, 1, true, 0, 47481}, {20, 36, 4, 1, true, 0, 47481}, {20, 40, 4, 1, true, 0, 47481},
    {20, 44, 4, 1, false, 0, 6656}, {20, 48, 2, 1, false, 0, 4096}, {20, 50, 1, 1, false, 1, 3},
    {20, 51, 1, 1, false, 0, 6}, {20, 52, 1, 1, false, 0, 10}, {20, 53, 1, 1, false, 0, 2},
    {20, 54, 1, 1, false, 0, 1}, {21, 12, 2, 1, false, 0, 159}, {21, 14, 1, 1, false, 1, 3},
    {21, 24, 2, 1, false, 1, 16}, {21, 26, 2, 1, false, 1, 5}, {21, 28, 4, 1, false, 0, 65472},
    {21, 48, 2, 1, false, 0, 4096}, {21, 50, 1, 1, false, 1, 5},
    {23, 12, 2, 1, false, 0, 159}, {23, 14, 1, 1, false, 1, 3},
    {23, 24, 2, 1, false, 1, 16}, {23, 26, 2, 1, false, 1, 5}, {23, 28, 4, 1, false, 0, 65472},
    {24, 0, 4, 1, true, 10957, 47481}, {24, 4, 4, 1, false, 1, 100000},
    {25, 12, 2, 1, false, 0, 159}, {25, 14, 1, 1, false, 1, 3},
    {25, 24, 2, 1, false, 1, 16}, {25, 26, 2, 1, false, 1, 5}, {25, 28, 4, 1, false, 0, 65472},
    {25, 56, 1, 1, false, 2, 4}, {25, 58, 1, 1, false, 0, 2},
    {26, 0, 4, 1, false, 1, 2147483647},
    {26, 4, 4, 1, false, 1, 65535},
    {26, 12, 1, 1, false, 1, 6},
    {26, 13, 1, 1, false, 1, 4},
    {26, 14, 2, 1, false, 1, 48},
    {27, 0, 4, 1, false, 1, 2147483647},
    {27, 4, 4, 1, false, 1, 65535},
    {27, 12, 2, 1, false, 1, 48},
    {28, 0, 4, 1, false, 1, 2147483647},
    {28, 4, 4, 1, false, 1, 65535},
    {28, 12, 4, 1, true, 10957, 47481},
    {28, 17, 1, 1, false, 1, 2},
    {29, 0, 4, 1, false, 1, 2147483647},
    {29, 4, 4, 1, false, 1, 65535},
    {29, 12, 4, 1, true, 10957, 47481},
    {29, 16, 4, 1, false, 0, 2147483647},
    {29, 20, 2, 1, false, 0, 10000},
    {29, 22, 2, 1, false, 0, 200},
    {29, 40, 1, 1, false, 0, 127},
    {29, 41, 1, 1, false, 0, 127},
    {29, 42, 1, 1, false, 1, 3},
    {29, 43, 1, 1, false, 0, 2},
    {29, 44, 1, 1, false, 0, 1},
    {29, 48, 8, 7, true, -1000000000, 1000000000},
    {30, 0, 4, 1, false, 1, 2147483647},
    {30, 4, 4, 1, false, 1, 65535},
    {30, 12, 4, 1, true, 10957, 47481},
    {30, 16, 4, 1, false, 0, 1000000},
    {30, 20, 4, 1, false, 0, 2147483647},
    {30, 40, 1, 1, false, 1, 2},
    {30, 41, 1, 1, false, 1, 127},
    {31, 0, 4, 1, false, 1, 2147483647},
    {31, 4, 4, 1, false, 1, 65535},
    {31, 12, 4, 1, true, 10957, 47481},
    {31, 16, 4, 1, false, 0, 2147483647},
    {31, 20, 4, 1, false, 0, 1000000},
    {31, 24, 8, 1, true, -1000000000, 1000000000},
    {31, 48, 2, 1, false, 0, 10000},
    {31, 50, 2, 1, false, 0, 200},
    {31, 53, 1, 1, false, 1, 3},
    {31, 54, 1, 1, false, 0, 1},
    {31, 55, 1, 1, false, 0, 2},
    {32, 0, 4, 1, false, 1, 2147483647},
    {32, 4, 4, 1, false, 1, 65535},
    {32, 16, 8, 1, true, -1000000000, 1000000000},
    {32, 24, 2, 1, false, 1, 62},
    {32, 26, 2, 1, false, 0, 200},
    {32, 28, 4, 1, false, 0, 2147483647},
    {33, 0, 4, 1, false, 1, 2147483647},
    {33, 4, 4, 1, false, 1, 65535},
    {33, 12, 4, 1, false, 1, 2147483647},
    {33, 16, 2, 1, false, 0, 200},
    {34, 0, 4, 1, false, 1, 2147483647},
    {34, 8, 4, 1, true, 10957, 47481},
    {34, 12, 4, 1, false, 0, 2147483647},
    {34, 16, 2, 1, false, 0, 10000},
    {34, 18, 2, 1, false, 0, 10000},
    {34, 20, 2, 1, false, 0, 10000},
    {34, 22, 1, 1, false, 1, 2},
    {34, 23, 1, 1, false, 1, 7}
};

static unsigned char buffer[PAYLOAD_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static const ev_entry *own_entry(uint8_t entry) {
    return money_catalog.entries[entry < FIRST_OWN ? entry : entry + LIBRARY_ENTRIES];
}

static uint64_t load(const unsigned char *bytes, uint32_t offset, uint32_t width) {
    uint64_t value = 0;
    for (uint32_t index = 0; index < width; index++) value |= (uint64_t)bytes[offset + index] << (8 * index);
    return value;
}

static bool reserved_is_zero(const shape *model) {
    for (size_t index = 0; index < SPAN_MAX; index++) {
        for (uint32_t byte = 0; byte < model->reserved[index].bytes; byte++)
            if (buffer[model->reserved[index].offset + byte] != 0) return false;
    }
    return true;
}

static evcat_validity text_shape(const shape *model, uint32_t length) {
    uint64_t remaining = length - model->fixed;
    for (size_t index = 0; index < SPAN_MAX && model->parts[index].bytes != 0; index++) {
        uint64_t part = load(buffer, model->parts[index].offset, model->parts[index].bytes);
        if (part > remaining) return EVCAT_TAIL_MISMATCH;
        remaining -= part;
    }
    return remaining == 0 ? EVCAT_VALID : EVCAT_TAIL_MISMATCH;
}

static evcat_validity hours_shape(const shape *model, uint32_t length) {
    uint32_t tail = length - model->fixed;
    uint64_t hours = load(buffer, HOURS_OFFSET, 2);
    if (hours * HOUR_BYTES != tail) return EVCAT_TAIL_MISMATCH;
    for (uint32_t hour = 0; hour < hours; hour++) {
        if (load(buffer, model->fixed + hour * HOUR_BYTES + HOUR_RESERVED, 2) != 0) return EVCAT_NOT_ZERO;
    }
    return EVCAT_VALID;
}

static evcat_validity bill_shape(const shape *model, uint32_t length) {
    uint32_t tail = length - model->fixed;
    uint64_t rows = load(buffer, BILL_COUNT_OFFSET, 2);
    if (rows * BILL_ROW_BYTES != tail) return EVCAT_TAIL_MISMATCH;
    for (uint32_t row = 0; row < rows; row++) {
        for (uint32_t byte = 0; byte < BILL_ROW_RESERVED_BYTES; byte++)
            if (buffer[model->fixed + row * BILL_ROW_BYTES + BILL_ROW_RESERVED + byte] != 0) return EVCAT_NOT_ZERO;
    }
    return EVCAT_VALID;
}

static bool bill_rows_in_range(void) {
    uint64_t rows = load(buffer, BILL_COUNT_OFFSET, 2);
    uint32_t fixed = shapes[BILL_ENTRY].fixed;
    for (uint32_t row = 0; row < rows; row++) {
        int32_t day = (int32_t)load(buffer, fixed + row * BILL_ROW_BYTES, 4);
        int64_t cents = (int64_t)load(buffer, fixed + row * BILL_ROW_BYTES + BILL_ROW_CENTS, 8);
        if (day < 10957 || day > 47481) return false;
        if (cents < -BILL_ROW_CENTS_MAX || cents > BILL_ROW_CENTS_MAX) return false;
    }
    return true;
}

static evcat_validity model_layout(uint8_t entry, uint32_t length) {
    const shape *model = &shapes[entry];
    if (length < model->fixed) return EVCAT_SHORT;
    if (length > (uint32_t)model->fixed + model->tail_max) return EVCAT_LONG;
    if (!reserved_is_zero(model)) return EVCAT_NOT_ZERO;
    if (entry == FIGURES_ENTRY) return hours_shape(model, length);
    if (entry == BILL_ENTRY) return bill_shape(model, length);
    return text_shape(model, length);
}

static bool in_range(const range_row *row) {
    for (uint32_t element = 0; element < row->count; element++) {
        int64_t value = (int64_t)load(buffer, row->offset + element * row->bytes, row->bytes);
        if (row->is_signed && row->bytes == 4) value = (int32_t)value;
        if (value < row->low || value > row->high) return false;
    }
    return true;
}

static evcat_validity model_values(uint8_t entry) {
    for (size_t index = 0; index < RANGE_ROWS; index++) {
        if (ranges[index].entry == entry && !in_range(&ranges[index])) return EVCAT_OUT_OF_RANGE;
    }
    if (entry == BILL_ENTRY && !bill_rows_in_range()) return EVCAT_OUT_OF_RANGE;
    return EVCAT_VALID;
}

static void clear_reserved(const shape *model, uint8_t entry, uint32_t length) {
    for (size_t index = 0; index < SPAN_MAX; index++)
        for (uint32_t byte = 0; byte < model->reserved[index].bytes; byte++) buffer[model->reserved[index].offset + byte] = 0;
    if (entry == BILL_ENTRY) {
        for (uint32_t start = model->fixed; start + BILL_ROW_BYTES <= length; start += BILL_ROW_BYTES)
            memset(buffer + start + BILL_ROW_RESERVED, 0, BILL_ROW_RESERVED_BYTES);
    }
    if (entry != FIGURES_ENTRY) return;
    for (uint32_t start = model->fixed; start + HOUR_BYTES <= length; start += HOUR_BYTES)
        memset(buffer + start + HOUR_RESERVED, 0, 2);
}

static void write_parts(const shape *model, uint32_t tail) {
    if (model->parts[0].bytes == 0) return;
    buffer[model->parts[0].offset] = (unsigned char)(tail & 0xFF);
    if (model->parts[0].bytes == 2) buffer[model->parts[0].offset + 1] = (unsigned char)(tail >> 8);
    if (model->parts[1].bytes == 0) return;
    buffer[model->parts[0].offset] = (unsigned char)((tail / 2) & 0xFF);
    buffer[model->parts[0].offset + 1] = (unsigned char)((tail / 2) >> 8);
    buffer[model->parts[1].offset] = (unsigned char)((tail - tail / 2) & 0xFF);
    buffer[model->parts[1].offset + 1] = (unsigned char)((tail - tail / 2) >> 8);
}

static void shape_payload(uint8_t entry, uint32_t *length) {
    const shape *model = &shapes[entry];
    uint32_t tail = *length > model->fixed ? *length - model->fixed : 0;
    if (tail > model->tail_max) tail = model->tail_max;
    if (entry == FIGURES_ENTRY) tail -= tail % HOUR_BYTES;
    if (entry == BILL_ENTRY) tail -= tail % BILL_ROW_BYTES;
    *length = model->fixed + tail;
    clear_reserved(model, entry, *length);
    if (entry == FIGURES_ENTRY) {
        buffer[HOURS_OFFSET] = (unsigned char)(tail / HOUR_BYTES);
        buffer[HOURS_OFFSET + 1] = 0;
    }
    if (entry == BILL_ENTRY) {
        buffer[BILL_COUNT_OFFSET] = (unsigned char)(tail / BILL_ROW_BYTES);
        buffer[BILL_COUNT_OFFSET + 1] = 0;
    }
    write_parts(model, tail);
}

static model_row catalog_rows[MODEL_ROWS_MAX];

static void require_model_rows(uint8_t entry) {
    const ev_entry *catalog = own_entry(entry);
    size_t used = 0;
    for (size_t index = 0; index < RANGE_ROWS; index++) {
        if (ranges[index].entry != entry) continue;
        require(used < MODEL_ROWS_MAX);
        catalog_rows[used++] = (model_row){ranges[index].offset, ranges[index].bytes, ranges[index].count, ranges[index].low, ranges[index].high};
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
    if ((data[1] & 1) != 0) shape_payload(entry, &length);
    layout = evcat_layout(own_entry(entry), buffer, length);
    require(layout == model_layout(entry, length));
    if (layout == EVCAT_VALID) require(evcat_values(own_entry(entry), buffer, length) == model_values(entry));
    else require((uint32_t)evcat_values(own_entry(entry), buffer, length) <= EVCAT_OUT_OF_RANGE);
    return 0;
}
