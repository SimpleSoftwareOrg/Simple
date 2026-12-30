#include <string.h>

#include "lib/fmt/pngrows/src/pngrows_internal.h"
#include "rt/conv.h"

typedef struct pngrows_decode_t {
    pngrows_work_t *work;
    const pngrows_request_t *request;
    const pngrows_parse_t *parse;
    uint8_t *previous;
    uint8_t *current;
    size_t row_bytes;
    size_t byte_index;
    uint32_t row_index;
    pngrows_rc_t failure;
} pngrows_decode_t;

enum { PNGROWS_PAETH_CORNER_WEIGHT = 2 };

static uint32_t pngrows_paeth(uint32_t left, uint32_t upper, uint32_t upper_left) {
    uint32_t distance_left = upper >= upper_left ? upper - upper_left : upper_left - upper;
    uint32_t distance_upper = left >= upper_left ? left - upper_left : upper_left - left;
    uint32_t sum = left + upper;
    uint32_t twice = upper_left * PNGROWS_PAETH_CORNER_WEIGHT;
    uint32_t distance_corner = sum >= twice ? sum - twice : twice - sum;
    if (distance_left <= distance_upper && distance_left <= distance_corner) {
        return left;
    }
    if (distance_upper <= distance_corner) {
        return upper;
    }
    return upper_left;
}

enum { PNGROWS_AVERAGE_NEIGHBORS = 2 };

static uint32_t pngrows_predictor(uint32_t filter, uint32_t left, uint32_t upper, uint32_t upper_left) {
    if (filter == PNGROWS_FILTER_NONE) {
        return 0u;
    }
    if (filter == PNGROWS_FILTER_SUB) {
        return left;
    }
    if (filter == PNGROWS_FILTER_UP) {
        return upper;
    }
    if (filter == PNGROWS_FILTER_AVERAGE) {
        return (left + upper) / PNGROWS_AVERAGE_NEIGHBORS;
    }
    return pngrows_paeth(left, upper, upper_left);
}

static void pngrows_unfilter(pngrows_decode_t *decode) {
    uint32_t row = decode->row_index;
    uint32_t channels = decode->parse->channels;
    size_t count = decode->row_bytes - 1u;
    uint32_t filter = decode->current[0];
    for (size_t column = 0; column < count; column++) {
        uint32_t left = column >= channels ? decode->current[column + 1u - channels] : 0u;
        uint32_t upper = row != 0u ? decode->previous[column + 1u] : 0u;
        uint32_t upper_left = row != 0u && column >= channels ?
                              decode->previous[column + 1u - channels] : 0u;
        uint32_t raw = decode->current[column + 1u];
        uint32_t predictor = pngrows_predictor(filter, left, upper, upper_left);
        decode->current[column + 1u] = conv_low_u8(raw + predictor);
    }
}

static void pngrows_compact_rgba(const uint8_t *source, uint8_t *target, uint32_t width) {
    for (size_t pixel = 0; pixel < width; pixel++) {
        size_t source_index = pixel * PNGROWS_CHANNELS_RGBA;
        size_t target_index = pixel * PNGROWS_CHANNELS_RGB;
        target[target_index + PNGROWS_RED] = source[source_index + PNGROWS_RED];
        target[target_index + PNGROWS_GREEN] = source[source_index + PNGROWS_GREEN];
        target[target_index + PNGROWS_BLUE] = source[source_index + PNGROWS_BLUE];
    }
}

