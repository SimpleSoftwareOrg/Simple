#include <stdint.h>
#include <string.h>

#include "lib/view/argtext/argtext.h"
#include "systems/money/books/ask_lines/src/ask_lines_glue.h"

enum {
    ASK_LINES_BLOCK_BYTES = 64,
    ASK_LINES_ROUNDS = 64,
    ASK_LINES_STATE_WORDS = 8,
    ASK_LINES_DIGEST_BYTES = 32,
    ASK_LINES_BYTE_BITS = 8,
    ASK_LINES_LENGTH_BYTES = 8,
    ASK_LINES_WORD_BYTES = 4,
    ASK_LINES_FIRST_WORDS = 16,
    ASK_LINES_FINAL_BIT = 0x80,
    ASK_LINES_WORD_BITS = ASK_LINES_WORD_BYTES * ASK_LINES_BYTE_BITS,
    ASK_LINES_THIRD_BYTE_SHIFT = ASK_LINES_BYTE_BITS,
    ASK_LINES_SECOND_BYTE_SHIFT = ASK_LINES_THIRD_BYTE_SHIFT + ASK_LINES_BYTE_BITS,
    ASK_LINES_TOP_BYTE_SHIFT = ASK_LINES_SECOND_BYTE_SHIFT + ASK_LINES_BYTE_BITS,
    ASK_LINES_THIRD_BYTE_AT = 2,
    ASK_LINES_LAST_BYTE_AT = ASK_LINES_WORD_BYTES - 1,
    ASK_LINES_SCHEDULE_LATE_BACK = 2,
    ASK_LINES_SCHEDULE_MIDDLE_BACK = 7,
    ASK_LINES_SCHEDULE_EARLY_BACK = 15,
    ASK_LINES_SCHEDULE_OLDEST_BACK = ASK_LINES_FIRST_WORDS,
    ASK_LINES_SMALL_EARLY_FIRST_ROTATE = 7,
    ASK_LINES_SMALL_EARLY_SECOND_ROTATE = 18,
    ASK_LINES_SMALL_EARLY_SHIFT = 3,
    ASK_LINES_SMALL_LATE_FIRST_ROTATE = 17,
    ASK_LINES_SMALL_LATE_SECOND_ROTATE = 19,
    ASK_LINES_SMALL_LATE_SHIFT = 10,
    ASK_LINES_BIG_LATE_FIRST_ROTATE = 6,
    ASK_LINES_BIG_LATE_SECOND_ROTATE = 11,
    ASK_LINES_BIG_LATE_THIRD_ROTATE = 25,
    ASK_LINES_BIG_EARLY_FIRST_ROTATE = 2,
    ASK_LINES_BIG_EARLY_SECOND_ROTATE = 13,
    ASK_LINES_BIG_EARLY_THIRD_ROTATE = 22
};

enum { ASK_LINES_WORK_A, ASK_LINES_WORK_B, ASK_LINES_WORK_C, ASK_LINES_WORK_D, ASK_LINES_WORK_E, ASK_LINES_WORK_F, ASK_LINES_WORK_G, ASK_LINES_WORK_H };

_Static_assert(ARGTEXT_BANK_REF_MAX < ASK_LINES_BLOCK_BYTES - ASK_LINES_LENGTH_BYTES, "a ref text is hashed in one block");
_Static_assert(BOOKS_REF_BYTES <= ASK_LINES_DIGEST_BYTES, "a ref is a prefix of the digest");

static const uint32_t ask_lines_round_constants[ASK_LINES_ROUNDS] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u,
};

static const uint32_t ask_lines_initial_state[ASK_LINES_STATE_WORDS] = {
    0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au, 0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};

static uint32_t ask_lines_rotate(uint32_t value, unsigned bits) {
    return (value >> bits) | (value << (ASK_LINES_WORD_BITS - bits));
}

static uint32_t ask_lines_word_at(const uint8_t *bytes) {
    return ((uint32_t)bytes[0] << ASK_LINES_TOP_BYTE_SHIFT) | ((uint32_t)bytes[1] << ASK_LINES_SECOND_BYTE_SHIFT) |
           ((uint32_t)bytes[ASK_LINES_THIRD_BYTE_AT] << ASK_LINES_THIRD_BYTE_SHIFT) | (uint32_t)bytes[ASK_LINES_LAST_BYTE_AT];
}

