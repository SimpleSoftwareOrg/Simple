#include <stdlib.h>
#include <string.h>

#include "systems/pictures/shared/nights/tests/nights_bench.h"

enum { MODEL_STEPS = 64, MODEL_NIGHTS = 4, MODEL_PARTS = 3, MODEL_DAYS = 6 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

typedef struct model_part {
    bool held;
    uint32_t value;
} model_part;

static model_part model_parts[MODEL_NIGHTS][MODEL_PARTS];

static void model_require(bool holds) {
    if (!holds) abort();
}

static void model_send(uint32_t night, uint32_t part, uint32_t value) {
    static const char *const words[] = {"a", "bb", "ccc", "dddd"};
    if (part == 0) nights_bench_set(night + 1, 1000 + (int64_t)value, 90000000 + (int64_t)value);
    if (part == 1) nights_bench_name(night + 1, words[value]);
    if (part == 2) nights_bench_lineup(night + 1, words[value], value + 1);
}

static void model_step(const uint8_t *data) {
    uint32_t night = data[0] % MODEL_NIGHTS;
    uint32_t part = data[1] % (MODEL_PARTS + 1);
    int64_t day = 10 + data[2] % MODEL_DAYS;
    uint32_t value = data[3] % 4u;
    nights_bench_day(day);
    if (part == MODEL_PARTS) {
        nights_bench_remove(night + 1);
        memset(model_parts[night], 0, sizeof model_parts[night]);
        return;
    }
    model_send(night, part, value);
    model_parts[night][part] = (model_part){.held = true, .value = value};
}

static void model_check_night(uint32_t night) {
    const model_part *parts = model_parts[night];
    const nights_night *held = nights_bench_night(night + 1);
    model_require((held != NULL) == parts[0].held);
    if (held == NULL) return;
    model_require(held->start_s == 1000 + (int64_t)parts[0].value);
    model_require(held->name_bytes == (parts[1].held ? parts[1].value + 1 : 0));
    model_require(held->djs_bytes == (parts[2].held ? parts[2].value + 1 : 0));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    nights_bench_open();
    memset(model_parts, 0, sizeof model_parts);
    for (uint32_t step = 0; step < MODEL_STEPS && (size_t)(step + 1) * 4 <= size; step++) model_step(data + (size_t)step * 4);
    for (uint32_t night = 0; night < MODEL_NIGHTS; night++) model_check_night(night);
    return 0;
}