static pngrows_rc_t pngrows_emit_row(pngrows_decode_t *decode) {
    uint32_t width = decode->parse->width;
    size_t rgb_bytes = width * PNGROWS_CHANNELS_RGB;
    const uint8_t *rgb = decode->current + 1u;
    if (decode->parse->channels == PNGROWS_CHANNELS_RGBA) {
        pngrows_compact_rgba(decode->current + 1u, decode->previous, width);
        rgb = decode->previous;
    }
    if (!decode->request->sink(decode->request->context, decode->row_index, rgb, rgb_bytes)) {
        return PNGROWS_SINK_REFUSED;
    }
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_finish_row(pngrows_decode_t *decode) {
    if (decode->row_index >= decode->parse->height) {
        return PNGROWS_BAD_SIZE;
    }
    pngrows_unfilter(decode);
    pngrows_rc_t status = pngrows_emit_row(decode);
    if (status != PNGROWS_OK) {
        return status;
    }
    uint8_t *swap = decode->previous;
    decode->previous = decode->current;
    decode->current = swap;
    decode->row_index++;
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_decode_byte(pngrows_decode_t *decode, uint8_t byte) {
    size_t position = decode->byte_index;
    if (position == 0u && byte > PNGROWS_FILTER_PAETH) {
        return PNGROWS_BAD_FILTER;
    }
    decode->current[position] = byte;
    decode->byte_index = position + 1u;
    if (decode->byte_index < decode->row_bytes) {
        return PNGROWS_OK;
    }
    decode->byte_index = 0;
    return pngrows_finish_row(decode);
}

static pngrows_rc_t pngrows_decode_feed(pngrows_decode_t *decode, const uint8_t *bytes, size_t length) {
    for (size_t index = 0; index < length; index++) {
        pngrows_rc_t status = pngrows_decode_byte(decode, bytes[index]);
        if (status != PNGROWS_OK) {
            return status;
        }
    }
    return PNGROWS_OK;
}

static bool pngrows_inflate_sink(void *context, const uint8_t *bytes, size_t length) {
    pngrows_decode_t *decode = context;
    decode->failure = pngrows_decode_feed(decode, bytes, length);
    return decode->failure == PNGROWS_OK;
}

static void pngrows_decode_init(pngrows_decode_t *decode, pngrows_work_t *work,
                                const pngrows_parse_t *parse, const pngrows_request_t *request) {
    decode->work = work;
    decode->request = request;
    decode->parse = parse;
    decode->previous = work->row_a;
    decode->current = work->row_b;
    decode->row_bytes = 1u + parse->width * parse->channels;
    decode->byte_index = 0;
    decode->row_index = 0;
    decode->failure = PNGROWS_OK;
}

static uint64_t pngrows_decode_limit(const pngrows_parse_t *parse) {
    uint64_t row_bytes = 1u + (uint64_t)parse->width * parse->channels;
    uint64_t expected = row_bytes * parse->height;
    uint64_t limit = INFLATE_OUTPUT_MAX;
    if (expected < limit) {
        limit = expected;
    }
    return limit;
}

static pngrows_rc_t pngrows_decode_result(const pngrows_decode_t *decode, inflate_rc inflate_status) {
    if (decode->failure != PNGROWS_OK) {
        return decode->failure;
    }
    if (inflate_status == INFLATE_OK) {
        return decode->row_index == decode->parse->height ? PNGROWS_OK : PNGROWS_BAD_SIZE;
    }
    if (inflate_status == INFLATE_TOO_LONG) {
        return PNGROWS_BAD_SIZE;
    }
    return PNGROWS_INFLATE_FAILED;
}

static pngrows_rc_t pngrows_decode_work(pngrows_work_t *work, const pngrows_parse_t *parse,
                                        const pngrows_request_t *request) {
    pngrows_decode_t decode;
    pngrows_decode_init(&decode, work, parse, request);
    inflate_request inflate = {
        work->idat,
        parse->idat_length,
        pngrows_decode_limit(parse),
        pngrows_inflate_sink,
        &decode
    };
    inflate_rc inflate_status = inflate_stream(&work->inflate, &inflate);
    *request->inflate_code = inflate_status;
    return pngrows_decode_result(&decode, inflate_status);
}

static bool pngrows_request_valid(const uint8_t *bytes, const pngrows_work_t *work,
                                  const pngrows_request_t *request) {
    return bytes != NULL && work != NULL && request != NULL && request->sink != NULL &&
           request->inflate_code != NULL;
}

pngrows_rc_t pngrows_read(const uint8_t *bytes, size_t length, pngrows_work_t *work,
                          const pngrows_request_t *request) {
    if (!pngrows_request_valid(bytes, work, request)) {
        return PNGROWS_ARG;
    }
    *request->inflate_code = INFLATE_OK;
    pngrows_parse_t parse;
    pngrows_parse_init(&parse);
    pngrows_rc_t status = pngrows_parse_chunks(bytes, length, work->idat, &parse);
    if (status != PNGROWS_OK) {
        return status;
    }
    return pngrows_decode_work(work, &parse, request);
}
