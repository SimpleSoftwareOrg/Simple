#include "apps/factory/check/hands/hands.h"

#include <string.h>

enum { HANDS_READ_DECIMAL = 10 };

static const char hands_read_header[] = "factory-hands 1\n";

typedef struct hands_reader {
    const char *data;
    size_t size;
    size_t pos;
    hands_list *list;
} hands_reader;

typedef struct hands_esc_pair {
    hands_text_view raw;
    hands_text_view encoded;
    bool escape_space;
} hands_esc_pair;

static bool read_literal(hands_reader *reader, const char *text) {
    size_t len = strlen(text);
    if (len > reader->size - reader->pos) return false;
    if (memcmp(reader->data + reader->pos, text, len) != 0) return false;
    reader->pos += len;
    return true;
}

static int32_t hex_digit(unsigned char letter) {
    if (letter >= '0' && letter <= '9') return letter - '0';
    if (letter >= 'A' && letter <= 'F') return letter - 'A' + 10;
    return -1;
}

static unsigned char byte_of(unsigned int value) {
    unsigned char result = 0u;
    for (unsigned char bit = 128u; bit > 0u; bit /= 2u) {
        if (value >= bit) {
            result += bit;
            value -= bit;
        }
    }
    return result;
}

static bool read_escape_byte(const char *src, size_t len, size_t *pos, char *out) {
    int32_t high;
    int32_t low;
    if (*pos + 4u > len || src[*pos + 1u] != 'x') return false;
    high = hex_digit((unsigned char)src[*pos + 2u]);
    low = hex_digit((unsigned char)src[*pos + 3u]);
    if (high < 0 || low < 0) return false;
    *out = (char)byte_of(((unsigned int)high << 4u) | (unsigned int)low);
    *pos += 4u;
    return true;
}

static bool canonical_escaped(const hands_esc_pair *pair) {
    size_t raw_pos = 0u;
    size_t enc_pos = 0u;
    while (raw_pos < pair->raw.len) {
        size_t step = hands_escape_step(pair->raw.data + raw_pos, pair->raw.len - raw_pos, pair->escape_space);
        if (step == 0u) {
            if (!hands_match_hex((unsigned char)pair->raw.data[raw_pos], pair->encoded.data, pair->encoded.len,
                                 &enc_pos)) {
                return false;
            }
            raw_pos++;
        } else {
            if (enc_pos + step > pair->encoded.len) return false;
            if (memcmp(pair->encoded.data + enc_pos, pair->raw.data + raw_pos, step) != 0) return false;
            raw_pos += step;
            enc_pos += step;
        }
    }
    return enc_pos == pair->encoded.len;
}

static hands_read_rc read_next_byte(hands_reader *reader, char *decoded) {
    if (reader->data[reader->pos] == '\n') return HANDS_READ_FORMAT;
    if (reader->data[reader->pos] == '\\') {
        return read_escape_byte(reader->data, reader->size, &reader->pos, decoded) ? HANDS_READ_OK : HANDS_READ_FORMAT;
    }
    *decoded = reader->data[reader->pos];
    reader->pos++;
    return HANDS_READ_OK;
}

static hands_read_rc read_escaped(hands_reader *reader, char stop, bool escape_space, hands_span *span) {
    size_t start = reader->pos;
    uint32_t pool_start = reader->list->pool_used;
    while (reader->pos < reader->size && reader->data[reader->pos] != stop) {
        char decoded = 0;
        hands_read_rc status = read_next_byte(reader, &decoded);
        if (status != HANDS_READ_OK) return status;
        if (reader->list->pool_used >= HANDS_POOL_BYTES) return HANDS_READ_LIMIT;
        reader->list->pool[reader->list->pool_used] = decoded;
        reader->list->pool_used++;
    }
    if (reader->pos >= reader->size) return HANDS_READ_TRUNCATED;
    span->offset = pool_start;
    span->len = reader->list->pool_used - pool_start;
    const hands_esc_pair pair = {
        .raw = {reader->list->pool + span->offset, span->len},
        .encoded = {reader->data + start, reader->pos - start},
        .escape_space = escape_space};
    return canonical_escaped(&pair) ? HANDS_READ_OK : HANDS_READ_FORMAT;
}

