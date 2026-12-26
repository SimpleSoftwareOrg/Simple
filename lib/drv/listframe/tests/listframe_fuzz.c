#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/listframe/tests/listframe_kit.h"

enum { FUZZ_ROOM = 8192, FUZZ_GUARD = 64, FUZZ_CLEAN = 0xA5, FUZZ_SEAL_BIT = 128, FUZZ_STEP_BYTES = 3 };

static unsigned char fuzz_frame[LISTFRAME_MOST_BYTES];
static unsigned char fuzz_work[LISTFRAME_MOST_BYTES];
static unsigned char fuzz_again[LISTFRAME_MOST_BYTES];
static unsigned char fuzz_room[FUZZ_ROOM + FUZZ_GUARD];
static listframe_group fuzz_group;
static listframe fuzz_into;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void listfuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void listfuzz_take(const listframe *piece) {
    listframe_together answer = listframe_group_take(&fuzz_group, piece);
    listfuzz_require((answer == LISTFRAME_WHOLE) == (fuzz_group.whole > 0u && fuzz_group.missing == 0u) || answer == LISTFRAME_OTHER);
    listfuzz_require(fuzz_group.whole <= FUZZ_ROOM);
    for (uint32_t index = fuzz_group.whole; index < sizeof fuzz_room; index++) {
        listfuzz_require(fuzz_room[index] == FUZZ_CLEAN);
    }
}

static void listfuzz_inside(const unsigned char *frame, uint32_t length) {
    const unsigned char *name = (const unsigned char *)fuzz_into.name.ptr;
    const unsigned char *end = frame + length;
    listfuzz_require((fuzz_into.count == 0u) == (fuzz_into.bytes == NULL) && (fuzz_into.name.len == 0u) == (name == NULL));
    listfuzz_require(fuzz_into.count == 0u || fuzz_into.bytes + fuzz_into.count == end);
    listfuzz_require(fuzz_into.name.len == 0u || (name > frame && name + fuzz_into.name.len + fuzz_into.count == end));
}

static void listfuzz_read(const unsigned char *bytes, uint32_t length) {
    unsigned char *frame = fuzz_frame + sizeof fuzz_frame - length;
    uint32_t again = 0;
    memcpy(frame, bytes, length);
    if (listframe_read(frame, length, &fuzz_into) != LISTFRAME_OK) {
        listfuzz_require(listframe_kit_zeros(&fuzz_into));
        return;
    }
    listfuzz_inside(frame, length);
    listfuzz_require(listframe_write(fuzz_again, &again, &fuzz_into) == LISTFRAME_OK);
    listfuzz_require(again == length && memcmp(fuzz_again, frame, length) == 0);
    listfuzz_take(&fuzz_into);
}

static void listfuzz_changed(const uint8_t *data, size_t size) {
    uint32_t length = listframe_kit_put(fuzz_work, LISTFRAME_KIT_SAMPLE, listframe_kit_kind(data[0]));
    listfuzz_require(length > 0u);
    for (size_t place = 1; place + FUZZ_STEP_BYTES <= size; place += FUZZ_STEP_BYTES) {
        fuzz_work[((size_t)data[place] << 8 | data[place + 1u]) % length] = data[place + 2u];
    }
    if ((data[0] & FUZZ_SEAL_BIT) != 0u) {
        listframe_kit_seal(fuzz_work, length);
    }
    listfuzz_read(fuzz_work, length);
}

static void listfuzz_no_gap(void) {
    for (uint32_t index = 0; fuzz_group.whole > 0u && fuzz_group.missing == 0u && index < fuzz_group.whole; index++) {
        listfuzz_require(fuzz_room[index] == 0u);
    }
}

static void listfuzz_pieces(const uint8_t *data, size_t size) {
    memset(fuzz_work, 0, sizeof fuzz_work);
    for (size_t place = 0; place + FUZZ_STEP_BYTES <= size; place += FUZZ_STEP_BYTES) {
        uint32_t whole = LISTFRAME_GROUP_LEAST + 8u * ((data[0] + data[1] * 4u + (data[place] & 1u)) % 1024u);
        uint32_t begin = data[place + 1u] % 4u * LISTFRAME_PIECE_BYTES;
        uint32_t rest = whole > begin ? whole - begin : 1u;
        fuzz_into.kind = LISTFRAME_PIECE;
        fuzz_into.count = rest < LISTFRAME_PIECE_BYTES ? rest : LISTFRAME_PIECE_BYTES;
        fuzz_into.bytes = fuzz_work;
        fuzz_into.body.piece = (listframe_piece){.list = 1, .writer = data[place + 2u] % 2u, .place = 64, .whole = whole, .begin = begin};
        listfuzz_take(&fuzz_into);
        listfuzz_no_gap();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(fuzz_room, FUZZ_CLEAN, sizeof fuzz_room);
    listframe_group_begin(&fuzz_group, fuzz_room, FUZZ_ROOM);
    if (size > 0u && size <= LISTFRAME_MOST_BYTES) {
        listfuzz_read(data, size & UINT32_MAX);
    }
    if (size > 0u) {
        listfuzz_changed(data, size);
    }
    memset(fuzz_room, FUZZ_CLEAN, sizeof fuzz_room);
    listframe_group_begin(&fuzz_group, fuzz_room, FUZZ_ROOM);
    listfuzz_pieces(data, size);
    return 0;
}
