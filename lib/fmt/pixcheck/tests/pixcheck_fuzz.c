#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/pixcheck/pixcheck.h"

enum {
    PIXCHECK_FUZZ_ROW_BYTES = 3 * 4096,
    PIXCHECK_FUZZ_REFERENCE_BYTES = 64 * 64 * 3,
    PIXCHECK_FUZZ_FRAME_SPAN = 4100,
    PIXCHECK_FUZZ_RECT_SPAN = 65,
    PIXCHECK_FUZZ_ROW_LIMIT = 256,
    PIXCHECK_FUZZ_INDEX_SPAN = 4200,
    PIXCHECK_FUZZ_PERCENT_SCALE = 100
};

typedef struct pixcheck_fuzz_reader {
    const uint8_t *bytes;
    size_t size;
    size_t offset;
} pixcheck_fuzz_reader;

static uint8_t pixcheck_fuzz_row[PIXCHECK_FUZZ_ROW_BYTES];
static uint8_t pixcheck_fuzz_reference[PIXCHECK_FUZZ_REFERENCE_BYTES];

static uint8_t pixcheck_fuzz_byte(pixcheck_fuzz_reader *reader) {
    if (reader->offset >= reader->size) {
        return 0;
    }
    uint8_t value = reader->bytes[reader->offset];
    reader->offset++;
    return value;
}

static uint16_t pixcheck_fuzz_u16(pixcheck_fuzz_reader *reader) {
    uint32_t low = pixcheck_fuzz_byte(reader);
    uint32_t high = pixcheck_fuzz_byte(reader);
    return (uint16_t)(low | (high << 8u));
}

static pixcheck_kind pixcheck_fuzz_kind(pixcheck_fuzz_reader *reader) {
    uint8_t selector = pixcheck_fuzz_byte(reader);
    if (selector % 3u == 0u) {
        return PIXCHECK_KIND_HASH;
    }
    if (selector % 3u == 1u) {
        return PIXCHECK_KIND_CROP;
    }
    return PIXCHECK_KIND_COUNT;
}

static void pixcheck_fuzz_crop_reference(pixcheck_fuzz_reader *reader, pixcheck_request *request) {
    request->reference = pixcheck_fuzz_reference;
    uint64_t expected = (uint64_t)request->rect.width * (uint64_t)request->rect.height *
                        (uint64_t)PIXCHECK_RGB_CHANNELS;
    uint8_t length_mode = pixcheck_fuzz_byte(reader);
    if (length_mode == 0u && expected <= sizeof pixcheck_fuzz_reference) {
        request->reference_len = (size_t)expected;
    } else {
        request->reference_len = (size_t)pixcheck_fuzz_u16(reader) % 60000u;
    }
}

static void pixcheck_fuzz_request(pixcheck_fuzz_reader *reader, pixcheck_request *request) {
    memset(request, 0, sizeof *request);
    request->frame_width = (uint32_t)pixcheck_fuzz_u16(reader) % PIXCHECK_FUZZ_FRAME_SPAN;
    request->frame_height = (uint32_t)pixcheck_fuzz_u16(reader) % PIXCHECK_FUZZ_FRAME_SPAN;
    request->rect.left = (uint32_t)pixcheck_fuzz_u16(reader) % PIXCHECK_FUZZ_FRAME_SPAN;
    request->rect.top = (uint32_t)pixcheck_fuzz_u16(reader) % PIXCHECK_FUZZ_FRAME_SPAN;
    request->rect.width = (uint32_t)pixcheck_fuzz_byte(reader) % PIXCHECK_FUZZ_RECT_SPAN;
    request->rect.height = (uint32_t)pixcheck_fuzz_byte(reader) % PIXCHECK_FUZZ_RECT_SPAN;
    request->kind = pixcheck_fuzz_kind(reader);
    request->delta = pixcheck_fuzz_byte(reader);
    request->tol_pct = pixcheck_fuzz_byte(reader);
    if (request->kind == PIXCHECK_KIND_CROP) {
        pixcheck_fuzz_crop_reference(reader, request);
    } else {
        request->reference = (pixcheck_fuzz_byte(reader) & 1u) != 0u ? pixcheck_fuzz_reference : NULL;
        request->reference_len = (size_t)pixcheck_fuzz_byte(reader);
    }
}