static bool read_u64(hands_reader *reader, uint64_t *out) {
    size_t start = reader->pos;
    uint64_t value = 0u;
    while (reader->pos < reader->size) {
        unsigned char letter = (unsigned char)reader->data[reader->pos];
        if (letter < '0' || letter > '9') break;
        uint64_t digit = (uint64_t)(letter - '0');
        if (value > (UINT64_MAX - digit) / HANDS_READ_DECIMAL) return false;
        value = value * HANDS_READ_DECIMAL + digit;
        reader->pos++;
    }
    if (reader->pos == start) return false;
    if (reader->pos - start > 1u && reader->data[start] == '0') return false;
    *out = value;
    return true;
}

static bool read_reason(hands_reader *reader, uint8_t *reason) {
    for (uint8_t code = 1u; code <= HANDS_WRONG_FORM; code++) {
        size_t mark = reader->pos;
        if (read_literal(reader, hands_reason_text(code)) && read_literal(reader, "\n")) {
            *reason = code;
            return true;
        }
        reader->pos = mark;
    }
    return false;
}

static bool lower_hex(unsigned char letter) {
    return (letter >= '0' && letter <= '9') || (letter >= 'a' && letter <= 'f');
}

static hands_read_rc read_digest(hands_reader *reader, hands_span *out) {
    uint32_t start;
    if (reader->size - reader->pos < HANDS_DIGEST_HEX + 1u) return HANDS_READ_TRUNCATED;
    for (size_t index = 0u; index < HANDS_DIGEST_HEX; index++) {
        if (!lower_hex((unsigned char)reader->data[reader->pos + index])) return HANDS_READ_FORMAT;
    }
    if (reader->data[reader->pos + HANDS_DIGEST_HEX] != '\n') return HANDS_READ_FORMAT;
    start = reader->list->pool_used;
    if (!hands_pool_put(reader->list, reader->data + reader->pos, HANDS_DIGEST_HEX, out)) return HANDS_READ_LIMIT;
    out->offset = start;
    reader->pos += HANDS_DIGEST_HEX + 1u;
    return HANDS_READ_OK;
}

static bool read_space_u64(hands_reader *reader, uint64_t *out) {
    return read_literal(reader, " ") && read_u64(reader, out);
}

static hands_read_rc read_limits(hands_reader *reader, hands_block *block) {
    uint64_t untrusted = 0u;
    if (!read_literal(reader, " limits ") || !read_u64(reader, &block->mem_default_bytes)) return HANDS_READ_FORMAT;
    if (!read_space_u64(reader, &block->cpu_default_ms)) return HANDS_READ_FORMAT;
    if (!read_space_u64(reader, &block->nproc_limit)) return HANDS_READ_FORMAT;
    if (!read_space_u64(reader, &untrusted) || untrusted > 1u) return HANDS_READ_FORMAT;
    if (!read_literal(reader, "\n")) return HANDS_READ_FORMAT;
    block->untrusted = untrusted == 1u ? 1u : 0u;
    return HANDS_READ_OK;
}

static hands_read_rc read_accepted_tail(hands_reader *reader, hands_block *block) {
    uint64_t args = 0u;
    uint64_t envs = 0u;
    if (!read_u64(reader, &args) || args >= HANDS_ARGS_MAX) return HANDS_READ_FORMAT;
    if (!read_literal(reader, " environment ")) return HANDS_READ_FORMAT;
    if (!read_u64(reader, &envs) || envs > HANDS_ENV_MAX) return HANDS_READ_FORMAT;
    if (!read_literal(reader, " credential ")) return HANDS_READ_FORMAT;
    if (read_literal(reader, "yes")) {
        block->credential = 1u;
    } else if (read_literal(reader, "no")) {
        block->credential = 0u;
    } else {
        return HANDS_READ_FORMAT;
    }
    block->arg_count = hands_u32_of(args);
    block->env_count = hands_u32_of(envs);
    block->reason = HANDS_OK;
    return read_limits(reader, block);
}

static hands_read_rc read_values(hands_reader *reader, hands_block *block) {
    block->val_count = 0u;
    while (reader->pos + 3u <= reader->size && memcmp(reader->data + reader->pos, " v ", 3u) == 0) {
        hands_read_rc status;
        if (block->val_count >= HANDS_VALS_MAX) return HANDS_READ_LIMIT;
        reader->pos += 3u;
        status = read_escaped(reader, '\n', false, &block->values[block->val_count]);
        if (status != HANDS_READ_OK) return status;
        reader->pos++;
        block->val_count++;
    }
    return HANDS_READ_OK;
}

