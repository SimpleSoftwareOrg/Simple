#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/rt/evlink/src/evlink_internal.h"

uint64_t evlink_round8(uint64_t value) {
    return (value + (EVLINK_ALIGN - 1)) & ~(uint64_t)(EVLINK_ALIGN - 1);
}

bool evlink_aligned(const void *pointer) {
    return pointer != NULL && __builtin_is_aligned(pointer, EVLINK_ALIGN);
}

evlink_reader evlink_reader_of(const unsigned char *bytes, uint32_t size) {
    evlink_reader reader = {bytes, size, 0, bytes == NULL && size > 0};
    return reader;
}

const unsigned char *evlink_read_bytes(evlink_reader *reader, uint32_t count) {
    const unsigned char *start;
    if (reader->broken || (uint64_t)reader->position + count > reader->size) {
        reader->broken = true;
        return NULL;
    }
    start = reader->bytes + reader->position;
    reader->position += count;
    return start;
}

uint16_t evlink_read16(evlink_reader *reader) {
    const unsigned char *bytes = evlink_read_bytes(reader, sizeof(uint16_t));
    return bytes == NULL ? 0 : core_load_le16(bytes);
}

uint64_t evlink_read64(evlink_reader *reader) {
    const unsigned char *bytes = evlink_read_bytes(reader, sizeof(uint64_t));
    return bytes == NULL ? 0 : core_load_le64(bytes);
}

void evlink_read_zero(evlink_reader *reader, uint32_t count) {
    const unsigned char *bytes = evlink_read_bytes(reader, count);
    uint32_t index;
    for (index = 0; bytes != NULL && index < count; index++) {
        if (bytes[index] != 0) reader->broken = true;
    }
}

bool evlink_read_done(const evlink_reader *reader) {
    return !reader->broken && reader->position == reader->size;
}

static bool room_for(const evlink_writer *writer, uint32_t count) {
    return (uint64_t)writer->position + count <= writer->cap;
}

void evlink_put16(evlink_writer *writer, uint16_t value) {
    if (!room_for(writer, sizeof value)) return;
    core_store_le16(writer->bytes + writer->position, value);
    writer->position += sizeof value;
}

void evlink_put32(evlink_writer *writer, uint32_t value) {
    evlink_put16(writer, value & UINT16_MAX);
    evlink_put16(writer, value >> CORE_BITS_OF_16);
}

void evlink_put64(evlink_writer *writer, uint64_t value) {
    evlink_put32(writer, value & UINT32_MAX);
    evlink_put32(writer, value >> CORE_BITS_OF_32);
}

void evlink_put_bytes(evlink_writer *writer, const unsigned char *bytes, uint32_t count) {
    if (!room_for(writer, count)) return;
    memcpy(writer->bytes + writer->position, bytes, count);
    writer->position += count;
}

void evlink_put_zero(evlink_writer *writer, uint32_t count) {
    if (!room_for(writer, count)) return;
    memset(writer->bytes + writer->position, 0, count);
    writer->position += count;
}
