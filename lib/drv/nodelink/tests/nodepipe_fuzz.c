#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/nodelink/nodepipe.h"

enum { FUZZ_STREAM = 16384, FUZZ_LENGTHS = 4120, FUZZ_LENGTH_BYTES = 4 };

static unsigned char fuzz_stream[FUZZ_STREAM];
static nodepipe fuzz_pipe;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void pipefuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint32_t pipefuzz_length(uint32_t spot) {
    uint32_t length = 0;
    memcpy(&length, fuzz_stream + spot, sizeof length);
    return length;
}

static bool pipefuzz_bad(uint32_t spot, uint32_t end) {
    return end - spot >= FUZZ_LENGTH_BYTES &&
           (pipefuzz_length(spot) < NODEFRAME_HEAD_BYTES || pipefuzz_length(spot) > NODEFRAME_MOST_BYTES);
}

static bool pipefuzz_whole(uint32_t spot, uint32_t end) {
    return end - spot >= FUZZ_LENGTH_BYTES && !pipefuzz_bad(spot, end) && pipefuzz_length(spot) <= end - spot;
}

static uint32_t pipefuzz_raw(const uint8_t *data, size_t size) {
    uint32_t bytes = size < FUZZ_STREAM ? (uint32_t)size : (uint32_t)FUZZ_STREAM;
    memcpy(fuzz_stream, data, bytes);
    return bytes;
}

static uint32_t pipefuzz_frames(const uint8_t *data, size_t size) {
    uint32_t end = 0;
    for (size_t place = 0; place + 1u < size; place += 2u) {
        uint32_t length = ((uint32_t)data[place] << 8 | data[place + 1u]) % FUZZ_LENGTHS;
        uint32_t bytes = length < FUZZ_LENGTH_BYTES ? (uint32_t)FUZZ_LENGTH_BYTES : length;
        if (bytes > FUZZ_STREAM - end) {
            return end;
        }
        memset(fuzz_stream + end, data[place], bytes);
        memcpy(fuzz_stream + end, &length, sizeof length);
        end += bytes;
    }
    return end;
}

static uint32_t pipefuzz_judge(uint32_t start, uint32_t spot) {
    uint32_t len = 0;
    const unsigned char *frame = nodepipe_frame(&fuzz_pipe, &len);
    pipefuzz_require((frame != NULL) == pipefuzz_whole(start, spot));
    if (frame == NULL) {
        return start;
    }
    pipefuzz_require(len == spot - start && memcmp(frame, fuzz_stream + start, len) == 0);
    nodepipe_next(&fuzz_pipe);
    return spot;
}

static void pipefuzz_feed(uint32_t end, const uint8_t *data, size_t size) {
    uint32_t start = 0;
    uint32_t spot = 0;
    for (size_t turn = 0; spot < end; turn++) {
        uint32_t piece = 1u + data[turn % size] * 5u;
        uint32_t used = 0;
        bool good;
        piece = piece < end - spot ? piece : end - spot;
        good = nodepipe_add(&fuzz_pipe, fuzz_stream + spot, piece, &used);
        pipefuzz_require(used > 0u && used <= piece);
        spot += used;
        pipefuzz_require(good == !pipefuzz_bad(start, spot));
        if (!good) {
            return;
        }
        start = pipefuzz_judge(start, spot);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t end;
    if (size == 0u) {
        return 0;
    }
    memset(&fuzz_pipe, 0, sizeof fuzz_pipe);
    end = data[0] % 4u == 0u ? pipefuzz_raw(data, size) : pipefuzz_frames(data, size);
    pipefuzz_feed(end, data, size);
    return 0;
}
