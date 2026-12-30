#include "apps/factory/check/hands/hands.h"

#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { HANDS_ESC_SPACE = 0x20u, HANDS_ESC_DEL = 0x7Fu, HANDS_HASH_END = 0xFF, HANDS_HEX_BITS = 4, HANDS_HEX_MOST = 15 };

static const uint64_t hands_fnv_offset = 14695981039346656037ULL;
static const uint64_t hands_fnv_prime = 1099511628211ULL;

static const char hands_header[] = "factory-hands 1\n";
static const char hands_hex[] = "0123456789ABCDEF";
static const char *const hands_reason_names[] = {
    "ok", "unknown-program", "wrong-count", "wrong-value", "wrong-form"};

const char *hands_reason_text(uint8_t reason) {
    if (reason > HANDS_WRONG_FORM) return "wrong-form";
    return hands_reason_names[reason];
}

uint32_t hands_u32_of(size_t value) {
    return core_at_most_u32(value, UINT32_MAX);
}

void hands_list_reset(hands_list *list) {
    list->block_count = 0u;
    list->pool_used = 0u;
}

bool hands_pool_put(hands_list *list, const char *src, size_t len, hands_span *out) {
    uint32_t span_len;
    if (len > HANDS_POOL_BYTES - list->pool_used) return false;
    span_len = hands_u32_of(len);
    out->offset = list->pool_used;
    out->len = span_len;
    if (len > 0u) memcpy(list->pool + list->pool_used, src, len);
    list->pool_used += span_len;
    return true;
}

const char *hands_span_ptr(const hands_list *list, hands_span span) {
    return list->pool + span.offset;
}

bool hands_span_equal(const hands_list *first, hands_span span_one, const hands_list *second, hands_span span_two) {
    if (span_one.len != span_two.len) return false;
    if (span_one.len == 0u) return true;
    return memcmp(first->pool + span_one.offset, second->pool + span_two.offset, span_one.len) == 0;
}

static uint64_t hash_bytes(uint64_t hash, const char *data, size_t len) {
    for (size_t index = 0u; index < len; index++) {
        hash ^= (unsigned char)data[index];
        hash *= hands_fnv_prime;
    }
    hash ^= HANDS_HASH_END;
    hash *= hands_fnv_prime;
    return hash;
}

static uint64_t hash_span(uint64_t hash, const hands_list *list, hands_span span) {
    return hash_bytes(hash, hands_span_ptr(list, span), span.len);
}

uint64_t hands_block_hash(const hands_list *list, const hands_block *block) {
    uint64_t hash = hands_fnv_offset;
    hash = hash_span(hash, list, block->set_name);
    hash = hash_span(hash, list, block->program);
    for (uint32_t index = 0u; index < block->val_count; index++) {
        hash = hash_span(hash, list, block->values[index]);
    }
    return hash;
}

bool hands_block_same_key(const hands_list *first, const hands_block *one, const hands_list *second,
                          const hands_block *two) {
    if (one->key_hash != two->key_hash || one->val_count != two->val_count) return false;
    if (!hands_span_equal(first, one->set_name, second, two->set_name)) return false;
    if (!hands_span_equal(first, one->program, second, two->program)) return false;
    for (uint32_t index = 0u; index < one->val_count; index++) {
        if (!hands_span_equal(first, one->values[index], second, two->values[index])) return false;
    }
    return true;
}

bool hands_block_same_dedup(const hands_list *list, const hands_block *one, const hands_block *two) {
    if (one->reason != two->reason) return false;
    return hands_block_same_key(list, one, list, two);
}

static bool needs_escape(unsigned char byte, bool escape_space) {
    if (byte < HANDS_ESC_SPACE || byte == HANDS_ESC_DEL || byte == '\\') return true;
    return escape_space && byte == HANDS_ESC_SPACE;
}

size_t hands_escape_step(const char *src, size_t left, bool escape_space) {
    size_t step = json_utf8_seq_len((const unsigned char *)src, left);
    if (step == 0u) return 0u;
    if (step == 1u && needs_escape((unsigned char)src[0], escape_space)) return 0u;
    return step;
}

static void escape_byte(unsigned char byte, char escaped[HANDS_ESCAPE_BYTES]) {
    escaped[0] = '\\';
    escaped[1] = 'x';
    escaped[HANDS_ESCAPE_HIGH] = hands_hex[byte >> HANDS_HEX_BITS];
    escaped[HANDS_ESCAPE_LOW] = hands_hex[byte & HANDS_HEX_MOST];
}

