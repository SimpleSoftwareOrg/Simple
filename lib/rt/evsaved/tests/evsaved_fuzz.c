#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evsaved/tests/evsaved_kit.h"

enum { KIND_MASK = 0x3F, KINDS = 3, NARROW = 0x40, SEALED = 0x80, FUZZ_KEY = 1, FUZZ_GUARD = 0xA5 };

static unsigned char fuzz_room[EVSAVED_KIT_IMAGE_BYTES + 1];
static unsigned char fuzz_files[KINDS][EVSAVED_KIT_THREE_BYTES];
static bool fuzz_ready;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void savedfuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void savedfuzz_prepare(void) {
    if (fuzz_ready) return;
    savedfuzz_require(evsaved_kit_make_small());
    memcpy(fuzz_files[1], evsaved_kit_image(), EVSAVED_KIT_SMALL_BYTES);
    savedfuzz_require(evsaved_kit_make_three());
    memcpy(fuzz_files[2], evsaved_kit_image(), EVSAVED_KIT_THREE_BYTES);
    fuzz_ready = true;
}

static uint32_t savedfuzz_image(const uint8_t *data, uint32_t size) {
    uint32_t kind = (data[0] & KIND_MASK) % KINDS;
    uint32_t count = kind == 1u ? EVSAVED_KIT_SMALL_BYTES : EVSAVED_KIT_THREE_BYTES;
    unsigned char *image = evsaved_kit_image();
    if (kind == 0u) {
        memcpy(image, data + 1, size - 1u);
        return size - 1u;
    }
    memcpy(image, fuzz_files[kind], count);
    for (uint32_t place = 1; place + 2u < size; place += 3u) {
        image[((uint32_t)data[place] << 8 | data[place + 1u]) % count] = data[place + 2u];
    }
    if ((data[0] & SEALED) != 0u) evsaved_kit_seal(count);
    return count;
}

static bool savedfuzz_twice(const evsaved_kit_verdict *verdict, uint32_t index) {
    uint32_t same = 0;
    for (uint32_t other = 0; other < verdict->parts; other++) {
        same += core_str_eq(verdict->found[other].name, verdict->found[index].name);
    }
    return same > 1u;
}

static void savedfuzz_part(evsaved *saved, const evsaved_input *part) {
    uint32_t count = 0;
    memset(fuzz_room, FUZZ_GUARD, sizeof fuzz_room);
    savedfuzz_require(evsaved_read_part(saved, part->name, (evsaved_room){fuzz_room, part->count}, &count) == EVSAVED_OK);
    savedfuzz_require(count == part->count && memcmp(fuzz_room, part->bytes, count) == 0);
    savedfuzz_require(fuzz_room[count] == FUZZ_GUARD);
}

static void savedfuzz_compare(uint32_t window_bytes, uint32_t bytes) {
    evsaved_head wanted = evsaved_kit_head(0, 0, FUZZ_KEY);
    const evsaved_kit_verdict *verdict = evsaved_kit_judge(bytes, wanted.key);
    evsaved_head found;
    evsaved saved;
    uint32_t count = 0;
    evsaved_rc answer;
    savedfuzz_require(evsaved_kit_reader(&saved, window_bytes));
    answer = evsaved_find(&saved, wanted.key, &found);
    savedfuzz_require(answer == (verdict->usable ? EVSAVED_OK : EVSAVED_NONE));
    if (answer != EVSAVED_OK) {
        savedfuzz_require(evsaved_read_part(&saved, core_str_from_cstr("abc"), (evsaved_room){NULL, 0}, &count) == EVSAVED_NONE);
        return;
    }
    savedfuzz_require(found.group == verdict->group && found.parts == verdict->parts);
    for (uint32_t index = 0; index < verdict->parts; index++) {
        if (!savedfuzz_twice(verdict, index)) savedfuzz_part(&saved, &verdict->found[index]);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t count;
    if (size == 0u || size > EVSAVED_KIT_IMAGE_BYTES) return 0;
    savedfuzz_prepare();
    count = savedfuzz_image(data, size & UINT32_MAX);
    savedfuzz_require(evsaved_kit_start() && evsaved_kit_store(0, count));
    savedfuzz_compare((data[0] & NARROW) != 0u ? EVSAVED_WINDOW_LEAST : EVSAVED_KIT_WINDOW, count);
    return 0;
}
