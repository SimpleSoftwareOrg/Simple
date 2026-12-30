#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/fmt/pngrows/src/pngrows_internal.h"

void pngrows_parse_init(pngrows_parse_t *parse) {
    parse->width = 0;
    parse->height = 0;
    parse->channels = 0;
    parse->idat_length = 0;
    parse->have_ihdr = false;
    parse->have_idat = false;
    parse->idat_ended = false;
    parse->have_iend = false;
}

static bool pngrows_type_is(const pngrows_chunk_t *chunk, const char *name) {
    return memcmp(chunk->type, name, PNGROWS_CHUNK_TYPE_BYTES) == 0;
}

static pngrows_rc_t pngrows_check_chunk_crc(const pngrows_chunk_t *chunk) {
    uint32_t crc = pngrows_crc32(chunk->type, PNGROWS_CHUNK_TYPE_BYTES + chunk->length);
    if (crc != core_load_be32(chunk->data + chunk->length)) {
        return PNGROWS_BAD_CRC;
    }
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_reader_next(pngrows_reader_t *reader, pngrows_chunk_t *chunk) {
    size_t position = reader->position;
    if (position > reader->length || reader->length - position < PNGROWS_CHUNK_MIN_BYTES) {
        return PNGROWS_TRUNCATED;
    }
    uint32_t data_length = core_load_be32(reader->bytes + position);
    if (data_length > PNGROWS_LENGTH_MAX) {
        return PNGROWS_BAD_CHUNK_LENGTH;
    }
    size_t payload = data_length;
    if (payload > reader->length - position - PNGROWS_CHUNK_MIN_BYTES) {
        return PNGROWS_TRUNCATED;
    }
    chunk->type = reader->bytes + position + PNGROWS_CHUNK_TYPE_OFFSET;
    chunk->data = reader->bytes + position + PNGROWS_CHUNK_DATA_OFFSET;
    chunk->length = data_length;
    reader->position = position + PNGROWS_CHUNK_MIN_BYTES + payload;
    return pngrows_check_chunk_crc(chunk);
}

static pngrows_rc_t pngrows_handle_ihdr(const pngrows_chunk_t *chunk, pngrows_parse_t *parse) {
    pngrows_header_t header;
    pngrows_rc_t status = pngrows_parse_ihdr_fields(chunk->data, chunk->length, &header);
    if (status != PNGROWS_OK) {
        return status;
    }
    parse->width = header.width;
    parse->height = header.height;
    parse->channels = header.channels;
    parse->have_ihdr = true;
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_handle_iend(const pngrows_chunk_t *chunk, pngrows_parse_t *parse) {
    if (chunk->length != 0u) {
        return PNGROWS_BAD_IEND_LENGTH;
    }
    if (!parse->have_idat) {
        return PNGROWS_MISSING_IDAT;
    }
    parse->have_iend = true;
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_handle_idat(const pngrows_chunk_t *chunk, uint8_t *idat,
                                        pngrows_parse_t *parse) {
    size_t payload = chunk->length;
    if (parse->idat_ended) {
        return PNGROWS_IDAT_NOT_CONSECUTIVE;
    }
    if (payload > PNGROWS_IDAT_MAX - parse->idat_length) {
        return PNGROWS_IDAT_TOO_LARGE;
    }
    memcpy(idat + parse->idat_length, chunk->data, payload);
    parse->idat_length += payload;
    parse->have_idat = true;
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_skip_ancillary(pngrows_parse_t *parse) {
    if (parse->have_idat) {
        parse->idat_ended = true;
    }
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_handle_first_chunk(const pngrows_chunk_t *chunk, pngrows_parse_t *parse) {
    if (!pngrows_type_is(chunk, "IHDR")) {
        return PNGROWS_IHDR_NOT_FIRST;
    }
    return pngrows_handle_ihdr(chunk, parse);
}

static pngrows_rc_t pngrows_handle_fixed_chunk(const pngrows_chunk_t *chunk, pngrows_parse_t *parse,
                                               bool *handled) {
    *handled = true;
    if (pngrows_type_is(chunk, "IHDR")) {
        return PNGROWS_IHDR_NOT_FIRST;
    }
    if (pngrows_type_is(chunk, "PLTE")) {
        return PNGROWS_PLTE_REFUSED;
    }
    if (pngrows_type_is(chunk, "IEND")) {
        return pngrows_handle_iend(chunk, parse);
    }
    *handled = false;
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_handle_chunk(const pngrows_chunk_t *chunk, uint8_t *idat,
                                         pngrows_parse_t *parse) {
    if (!parse->have_ihdr) {
        return pngrows_handle_first_chunk(chunk, parse);
    }
    bool handled = false;
    pngrows_rc_t status = pngrows_handle_fixed_chunk(chunk, parse, &handled);
    if (status != PNGROWS_OK || handled) {
        return status;
    }
    if (pngrows_type_is(chunk, "IDAT")) {
        return pngrows_handle_idat(chunk, idat, parse);
    }
    if ((chunk->type[0] & PNGROWS_TYPE_ANCILLARY) != 0) {
        return pngrows_skip_ancillary(parse);
    }
    return PNGROWS_UNKNOWN_CRITICAL;
}

static pngrows_rc_t pngrows_parse_step(pngrows_reader_t *reader, uint8_t *idat, pngrows_parse_t *parse) {
    pngrows_chunk_t chunk;
    pngrows_rc_t status = pngrows_reader_next(reader, &chunk);
    if (status != PNGROWS_OK) {
        return status;
    }
    status = pngrows_handle_chunk(&chunk, idat, parse);
    if (status != PNGROWS_OK) {
        return status;
    }
    if (parse->have_iend && reader->position != reader->length) {
        return PNGROWS_TRAILING_DATA;
    }
    return PNGROWS_OK;
}

pngrows_rc_t pngrows_parse_chunks(const uint8_t *bytes, size_t length, uint8_t *idat,
                                  pngrows_parse_t *parse) {
    pngrows_rc_t status = pngrows_check_signature(bytes, length);
    if (status != PNGROWS_OK) {
        return status;
    }
    pngrows_reader_t reader = {bytes, length, PNGROWS_SIGNATURE_BYTES};
    while (!parse->have_iend && reader.position < length) {
        status = pngrows_parse_step(&reader, idat, parse);
        if (status != PNGROWS_OK) {
            return status;
        }
    }
    if (!parse->have_iend) {
        return parse->have_ihdr ? PNGROWS_MISSING_IEND : PNGROWS_TRUNCATED;
    }
    return PNGROWS_OK;
}
