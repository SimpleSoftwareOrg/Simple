#include <string.h>

#include "lib/rt/rawfile/tests/rawfile_copybook.h"

enum { NUMBER_AT = 24 };

static _Alignas(8) unsigned char g_piece[WALK_MODEL_IMAGE_BYTES];
static unsigned char g_stored[WALK_MODEL_IMAGE_BYTES];

static uint64_t load64(const unsigned char *bytes) {
    uint64_t value = 0;
    for (uint32_t index = 8; index > 0; index--) value = (value << 8) | bytes[index - 1u];
    return value;
}

bool copybook_places(copybook_source *source) {
    uint32_t offset = RAWFILE_HEADER_BYTES;
    rawfile_record record;
    source->count = 0;
    source->ends[0] = RAWFILE_HEADER_BYTES;
    while (offset < source->image.size) {
        if (!rawfile_parse(source->image.bytes + offset, source->image.size - offset, offset, &record)) return false;
        if (record.type == RAWFILE_COMMIT) {
            if (source->count == COPYBOOK_GROUPS) return false;
            source->places[source->count] = (rawfile_place){offset, load64(record.bytes + NUMBER_AT), record.crc};
            source->count++;
            source->ends[source->count] = offset + RAWFILE_COMMIT_BYTES;
        }
        offset += record.size;
    }
    return true;
}

bool copybook_mixed(copybook_source *source) {
    static const uint32_t shapes[COPYBOOK_MIXED][2] = {{1, 20},   {3, 0},     {2, 200}, {4, 16000}, {1, 65200},
                                                       {1, 5000}, {2, 32000}, {1, 0},   {7, 33}};
    if (!walk_model_start(&source->image)) return false;
    for (uint32_t index = 0; index < COPYBOOK_MIXED; index++) {
        if (!walk_model_group(&source->image, shapes[index][0], shapes[index][1])) return false;
    }
    return copybook_places(source) && source->count == COPYBOOK_MIXED;
}

bool copybook_small(copybook_source *source, uint32_t groups) {
    if (!walk_model_start(&source->image)) return false;
    for (uint32_t index = 0; index < groups; index++) {
        if (!walk_model_group(&source->image, 1, FIXTURE_LEN)) return false;
    }
    return copybook_places(source) && source->count == groups;
}

uint32_t copybook_end(const copybook_source *source, uint32_t groups) {
    return source->ends[groups];
}

bool copybook_put(const copybook_source *source, uint32_t bytes) {
    return fixture_start() && fixture_replace_raw(source->image.bytes, bytes);
}

bool copybook_file_is(const copybook_source *source, uint32_t bytes) {
    if (fixture_size() != bytes || !fixture_read(0, g_stored, bytes)) return false;
    return memcmp(g_stored, source->image.bytes, bytes) == 0;
}

rawfile_rc copybook_open(rawfile *file, rawfile_guard *guard, rawfile_opened *opened) {
    guard->poisoned = false;
    return fixture_open(file, guard, NULL, opened);
}

bool copybook_begin(const copybook_source *source, rawfile *file, rawfile_guard *guard) {
    rawfile_opened opened;
    if (!fixture_start()) return false;
    if (rawfile_begin_copy(fixture_port(), fixture_name(), source->image.bytes, RAWFILE_HEADER_BYTES) != RAWFILE_OK) return false;
    return copybook_open(file, guard, &opened) == RAWFILE_OK && !opened.created;
}

rawfile_rc copybook_take_bytes(rawfile *file, const unsigned char *bytes, uint32_t count) {
    memcpy(g_piece, bytes, count);
    return rawfile_take(file, g_piece, count);
}

rawfile_rc copybook_take(rawfile *file, const copybook_source *source, uint32_t from, uint32_t until) {
    uint32_t start = copybook_end(source, from);
    return copybook_take_bytes(file, source->image.bytes + start, copybook_end(source, until) - start);
}

rawfile_rc copybook_aside(rawfile *file, uint64_t offset, uint64_t *records) {
    rawfile_aside aside = {fixture_buffer(), FIXTURE_BUFFER_BYTES, UINT64_MAX};
    rawfile_rc result = rawfile_set_aside(file, offset, &aside);
    *records = aside.records;
    return result;
}

core_str_t copybook_side_name(void) {
    return core_str_from_cstr("events.cut");
}

core_str_t copybook_mark_name(void) {
    return core_str_from_cstr("events.poisoned");
}