static void pixcheck_fuzz_fill_buffer(uint8_t *bytes, size_t capacity, uint8_t base,
                                      pixcheck_fuzz_reader *reader) {
    memset(bytes, base, capacity);
    size_t wanted = (size_t)pixcheck_fuzz_byte(reader);
    for (size_t index = 0; index < wanted && index < capacity; index++) {
        bytes[index] = pixcheck_fuzz_byte(reader);
    }
}

static void pixcheck_fuzz_buffers(pixcheck_fuzz_reader *reader) {
    pixcheck_fuzz_fill_buffer(pixcheck_fuzz_row, sizeof pixcheck_fuzz_row, 0x5Au, reader);
    pixcheck_fuzz_fill_buffer(pixcheck_fuzz_reference, sizeof pixcheck_fuzz_reference, 0xA5u, reader);
}

static void pixcheck_fuzz_known_code(pixcheck_code code) {
    if ((uint32_t)code > (uint32_t)PIXCHECK_REFUSED_HASH) {
        abort();
    }
}

static bool pixcheck_fuzz_row_pointer(pixcheck_fuzz_reader *reader) {
    return (pixcheck_fuzz_byte(reader) & 0x80u) == 0u;
}

static pixcheck_code pixcheck_fuzz_feed(pixcheck_fuzz_reader *reader, pixcheck_run *run, bool sequential,
                                       uint32_t *fed) {
    while (reader->offset < reader->size && *fed < (uint32_t)PIXCHECK_FUZZ_ROW_LIMIT) {
        pixcheck_row row;
        if (sequential) {
            row.index = *fed;
        } else {
            row.index = (uint32_t)pixcheck_fuzz_u16(reader) % PIXCHECK_FUZZ_INDEX_SPAN;
        }
        row.bytes = pixcheck_fuzz_row_pointer(reader) ? pixcheck_fuzz_row : NULL;
        pixcheck_code code = pixcheck_feed(run, &row);
        pixcheck_fuzz_known_code(code);
        if (code != PIXCHECK_OK) {
            return code;
        }
        *fed = *fed + 1u;
    }
    return PIXCHECK_OK;
}

static void pixcheck_fuzz_check_crop(const pixcheck_request *request, const pixcheck_result *result) {
    if (request->kind != PIXCHECK_KIND_CROP) {
        return;
    }
    uint64_t pixels = (uint64_t)request->rect.width * (uint64_t)request->rect.height;
    if (result->differing > pixels) {
        abort();
    }
    uint64_t allowed = (uint64_t)request->tol_pct * pixels;
    bool computed = result->differing * (uint64_t)PIXCHECK_FUZZ_PERCENT_SCALE <= allowed;
    if (result->match != computed) {
        abort();
    }
}

static void pixcheck_fuzz_apply(const pixcheck_request *request, pixcheck_fuzz_reader *reader) {
    pixcheck_run run;
    pixcheck_result result;
    pixcheck_code code = pixcheck_begin(&run, request);
    pixcheck_fuzz_known_code(code);
    if (code != PIXCHECK_OK) {
        pixcheck_row row = {0, pixcheck_fuzz_row};
        if (pixcheck_feed(&run, &row) != code || pixcheck_end(&run, &result) != code) {
            abort();
        }
        return;
    }
    bool sequential = (pixcheck_fuzz_byte(reader) & 1u) != 0u;
    uint32_t fed = 0;
    pixcheck_code feed_code = pixcheck_fuzz_feed(reader, &run, sequential, &fed);
    code = pixcheck_end(&run, &result);
    pixcheck_fuzz_known_code(code);
    if (feed_code != PIXCHECK_OK && code != feed_code) {
        abort();
    }
    if (code == PIXCHECK_OK) {
        pixcheck_fuzz_check_crop(request, &result);
        if (pixcheck_end(&run, &result) != PIXCHECK_OK) {
            abort();
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    pixcheck_fuzz_reader reader = {data, size, 0};
    pixcheck_request request;
    pixcheck_fuzz_request(&reader, &request);
    pixcheck_fuzz_buffers(&reader);
    pixcheck_fuzz_apply(&request, &reader);
    return 0;
}
