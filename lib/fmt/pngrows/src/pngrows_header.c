#include <string.h>

#include "lib/base/core/bytes.h"
#include "lib/fmt/pngrows/src/pngrows_internal.h"

static const uint8_t PNGROWS_SIGNATURE[PNGROWS_SIGNATURE_BYTES] = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A
};

pngrows_rc_t pngrows_check_signature(const uint8_t *bytes, size_t length) {
    if (length < PNGROWS_SIGNATURE_BYTES) {
        return PNGROWS_TRUNCATED;
    }
    if (memcmp(bytes, PNGROWS_SIGNATURE, PNGROWS_SIGNATURE_BYTES) != 0) {
        return PNGROWS_BAD_SIGNATURE;
    }
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_check_width(uint32_t width) {
    if (width < 1u || width > PNGROWS_WIDTH_MAX) {
        return PNGROWS_BAD_WIDTH;
    }
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_check_height(uint32_t height) {
    if (height < 1u || height > PNGROWS_HEIGHT_MAX) {
        return PNGROWS_BAD_HEIGHT;
    }
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_check_depth_color(const uint8_t *data) {
    uint32_t depth = data[PNGROWS_IHDR_DEPTH_AT];
    uint32_t color = data[PNGROWS_IHDR_COLOR_AT];
    if (depth != PNGROWS_DEPTH_SUPPORTED) {
        return PNGROWS_BAD_BIT_DEPTH;
    }
    if (color != PNGROWS_COLOR_RGB && color != PNGROWS_COLOR_RGBA) {
        return PNGROWS_BAD_COLOR_TYPE;
    }
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_check_methods(const uint8_t *data) {
    if (data[PNGROWS_IHDR_COMPRESSION_AT] != 0u) {
        return PNGROWS_BAD_COMPRESSION;
    }
    if (data[PNGROWS_IHDR_FILTER_AT] != 0u) {
        return PNGROWS_BAD_FILTER_METHOD;
    }
    if (data[PNGROWS_IHDR_INTERLACE_AT] != 0u) {
        return PNGROWS_BAD_INTERLACE;
    }
    return PNGROWS_OK;
}

static uint32_t pngrows_channels_for_color(uint32_t color) {
    return color == PNGROWS_COLOR_RGBA ? PNGROWS_CHANNELS_RGBA : PNGROWS_CHANNELS_RGB;
}

static pngrows_rc_t pngrows_check_dimensions(const uint8_t *data, pngrows_header_t *header) {
    uint32_t width = core_load_be32(data);
    uint32_t height = core_load_be32(data + PNGROWS_IHDR_HEIGHT_AT);
    pngrows_rc_t status = pngrows_check_width(width);
    if (status != PNGROWS_OK) {
        return status;
    }
    status = pngrows_check_height(height);
    if (status != PNGROWS_OK) {
        return status;
    }
    header->width = width;
    header->height = height;
    return PNGROWS_OK;
}

pngrows_rc_t pngrows_parse_ihdr_fields(const uint8_t *data, size_t length, pngrows_header_t *header) {
    if (length != PNGROWS_IHDR_BYTES) {
        return PNGROWS_BAD_IHDR_LENGTH;
    }
    pngrows_rc_t status = pngrows_check_dimensions(data, header);
    if (status != PNGROWS_OK) {
        return status;
    }
    status = pngrows_check_depth_color(data);
    if (status != PNGROWS_OK) {
        return status;
    }
    status = pngrows_check_methods(data);
    if (status != PNGROWS_OK) {
        return status;
    }
    header->channels = pngrows_channels_for_color(data[PNGROWS_IHDR_COLOR_AT]);
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_check_ihdr_shape(const uint8_t *bytes, size_t length) {
    if (length < PNGROWS_CHUNK_PREFIX_BYTES) {
        return PNGROWS_TRUNCATED;
    }
    if (memcmp(bytes + PNGROWS_FIRST_TYPE_AT, "IHDR", PNGROWS_CHUNK_TYPE_BYTES) != 0) {
        return PNGROWS_IHDR_NOT_FIRST;
    }
    uint32_t chunk_length = core_load_be32(bytes + PNGROWS_SIGNATURE_BYTES);
    if (chunk_length > PNGROWS_LENGTH_MAX) {
        return PNGROWS_BAD_CHUNK_LENGTH;
    }
    if (chunk_length != PNGROWS_IHDR_BYTES) {
        return PNGROWS_BAD_IHDR_LENGTH;
    }
    if (length < PNGROWS_IHDR_CHUNK_BYTES) {
        return PNGROWS_TRUNCATED;
    }
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_check_ihdr_crc(const uint8_t *bytes) {
    uint32_t crc = pngrows_crc32(bytes + PNGROWS_FIRST_TYPE_AT, PNGROWS_CHUNK_TYPE_BYTES + PNGROWS_IHDR_BYTES);
    if (crc != core_load_be32(bytes + PNGROWS_FIRST_CRC_AT)) {
        return PNGROWS_BAD_CRC;
    }
    return PNGROWS_OK;
}

static pngrows_rc_t pngrows_info_scan(const uint8_t *bytes, size_t length, pngrows_header_t *header) {
    pngrows_rc_t status = pngrows_check_signature(bytes, length);
    if (status != PNGROWS_OK) {
        return status;
    }
    status = pngrows_check_ihdr_shape(bytes, length);
    if (status != PNGROWS_OK) {
        return status;
    }
    status = pngrows_check_ihdr_crc(bytes);
    if (status != PNGROWS_OK) {
        return status;
    }
    return pngrows_parse_ihdr_fields(bytes + PNGROWS_CHUNK_PREFIX_BYTES, PNGROWS_IHDR_BYTES, header);
}

pngrows_rc_t pngrows_info(const uint8_t *bytes, size_t length, pngrows_info_t *info) {
    if (bytes == NULL || info == NULL) {
        return PNGROWS_ARG;
    }
    pngrows_header_t header;
    pngrows_rc_t status = pngrows_info_scan(bytes, length, &header);
    if (status != PNGROWS_OK) {
        return status;
    }
    info->width = header.width;
    info->height = header.height;
    return PNGROWS_OK;
}