static void ask_lines_expand(const uint8_t *block, uint32_t *schedule) {
    for (size_t round = 0; round < ASK_LINES_FIRST_WORDS; round++) {
        schedule[round] = ask_lines_word_at(block + round * ASK_LINES_WORD_BYTES);
    }
    for (size_t round = ASK_LINES_FIRST_WORDS; round < ASK_LINES_ROUNDS; round++) {
        uint32_t early = schedule[round - ASK_LINES_SCHEDULE_EARLY_BACK], late = schedule[round - ASK_LINES_SCHEDULE_LATE_BACK];
        uint32_t small_early = ask_lines_rotate(early, ASK_LINES_SMALL_EARLY_FIRST_ROTATE) ^
                               ask_lines_rotate(early, ASK_LINES_SMALL_EARLY_SECOND_ROTATE) ^ (early >> ASK_LINES_SMALL_EARLY_SHIFT);
        uint32_t small_late = ask_lines_rotate(late, ASK_LINES_SMALL_LATE_FIRST_ROTATE) ^
                              ask_lines_rotate(late, ASK_LINES_SMALL_LATE_SECOND_ROTATE) ^ (late >> ASK_LINES_SMALL_LATE_SHIFT);
        schedule[round] = schedule[round - ASK_LINES_SCHEDULE_OLDEST_BACK] + small_early + schedule[round - ASK_LINES_SCHEDULE_MIDDLE_BACK] +
                          small_late;
    }
}

static void ask_lines_mix(uint32_t *work, uint32_t constant, uint32_t scheduled) {
    uint32_t big_late = ask_lines_rotate(work[ASK_LINES_WORK_E], ASK_LINES_BIG_LATE_FIRST_ROTATE) ^
                        ask_lines_rotate(work[ASK_LINES_WORK_E], ASK_LINES_BIG_LATE_SECOND_ROTATE) ^
                        ask_lines_rotate(work[ASK_LINES_WORK_E], ASK_LINES_BIG_LATE_THIRD_ROTATE);
    uint32_t choose = (work[ASK_LINES_WORK_E] & work[ASK_LINES_WORK_F]) ^ (~work[ASK_LINES_WORK_E] & work[ASK_LINES_WORK_G]);
    uint32_t first = work[ASK_LINES_WORK_H] + big_late + choose + constant + scheduled;
    uint32_t big_early = ask_lines_rotate(work[ASK_LINES_WORK_A], ASK_LINES_BIG_EARLY_FIRST_ROTATE) ^
                         ask_lines_rotate(work[ASK_LINES_WORK_A], ASK_LINES_BIG_EARLY_SECOND_ROTATE) ^
                         ask_lines_rotate(work[ASK_LINES_WORK_A], ASK_LINES_BIG_EARLY_THIRD_ROTATE);
    uint32_t majority = (work[ASK_LINES_WORK_A] & work[ASK_LINES_WORK_B]) ^ (work[ASK_LINES_WORK_A] & work[ASK_LINES_WORK_C]) ^
                        (work[ASK_LINES_WORK_B] & work[ASK_LINES_WORK_C]);
    memmove(&work[ASK_LINES_WORK_B], &work[ASK_LINES_WORK_A], (ASK_LINES_STATE_WORDS - 1u) * sizeof work[0]);
    work[ASK_LINES_WORK_E] += first;
    work[ASK_LINES_WORK_A] = first + big_early + majority;
}

static void ask_lines_compress(uint32_t *state, const uint8_t *block) {
    uint32_t schedule[ASK_LINES_ROUNDS];
    uint32_t work[ASK_LINES_STATE_WORDS];
    ask_lines_expand(block, schedule);
    memcpy(work, state, sizeof work);
    for (size_t round = 0; round < ASK_LINES_ROUNDS; round++) {
        ask_lines_mix(work, ask_lines_round_constants[round], schedule[round]);
    }
    for (size_t word = 0; word < ASK_LINES_STATE_WORDS; word++) state[word] += work[word];
}

static void ask_lines_digest(core_str_t text, uint8_t *ref) {
    uint32_t state[ASK_LINES_STATE_WORDS];
    uint8_t block[ASK_LINES_BLOCK_BYTES];
    uint64_t bits = (uint64_t)text.len * ASK_LINES_BYTE_BITS;
    memcpy(state, ask_lines_initial_state, sizeof state);
    memset(block, 0, sizeof block);
    memcpy(block, text.ptr, text.len);
    block[text.len] = ASK_LINES_FINAL_BIT;
    for (size_t place = 0; place < ASK_LINES_LENGTH_BYTES; place++) {
        block[ASK_LINES_BLOCK_BYTES - 1u - place] = (uint8_t)(bits >> (ASK_LINES_BYTE_BITS * place));
    }
    ask_lines_compress(state, block);
    for (size_t place = 0; place < BOOKS_REF_BYTES; place++) {
        uint32_t shift = ASK_LINES_TOP_BYTE_SHIFT - ASK_LINES_BYTE_BITS * (uint32_t)(place % ASK_LINES_WORD_BYTES);
        ref[place] = (uint8_t)(state[place / ASK_LINES_WORD_BYTES] >> shift);
    }
}

void ask_lines_ref_of(core_str_t text, uint8_t ref[BOOKS_REF_BYTES]) {
    if (text.len == 0u || text.len > ARGTEXT_BANK_REF_MAX) return;
    if (bankbook_ref_from_text(text, ref)) return;
    ask_lines_digest(text, ref);
}