bool hands_match_hex(unsigned char byte, const char *encoded, size_t enc_len, size_t *enc_pos) {
    char seq[HANDS_ESCAPE_BYTES];
    escape_byte(byte, seq);
    if (*enc_pos + sizeof seq > enc_len || memcmp(encoded + *enc_pos, seq, sizeof seq) != 0) return false;
    *enc_pos += sizeof seq;
    return true;
}

typedef struct hands_out {
    char *buf;
    size_t cap;
    size_t used;
    bool failed;
} hands_out;

static void out_put(hands_out *out, const char *src, size_t len) {
    if (out->failed || len > out->cap - out->used) {
        out->failed = true;
        return;
    }
    if (len > 0u) memcpy(out->buf + out->used, src, len);
    out->used += len;
}

static void out_char(hands_out *out, char letter) {
    out_put(out, &letter, 1u);
}

static void out_text(hands_out *out, const char *text) {
    out_put(out, text, strlen(text));
}

static void out_u64(hands_out *out, uint64_t value) {
    char digits[HANDS_UINT_DIGITS];
    size_t len = hands_decimal(value, digits);
    out_put(out, digits, len);
}

static void out_hex(hands_out *out, unsigned char byte) {
    char seq[HANDS_ESCAPE_BYTES];
    escape_byte(byte, seq);
    out_put(out, seq, sizeof seq);
}

static void out_escaped(hands_out *out, const char *src, size_t len, bool escape_space) {
    size_t index = 0u;
    while (index < len && !out->failed) {
        size_t step = hands_escape_step(src + index, len - index, escape_space);
        if (step == 0u) {
            out_hex(out, (unsigned char)src[index]);
            index++;
        } else {
            out_put(out, src + index, step);
            index += step;
        }
    }
}

void hands_put_escaped(FILE *out, const char *src, size_t len, bool escape_space) {
    size_t index = 0u;
    while (index < len) {
        size_t step = hands_escape_step(src + index, len - index, escape_space);
        if (step == 0u) {
            char seq[HANDS_ESCAPE_BYTES];
            escape_byte((unsigned char)src[index], seq);
            if (fwrite(seq, 1u, sizeof seq, out) != sizeof seq) return;
            index++;
        } else {
            if (fwrite(src + index, 1u, step, out) != step) return;
            index += step;
        }
    }
}

bool hands_write_escaped(FILE *out, const char *src, size_t len, bool escape_space) {
    hands_put_escaped(out, src, len, escape_space);
    return ferror(out) == 0;
}

static void out_span(hands_out *out, const hands_list *list, hands_span span, bool escape_space) {
    out_escaped(out, hands_span_ptr(list, span), span.len, escape_space);
}

static void out_limits(hands_out *out, const hands_block *block) {
    out_text(out, " limits ");
    out_u64(out, block->mem_default_bytes);
    out_char(out, ' ');
    out_u64(out, block->cpu_default_ms);
    out_char(out, ' ');
    out_u64(out, block->nproc_limit);
    out_text(out, block->untrusted ? " 1\n" : " 0\n");
}

static void out_accepted_head(hands_out *out, const hands_block *block) {
    out_text(out, " arguments ");
    out_u64(out, block->arg_count);
    out_text(out, " environment ");
    out_u64(out, block->env_count);
    out_text(out, block->credential ? " credential yes" : " credential no");
    out_limits(out, block);
}

static void out_block_head(hands_out *out, const hands_list *list, const hands_block *block) {
    out_text(out, "program ");
    out_span(out, list, block->program, true);
    out_text(out, " set ");
    out_span(out, list, block->set_name, true);
    out_text(out, " seq ");
    out_u64(out, block->seq);
    out_text(out, " times ");
    out_u64(out, block->times);
    if (block->reason != HANDS_OK) {
        out_text(out, " refused ");
        out_text(out, hands_reason_text(block->reason));
        out_char(out, '\n');
        return;
    }
    out_accepted_head(out, block);
}

static void out_env_line(hands_out *out, const hands_list *list, const hands_block *block, uint32_t index) {
    out_text(out, " e ");
    out_span(out, list, block->envs[index], true);
    if (block->env_digests[index].len == HANDS_DIGEST_HEX) {
        out_text(out, " digest ");
        out_put(out, hands_span_ptr(list, block->env_digests[index]), HANDS_DIGEST_HEX);
        out_char(out, '\n');
    } else {
        out_text(out, " value not compared\n");
    }
}

