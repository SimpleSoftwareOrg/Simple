#include "lib/base/core/bytes.h"
#include "lib/fmt/jpegwrite/src/jpegwrite_internal.h"

enum {
    JPEGWRITE_APP0_LEN = 16,
    JPEGWRITE_DQT_LEN = 132,
    JPEGWRITE_SOF0_LEN = 17,
    JPEGWRITE_DHT_LEN = 418,
    JPEGWRITE_SOS_LEN = 12,
    JPEGWRITE_DHT_TABLE_COUNT = 4,
    JPEGWRITE_SAMPLE_BITS = 8
};

static const uint8_t JPEGWRITE_APP0_PAYLOAD[14] = {
    'J', 'F', 'I', 'F', 0x00u,
    0x01u, 0x01u,
    0x00u,
    0x00u, 0x01u,
    0x00u, 0x01u,
    0x00u, 0x00u
};

static const uint8_t JPEGWRITE_SOF0_COMP[10] = {
    0x03u,
    0x01u, 0x11u, 0x00u,
    0x02u, 0x11u, 0x01u,
    0x03u, 0x11u, 0x01u
};

static const uint8_t JPEGWRITE_SOS_PAYLOAD[10] = {
    0x03u,
    0x01u, 0x00u,
    0x02u, 0x11u,
    0x03u, 0x11u,
    0x00u, 0x3fu, 0x00u
};

bool jpegwrite_emit_byte(jpegwrite_work_t *work, uint8_t value) {
    if (work->status != JPEGWRITE_OK) {
        return false;
    }
    if (work->written >= work->capacity) {
        work->status = JPEGWRITE_BUFFER_TOO_SMALL;
        return false;
    }
    work->output[work->written] = value;
    work->written += 1u;
    return true;
}

static bool jpegwrite_emit_bytes(jpegwrite_work_t *work, const uint8_t *bytes, size_t count) {
    for (size_t index = 0u; index < count; index++) {
        if (!jpegwrite_emit_byte(work, bytes[index])) {
            return false;
        }
    }
    return true;
}

bool jpegwrite_emit_be16(jpegwrite_work_t *work, uint32_t value) {
    uint8_t high = jpegwrite_byte(value >> CORE_BITS_OF_BYTE);
    uint8_t low = jpegwrite_byte(value);
    if (!jpegwrite_emit_byte(work, high)) {
        return false;
    }
    return jpegwrite_emit_byte(work, low);
}

static bool jpegwrite_emit_marker(jpegwrite_work_t *work, uint8_t marker) {
    if (!jpegwrite_emit_byte(work, JPEGWRITE_MARKER_PREFIX)) {
        return false;
    }
    return jpegwrite_emit_byte(work, marker);
}

static bool jpegwrite_emit_stuffed(jpegwrite_work_t *work, uint8_t value) {
    if (!jpegwrite_emit_byte(work, value)) {
        return false;
    }
    if (value == JPEGWRITE_MARKER_PREFIX) {
        return jpegwrite_emit_byte(work, JPEGWRITE_MARKER_STUFF);
    }
    return true;
}

bool jpegwrite_emit_bits(jpegwrite_work_t *work, uint32_t bits, uint32_t count) {
    if (count == 0u) {
        return true;
    }
    uint32_t mask = (1u << count) - 1u;
    work->bit_buffer = (work->bit_buffer << count) | (bits & mask);
    work->bit_count += count;
    while (work->bit_count >= CORE_BITS_OF_BYTE) {
        work->bit_count -= CORE_BITS_OF_BYTE;
        uint8_t byte_val = jpegwrite_byte(work->bit_buffer >> work->bit_count);
        if (!jpegwrite_emit_stuffed(work, byte_val)) {
            return false;
        }
    }
    return true;
}

bool jpegwrite_flush_bits(jpegwrite_work_t *work) {
    if (work->bit_count == 0u) {
        return true;
    }
    uint32_t pad = CORE_BITS_OF_BYTE - work->bit_count;
    uint32_t padded = (work->bit_buffer << pad) | ((1u << pad) - 1u);
    work->bit_buffer = 0u;
    work->bit_count = 0u;
    return jpegwrite_emit_stuffed(work, jpegwrite_byte(padded));
}

