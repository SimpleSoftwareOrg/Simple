#include "lib/fmt/jpeghead/src/jpeghead_internal.h"

static jpeghead_rc_t jpeghead_check_dqt_info(const jpeghead_state_t *state, uint32_t info_byte,
                                             uint32_t *table_ident, size_t *table_bytes) {
    uint32_t precision = (info_byte >> JPEGHEAD_HALF_BITS) & JPEGHEAD_HALF_MASK;
    uint32_t ident = info_byte & JPEGHEAD_HALF_MASK;
    if (precision > 1u || ident >= JPEGHEAD_DQT_TABLES_MAX) {
        return JPEGHEAD_BAD_DQT;
    }
    uint32_t bit = 1u << ident;
    if ((state->dqt_mask & bit) != 0u) {
        return JPEGHEAD_BAD_DQT;
    }
    *table_ident = ident;
    *table_bytes = (precision == 1u) ? JPEGHEAD_DQT_BYTES_16 : JPEGHEAD_DQT_BYTES_8;
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_check_dqt_table(jpeghead_state_t *state,
                                              const jpeghead_segment_t *segment, size_t *offset) {
    uint32_t info_byte = segment->data[*offset];
    *offset += 1u;
    uint32_t table_ident = 0u;
    size_t table_bytes = 0u;
    jpeghead_rc_t status = jpeghead_check_dqt_info(state, info_byte, &table_ident, &table_bytes);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    if (table_bytes > segment->length - *offset) {
        return JPEGHEAD_BAD_DQT;
    }
    state->dqt_mask |= 1u << table_ident;
    *offset += table_bytes;
    return JPEGHEAD_OK;
}

jpeghead_rc_t jpeghead_check_dqt(jpeghead_state_t *state, const jpeghead_segment_t *segment) {
    if (segment->length == 0u) {
        return JPEGHEAD_BAD_DQT;
    }
    size_t offset = 0u;
    while (offset < segment->length) {
        jpeghead_rc_t status = jpeghead_check_dqt_table(state, segment, &offset);
        if (status != JPEGHEAD_OK) {
            return status;
        }
    }
    state->have_dqt = true;
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_check_dht_info(uint32_t info_byte) {
    uint32_t table_class = (info_byte >> JPEGHEAD_HALF_BITS) & JPEGHEAD_HALF_MASK;
    uint32_t table_ident = info_byte & JPEGHEAD_HALF_MASK;
    if (table_class > 1u || table_ident >= JPEGHEAD_DHT_TABLES_MAX) {
        return JPEGHEAD_BAD_DHT;
    }
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_sum_dht_counts(const uint8_t *counts, uint32_t *symbol_total) {
    uint32_t total = 0u;
    for (uint32_t index = 0u; index < JPEGHEAD_DHT_COUNTS; index++) {
        total += counts[index];
    }
    if (total > JPEGHEAD_DHT_SYMBOLS_MAX) {
        return JPEGHEAD_BAD_DHT;
    }
    *symbol_total = total;
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_skip_dht_symbols(const jpeghead_segment_t *segment, size_t *offset) {
    uint32_t symbol_total = 0u;
    jpeghead_rc_t status = jpeghead_sum_dht_counts(segment->data + *offset + 1u, &symbol_total);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    *offset += 1u + JPEGHEAD_DHT_COUNTS;
    if (symbol_total > segment->length - *offset) {
        return JPEGHEAD_BAD_DHT;
    }
    *offset += symbol_total;
    return JPEGHEAD_OK;
}

static jpeghead_rc_t jpeghead_check_dht_table(const jpeghead_segment_t *segment, size_t *offset) {
    size_t header_bytes = 1u + JPEGHEAD_DHT_COUNTS;
    if (header_bytes > segment->length - *offset) {
        return JPEGHEAD_BAD_DHT;
    }
    jpeghead_rc_t status = jpeghead_check_dht_info(segment->data[*offset]);
    if (status != JPEGHEAD_OK) {
        return status;
    }
    return jpeghead_skip_dht_symbols(segment, offset);
}

jpeghead_rc_t jpeghead_check_dht(jpeghead_state_t *state, const jpeghead_segment_t *segment) {
    if (segment->length == 0u) {
        return JPEGHEAD_BAD_DHT;
    }
    size_t offset = 0u;
    while (offset < segment->length) {
        jpeghead_rc_t status = jpeghead_check_dht_table(segment, &offset);
        if (status != JPEGHEAD_OK) {
            return status;
        }
    }
    state->have_dht = true;
    return JPEGHEAD_OK;
}
