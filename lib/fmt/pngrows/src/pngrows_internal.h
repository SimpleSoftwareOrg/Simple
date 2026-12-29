#ifndef LIB_FMT_PNGROWS_SRC_PNGROWS_INTERNAL_H
#define LIB_FMT_PNGROWS_SRC_PNGROWS_INTERNAL_H

#include "lib/fmt/pngrows/pngrows.h"

enum {
    PNGROWS_SIGNATURE_BYTES = 8,
    PNGROWS_CHUNK_TYPE_BYTES = 4,
    PNGROWS_CHUNK_TYPE_OFFSET = 4,
    PNGROWS_CHUNK_DATA_OFFSET = 8,
    PNGROWS_CHUNK_PREFIX_BYTES = 16,
    PNGROWS_CHUNK_MIN_BYTES = 12,
    PNGROWS_IHDR_BYTES = 13,
    PNGROWS_IHDR_CHUNK_BYTES = 33,
    PNGROWS_LENGTH_MAX = 2147483647,
    PNGROWS_FILTER_NONE = 0,
    PNGROWS_FILTER_SUB = 1,
    PNGROWS_FILTER_UP = 2,
    PNGROWS_FILTER_AVERAGE = 3,
    PNGROWS_FILTER_PAETH = 4
};

typedef struct pngrows_header_t {
    uint32_t width;
    uint32_t height;
    uint32_t channels;
} pngrows_header_t;

typedef struct pngrows_chunk_t {
    const uint8_t *type;
    const uint8_t *data;
    uint32_t length;
} pngrows_chunk_t;

typedef struct pngrows_reader_t {
    const uint8_t *bytes;
    size_t length;
    size_t position;
} pngrows_reader_t;

typedef struct pngrows_parse_t {
    uint32_t width;
    uint32_t height;
    uint32_t channels;
    size_t idat_length;
    bool have_ihdr;
    bool have_idat;
    bool idat_ended;
    bool have_iend;
} pngrows_parse_t;

__attribute__((warn_unused_result)) uint32_t pngrows_load_be32(const uint8_t *bytes);
__attribute__((warn_unused_result)) uint32_t pngrows_crc32(const uint8_t *bytes, size_t length);
__attribute__((warn_unused_result)) pngrows_rc_t pngrows_check_signature(const uint8_t *bytes, size_t length);
__attribute__((warn_unused_result)) pngrows_rc_t pngrows_parse_ihdr_fields(const uint8_t *data, size_t length, pngrows_header_t *header);
void pngrows_parse_init(pngrows_parse_t *parse);
__attribute__((warn_unused_result)) pngrows_rc_t pngrows_parse_chunks(const uint8_t *bytes, size_t length, uint8_t *idat,
                                                                      pngrows_parse_t *parse);

#endif