static bool jpegwrite_write_dqt_table(jpegwrite_work_t *work, uint8_t info,
                                      const uint8_t quant[JPEGWRITE_QUANT_VALUES]) {
    const uint8_t *zigzag = jpegwrite_zigzag_table();
    if (!jpegwrite_emit_byte(work, info)) {
        return false;
    }
    for (uint32_t index = 0u; index < JPEGWRITE_QUANT_VALUES; index++) {
        if (!jpegwrite_emit_byte(work, quant[zigzag[index]])) {
            return false;
        }
    }
    return true;
}

static bool jpegwrite_write_sof0(jpegwrite_work_t *work) {
    if (!jpegwrite_emit_marker(work, JPEGWRITE_MARKER_SOF0)) {
        return false;
    }
    if (!jpegwrite_emit_be16(work, JPEGWRITE_SOF0_LEN)) {
        return false;
    }
    if (!jpegwrite_emit_byte(work, JPEGWRITE_SAMPLE_BITS)) {
        return false;
    }
    if (!jpegwrite_emit_be16(work, work->height) || !jpegwrite_emit_be16(work, work->width)) {
        return false;
    }
    return jpegwrite_emit_bytes(work, JPEGWRITE_SOF0_COMP, sizeof JPEGWRITE_SOF0_COMP);
}

static bool jpegwrite_write_dht_one(jpegwrite_work_t *work, uint32_t index) {
    jpegwrite_huff_table_t entry = jpegwrite_dht_entry(index);
    if (!jpegwrite_emit_byte(work, entry.info)) {
        return false;
    }
    if (!jpegwrite_emit_bytes(work, entry.counts, JPEGWRITE_DHT_COUNTS)) {
        return false;
    }
    return jpegwrite_emit_bytes(work, entry.symbols, entry.symbol_count);
}

static bool jpegwrite_write_dht(jpegwrite_work_t *work) {
    if (!jpegwrite_emit_marker(work, JPEGWRITE_MARKER_DHT)) {
        return false;
    }
    if (!jpegwrite_emit_be16(work, JPEGWRITE_DHT_LEN)) {
        return false;
    }
    for (uint32_t index = 0u; index < JPEGWRITE_DHT_TABLE_COUNT; index++) {
        if (!jpegwrite_write_dht_one(work, index)) {
            return false;
        }
    }
    return true;
}

static bool jpegwrite_write_app0(jpegwrite_work_t *work) {
    if (!jpegwrite_emit_marker(work, JPEGWRITE_MARKER_APP0)) {
        return false;
    }
    if (!jpegwrite_emit_be16(work, JPEGWRITE_APP0_LEN)) {
        return false;
    }
    return jpegwrite_emit_bytes(work, JPEGWRITE_APP0_PAYLOAD, sizeof JPEGWRITE_APP0_PAYLOAD);
}

static bool jpegwrite_write_dqt(jpegwrite_work_t *work) {
    if (!jpegwrite_emit_marker(work, JPEGWRITE_MARKER_DQT)) {
        return false;
    }
    if (!jpegwrite_emit_be16(work, JPEGWRITE_DQT_LEN)) {
        return false;
    }
    if (!jpegwrite_write_dqt_table(work, 0x00u, work->quant_luma)) {
        return false;
    }
    return jpegwrite_write_dqt_table(work, 0x01u, work->quant_chroma);
}

static bool jpegwrite_write_sos(jpegwrite_work_t *work) {
    if (!jpegwrite_emit_marker(work, JPEGWRITE_MARKER_SOS)) {
        return false;
    }
    if (!jpegwrite_emit_be16(work, JPEGWRITE_SOS_LEN)) {
        return false;
    }
    return jpegwrite_emit_bytes(work, JPEGWRITE_SOS_PAYLOAD, sizeof JPEGWRITE_SOS_PAYLOAD);
}

bool jpegwrite_write_headers(jpegwrite_work_t *work) {
    if (!jpegwrite_emit_marker(work, JPEGWRITE_MARKER_SOI)) {
        return false;
    }
    if (!jpegwrite_write_app0(work) || !jpegwrite_write_dqt(work)) {
        return false;
    }
    if (!jpegwrite_write_sof0(work) || !jpegwrite_write_dht(work)) {
        return false;
    }
    return jpegwrite_write_sos(work);
}

bool jpegwrite_write_eoi(jpegwrite_work_t *work) {
    return jpegwrite_emit_marker(work, JPEGWRITE_MARKER_EOI);
}
