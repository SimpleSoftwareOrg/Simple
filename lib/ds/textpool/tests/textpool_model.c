#include "lib/ds/textpool/tests/textpool_model.h"

#include <stdlib.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/testfit/testfit.h"

enum { GUARD_BYTE = 0xA5, LONGEST = 90, LENGTH_FACTOR = 37, LENGTH_RANGE = 97, BYTE_FACTOR = 11 };

typedef struct change {
    uint32_t gone;
    uint64_t newest_gone;
    uint64_t oldest_kept;
} change;

static void fill_texts(model *plain) {
    for (uint32_t which = 0; which < MODEL_TEXTS; which++) {
        model_content *text = &plain->texts[which];
        text->length = which * LENGTH_FACTOR % LENGTH_RANGE;
        for (uint32_t index = 0; index < text->length; index++) text->bytes[index] = testfit_low_u8(which * BYTE_FACTOR + index);
        if (!sha256_of(text->bytes, text->length, text->digest)) abort();
    }
}

void model_begin(model *plain, uint32_t byte_count, uint32_t row_count) {
    textpool_memory memory = {plain->now.bytes, plain->now.rows, byte_count, row_count, LONGEST};
    memset(plain, 0, sizeof *plain);
    memset(plain->now.bytes, GUARD_BYTE, sizeof plain->now.bytes);
    memset(plain->now.rows, GUARD_BYTE, sizeof plain->now.rows);
    fill_texts(plain);
    textpool_init(&plain->now.pool, &memory);
    plain->before = plain->now;
}

static uint32_t bytes_of(const model *plain, bool only_used) {
    uint32_t bytes = 0;
    for (uint32_t which = 0; which < MODEL_TEXTS; which++) {
        const model_content *text = &plain->texts[which];
        if (only_used ? text->uses != 0 : text->stored) bytes += text->length;
    }
    return bytes;
}

static uint32_t rows_of(const model *plain, bool only_used) {
    uint32_t rows = 0;
    for (uint32_t which = 0; which < MODEL_TEXTS; which++) {
        const model_content *text = &plain->texts[which];
        if (only_used ? text->uses != 0 : text->stored) rows++;
    }
    return rows;
}

static textpool_rc answer_for(const model *plain, const model_content *text) {
    const textpool_memory *memory = &plain->now.pool.memory;
    if (text->length > LONGEST) return TEXTPOOL_TOO_LONG;
    if (text->stored) return TEXTPOOL_SHARED;
    if (text->length > memory->byte_count - bytes_of(plain, true)) return TEXTPOOL_FULL;
    return rows_of(plain, true) == memory->row_count ? TEXTPOOL_FULL : TEXTPOOL_STORED;
}

static bool guards_hold(const model *plain) {
    const textpool_memory *memory = &plain->now.pool.memory;
    size_t bytes = sizeof plain->now.bytes - memory->byte_count;
    size_t rows = sizeof plain->now.rows - memory->row_count * sizeof(textpool_row);
    return memcmp(plain->now.bytes + memory->byte_count, plain->before.bytes + memory->byte_count, bytes) == 0 &&
           memcmp(plain->now.rows + memory->row_count, plain->before.rows + memory->row_count, rows) == 0;
}

static bool nothing_changed(const model *plain) {
    ctest_raw(&plain->now, sizeof plain->now);
    ctest_raw(&plain->before, sizeof plain->before);
    return memcmp(&plain->now, &plain->before, sizeof plain->now) == 0;
}

static bool holds_text(const model *plain, const model_content *text, bool *found) {
    textpool_text view = {0};
    *found = textpool_get(&plain->now.pool, text->digest, &view);
    if (!*found) return text->uses == 0;
    return text->stored && view.count == text->length && memcmp(view.bytes, text->bytes, view.count) == 0;
}

static bool look_at_all(model *plain, change *seen) {
    *seen = (change){.oldest_kept = UINT64_MAX};
    for (uint32_t which = 0; which < MODEL_TEXTS; which++) {
        model_content *text = &plain->texts[which];
        bool found;
        if (!holds_text(plain, text, &found)) return false;
        if (text->stored && !found) {
            seen->gone++;
            if (text->dropped > seen->newest_gone) seen->newest_gone = text->dropped;
        }
        if (found && text->uses == 0 && text->dropped < seen->oldest_kept) seen->oldest_kept = text->dropped;
        text->stored = found;
    }
    return seen->gone == 0 || seen->newest_gone < seen->oldest_kept;
}

static bool after_store(model *plain, model_content *text) {
    const textpool_memory *memory = &plain->now.pool.memory;
    bool had_room = text->length <= memory->byte_count - plain->end;
    uint32_t may_go = rows_of(plain, false) == memory->row_count ? 1 : 0;
    change seen;
    text->stored = true;
    text->uses = 1;
    if (!look_at_all(plain, &seen)) return false;
    plain->gone += seen.gone;
    plain->moves += had_room ? 0u : 1u;
    plain->end = had_room ? plain->end + text->length : bytes_of(plain, false);
    return !had_room || seen.gone == may_go;
}

static bool put(model *plain, model_content *text) {
    textpool_rc wanted = answer_for(plain, text);
    textpool_rc answer = textpool_put(&plain->now.pool, text->digest, (textpool_text){text->bytes, text->length});
    if (answer != wanted) return false;
    if (answer == TEXTPOOL_STORED) return after_store(plain, text);
    if (answer == TEXTPOOL_SHARED) {
        text->uses++;
        return true;
    }
    plain->fulls += answer == TEXTPOOL_FULL ? 1u : 0u;
    return nothing_changed(plain);
}

static bool put_wrong(model *plain, const model_content *text, uint32_t which) {
    const uint8_t *digest = plain->texts[(which + 1u) % MODEL_TEXTS].digest;
    textpool_rc wanted = text->length > LONGEST ? TEXTPOOL_TOO_LONG : TEXTPOOL_WRONG_DIGEST;
    textpool_rc answer = textpool_put(&plain->now.pool, digest, (textpool_text){text->bytes, text->length});
    return answer == wanted && nothing_changed(plain);
}

static bool use(model *plain, model_content *text) {
    bool wanted = text->stored;
    if (wanted) text->uses++;
    return textpool_use(&plain->now.pool, text->digest) == wanted;
}

static bool drop(model *plain, model_content *text) {
    bool wanted = text->uses != 0;
    if (wanted) text->uses--;
    if (wanted && text->uses == 0) text->dropped = plain->clock;
    return textpool_drop(&plain->now.pool, text->digest) == wanted;
}

static bool act(model *plain, model_action action, uint32_t which) {
    model_content *text = &plain->texts[which];
    if (action == MODEL_PUT) return put(plain, text);
    if (action == MODEL_USE) return use(plain, text);
    if (action == MODEL_DROP) return drop(plain, text);
    return put_wrong(plain, text, which);
}

bool model_step(model *plain, model_action action, uint32_t which) {
    change seen;
    plain->clock++;
    plain->before = plain->now;
    if (!act(plain, action, which % MODEL_TEXTS) || !guards_hold(plain)) return false;
    return look_at_all(plain, &seen) && seen.gone == 0;
}