static hands_read_rc read_args(hands_reader *reader, hands_block *block) {
    for (uint32_t index = 0u; index < block->arg_count; index++) {
        uint64_t number = 0u;
        hands_read_rc status;
        if (!read_literal(reader, " ") || !read_u64(reader, &number) || number != (uint64_t)index + 1u) {
            return HANDS_READ_FORMAT;
        }
        if (!read_literal(reader, " ")) return HANDS_READ_FORMAT;
        status = read_escaped(reader, '\n', false, &block->args[index]);
        if (status != HANDS_READ_OK) return status;
        reader->pos++;
    }
    return HANDS_READ_OK;
}

static hands_read_rc read_envs(hands_reader *reader, hands_block *block) {
    for (uint32_t index = 0u; index < block->env_count; index++) {
        hands_read_rc status;
        if (!read_literal(reader, " e ")) return HANDS_READ_FORMAT;
        status = read_escaped(reader, ' ', true, &block->envs[index]);
        if (status != HANDS_READ_OK) return status;
        if (read_literal(reader, " digest ")) {
            status = read_digest(reader, &block->env_digests[index]);
            if (status != HANDS_READ_OK) return status;
        } else if (read_literal(reader, " value not compared\n")) {
            block->env_digests[index] = (hands_span){0u, 0u};
        } else {
            return HANDS_READ_FORMAT;
        }
    }
    return HANDS_READ_OK;
}

static bool read_block_meta(hands_reader *reader, hands_block *block) {
    return read_literal(reader, " seq ") && read_u64(reader, &block->seq) &&
           read_literal(reader, " times ") && read_u64(reader, &block->times);
}

static hands_read_rc read_block_head(hands_reader *reader, hands_block *block) {
    hands_read_rc status = read_escaped(reader, ' ', true, &block->program);
    if (status != HANDS_READ_OK || !read_literal(reader, " set ")) return status != HANDS_READ_OK ? status : HANDS_READ_FORMAT;
    status = read_escaped(reader, ' ', true, &block->set_name);
    if (status != HANDS_READ_OK) return status;
    if (!read_block_meta(reader, block)) return HANDS_READ_FORMAT;
    if (read_literal(reader, " refused ")) {
        return read_reason(reader, &block->reason) ? HANDS_READ_OK : HANDS_READ_FORMAT;
    }
    return read_literal(reader, " arguments ") ? read_accepted_tail(reader, block) : HANDS_READ_FORMAT;
}

static hands_read_rc read_block(hands_reader *reader) {
    hands_block *block;
    hands_read_rc status;
    if (reader->list->block_count >= HANDS_BLOCKS_MAX) return HANDS_READ_LIMIT;
    block = &reader->list->blocks[reader->list->block_count];
    memset(block, 0, sizeof *block);
    status = read_block_head(reader, block);
    if (status == HANDS_READ_OK) status = read_values(reader, block);
    if (status == HANDS_READ_OK && block->reason == HANDS_OK) {
        status = read_args(reader, block);
        if (status == HANDS_READ_OK) status = read_envs(reader, block);
    }
    if (status != HANDS_READ_OK) return status;
    block->key_hash = hands_block_hash(reader->list, block);
    reader->list->block_count++;
    return HANDS_READ_OK;
}

static hands_read_rc read_trailer(hands_reader *reader, uint32_t block_count) {
    uint64_t expected = 0u;
    if (!read_literal(reader, "end ")) return HANDS_READ_TRUNCATED;
    if (!read_u64(reader, &expected) || !read_literal(reader, "\n")) return HANDS_READ_FORMAT;
    if (expected != block_count || reader->pos != reader->size) return HANDS_READ_FORMAT;
    return HANDS_READ_OK;
}

hands_read_rc hands_read_list(const char *data, size_t size, hands_list *list) {
    hands_reader reader = {.data = data, .size = size, .list = list};
    if (data == NULL || list == NULL) return HANDS_READ_FORMAT;
    hands_list_reset(list);
    if (!read_literal(&reader, hands_read_header)) return HANDS_READ_FORMAT;
    while (reader.pos < reader.size && read_literal(&reader, "program ")) {
        hands_read_rc status = read_block(&reader);
        if (status != HANDS_READ_OK) return status;
    }
    return read_trailer(&reader, list->block_count);
}