static void out_block_body(hands_out *out, const hands_list *list, const hands_block *block) {
    for (uint32_t index = 0u; index < block->val_count; index++) {
        out_text(out, " v ");
        out_span(out, list, block->values[index], false);
        out_char(out, '\n');
    }
    if (block->reason != HANDS_OK) return;
    for (uint32_t index = 0u; index < block->arg_count; index++) {
        out_char(out, ' ');
        out_u64(out, (uint64_t)index + 1u);
        out_char(out, ' ');
        out_span(out, list, block->args[index], false);
        out_char(out, '\n');
    }
    for (uint32_t index = 0u; index < block->env_count; index++) {
        out_env_line(out, list, block, index);
    }
}

bool hands_write_list(const hands_list *list, char *out, size_t cap, size_t *used) {
    hands_out sink = {.buf = out, .cap = cap};
    if (list == NULL || out == NULL) return false;
    out_text(&sink, hands_header);
    for (uint32_t index = 0u; index < list->block_count && !sink.failed; index++) {
        out_block_head(&sink, list, &list->blocks[index]);
        out_block_body(&sink, list, &list->blocks[index]);
    }
    out_text(&sink, "end ");
    out_u64(&sink, list->block_count);
    out_char(&sink, '\n');
    if (used != NULL) *used = sink.used;
    return !sink.failed;
}

static bool write_span_line(const hands_list *list, const char *prefix, hands_span span, FILE *out) {
    if (fputs(prefix, out) == EOF) return false;
    if (!hands_write_escaped(out, hands_span_ptr(list, span), span.len, false)) return false;
    return fputc('\n', out) != EOF;
}

static bool write_block_stream(const hands_list *list, const hands_block *block, FILE *out) {
    if (fputs("program ", out) == EOF) return false;
    if (!hands_write_escaped(out, hands_span_ptr(list, block->program), block->program.len, true)) return false;
    if (fputs(" set ", out) == EOF) return false;
    if (!hands_write_escaped(out, hands_span_ptr(list, block->set_name), block->set_name.len, true)) return false;
    if (fprintf(out, " seq %llu times %llu", (unsigned long long)block->seq, (unsigned long long)block->times) < 0) {
        return false;
    }
    if (block->reason != HANDS_OK) {
        return fprintf(out, " refused %s\n", hands_reason_text(block->reason)) >= 0;
    }
    return fprintf(out, " arguments %u environment %u credential %s limits %llu %llu %llu %u\n",
                   block->arg_count, block->env_count, block->credential ? "yes" : "no",
                   (unsigned long long)block->mem_default_bytes, (unsigned long long)block->cpu_default_ms,
                   (unsigned long long)block->nproc_limit, block->untrusted ? 1u : 0u) >= 0;
}

static bool write_env_stream(const hands_list *list, const hands_block *block, uint32_t index, FILE *out) {
    if (fputs(" e ", out) == EOF) return false;
    if (!hands_write_escaped(out, hands_span_ptr(list, block->envs[index]), block->envs[index].len, true)) return false;
    if (block->env_digests[index].len == HANDS_DIGEST_HEX) {
        if (fputs(" digest ", out) == EOF) return false;
        if (fwrite(hands_span_ptr(list, block->env_digests[index]), 1u, HANDS_DIGEST_HEX, out) != HANDS_DIGEST_HEX) {
            return false;
        }
        return fputc('\n', out) != EOF;
    }
    return fputs(" value not compared\n", out) != EOF;
}

static bool write_body_stream(const hands_list *list, const hands_block *block, FILE *out) {
    for (uint32_t index = 0u; index < block->val_count; index++) {
        if (!write_span_line(list, " v ", block->values[index], out)) return false;
    }
    if (block->reason != HANDS_OK) return true;
    for (uint32_t index = 0u; index < block->arg_count; index++) {
        if (fprintf(out, " %u ", index + 1u) < 0) return false;
        if (!write_span_line(list, "", block->args[index], out)) return false;
    }
    for (uint32_t index = 0u; index < block->env_count; index++) {
        if (!write_env_stream(list, block, index, out)) return false;
    }
    return true;
}

bool hands_write_stream(const hands_list *list, FILE *out) {
    if (list == NULL || out == NULL || fputs(hands_header, out) == EOF) return false;
    for (uint32_t index = 0u; index < list->block_count; index++) {
        if (!write_block_stream(list, &list->blocks[index], out)) return false;
        if (!write_body_stream(list, &list->blocks[index], out)) return false;
    }
    return fprintf(out, "end %u\n", list->block_count) >= 0;
}
