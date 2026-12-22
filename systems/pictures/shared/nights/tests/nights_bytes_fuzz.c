#include <stdlib.h>
#include <string.h>

#include "systems/pictures/shared/nights/tests/nights_bench.h"

enum { BYTES_STEPS = 12, BYTES_ROOM = 12000, BYTES_KINDS = 8 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const uint16_t bytes_kinds[BYTES_KINDS] = {
    PICTURES_FOREIGN_CALENDAR_EVENT_SET, PICTURES_FOREIGN_CALENDAR_EVENT_NAMED, PICTURES_FOREIGN_CALENDAR_EVENT_REMOVED,
    PICTURES_FOREIGN_CALENDAR_EVENT_SERIES_SET, PICTURES_FOREIGN_CALENDAR_EVENT_CONTENT_SET,
    PICTURES_FOREIGN_CALENDAR_EVENT_IMAGES_SET, SETS_OK_GIVEN, SETS_CLOCK_TICK};

static const uint32_t bytes_fixed[BYTES_KINDS] = {sizeof(calendar_event_set), sizeof(calendar_put_name), sizeof(calendar_drop_event),
                                                  sizeof(calendar_put_event_series), sizeof(calendar_event_content_set),
                                                  sizeof(calendar_event_images_set), sizeof(sets_ok_given), sizeof(clock_tick)};

static void bytes_require(bool holds) {
    if (!holds) abort();
}

static size_t bytes_step(const uint8_t *data, size_t size) {
    static _Alignas(8) unsigned char payload[BYTES_ROOM];
    uint32_t kind = data[0] % BYTES_KINDS;
    uint32_t length = bytes_fixed[kind] + (uint32_t)data[1] * 37u;
    size_t given = size - 2 < length ? size - 2 : length;
    memset(payload, data[1], sizeof payload);
    memcpy(payload, data + 2, given);
    nights_bench_day(data[1]);
    bytes_require(nights_bench_fold(bytes_kinds[kind], payload, length));
    return given + 2;
}

static void bytes_check(const nights_book *book) {
    for (uint32_t index = 0; index < NIGHTS_COUNT; index++) {
        const nights_night *night = &book->nights[index];
        bytes_require(night->name_bytes <= NIGHTS_NAME && night->djs_bytes <= NIGHTS_DJS && night->image_count <= NIGHTS_IMAGES);
        bytes_require(night->parts < 32);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t used = 0;
    nights_bench_open();
    for (uint32_t step = 0; step < BYTES_STEPS && size - used > 2; step++) used += bytes_step(data + used, size - used);
    bytes_check(nights_bench_book());
    return 0;
}
