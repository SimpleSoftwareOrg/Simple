#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/landask/tests/landask_kit.h"
#include "lib/fmt/sha256/sha256.h"

enum { HEADER_BYTES = 8, CHANGE_FIELDS = 7, TREE_CHOICES = 3, COUNT_CHOICES = 4, USE_CHOICES = 3 };

static landask_kit g_kit;
static landquestion g_parsed;
static landask_tree g_parsed_trees[2];
static landask_tools g_parsed_tools[1];
static char g_mutated[LANDQUESTION_TEXT_BYTES];
static uint8_t g_one_digest[BUILDASK_DIGEST_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

typedef struct fuzz_cursor {
    const uint8_t *data;
    size_t size;
    size_t offset;
} fuzz_cursor;

static void take_digest(fuzz_cursor *cursor, uint8_t out[BUILDASK_DIGEST_BYTES], uint8_t fallback) {
    if (cursor->offset + BUILDASK_DIGEST_BYTES <= cursor->size && (cursor->data[cursor->offset] & 1u) != 0) {
        memcpy(out, cursor->data + cursor->offset, BUILDASK_DIGEST_BYTES);
        cursor->offset += BUILDASK_DIGEST_BYTES;
        return;
    }
    memset(out, 0, BUILDASK_DIGEST_BYTES);
    out[0] = fallback;
    if (cursor->offset < cursor->size) {
        cursor->offset++;
    }
}

static void flip_found(landask_found *found, uint32_t choice) {
    static const landask_field fields[CHANGE_FIELDS] = {
        LANDASK_TARGET_COUNT, LANDASK_TARGETS, LANDASK_CHECKS, LANDASK_GONE_COUNT, LANDASK_GONE, LANDASK_RULES, LANDASK_JUDGE,
    };
    landask_field field = fields[choice % CHANGE_FIELDS];
    if (field == LANDASK_TARGET_COUNT) {
        found->target_count++;
    } else if (field == LANDASK_TARGETS) {
        found->targets.bytes[0] ^= 1u;
    } else if (field == LANDASK_CHECKS) {
        found->required_checks++;
    } else if (field == LANDASK_GONE_COUNT) {
        found->gone_count++;
    } else if (field == LANDASK_GONE) {
        found->gone.bytes[0] ^= 1u;
    } else if (field == LANDASK_RULES) {
        found->rules.bytes[0] ^= 1u;
    } else {
        found->judge.bytes[0] ^= 1u;
    }
}

static landask_field expected_found_field(uint32_t choice) {
    static const landask_field fields[CHANGE_FIELDS] = {
        LANDASK_TARGET_COUNT, LANDASK_TARGETS, LANDASK_CHECKS, LANDASK_GONE_COUNT, LANDASK_GONE, LANDASK_RULES, LANDASK_JUDGE,
    };
    return fields[choice % CHANGE_FIELDS];
}

static void verify_roundtrip(const landask_table *table, uint8_t pick) {
    core_buf_t into;
    landask_refusal refusal;
    const landquestion *question = g_kit.given.question;
    bool wrong_one = question->use == LANDQUESTION_ONE
                  && (question->target_count != 1u || memcmp(question->targets.bytes, g_one_digest, BUILDASK_DIGEST_BYTES) != 0);
    require(core_buf_init(&into, g_kit.build_text, sizeof g_kit.build_text));
    refusal = landask_question(&into, &g_kit.given, table, &g_kit.asked);
    if (question->target_count == 0u) {
        require(refusal == LANDASK_NOTHING_REQUIRED);
        return;
    }
    if (wrong_one) {
        require(refusal == LANDASK_OTHER_TARGET);
        return;
    }
    require(refusal == LANDASK_FINE);
    require(buildask_question_read(core_buf_str(&into), &g_kit.read_back));
    require(memcmp(g_kit.read_back.key.bytes, g_kit.asked.key.bytes, BUILDASK_DIGEST_BYTES) == 0);
    require(memcmp(g_kit.read_back.asker.bytes, question->digest.bytes, BUILDASK_DIGEST_BYTES) == 0);
    landask_kit_sync_found(&g_kit);
    landask_kit_make_answer(&g_kit);
    require(landask_answer(&g_kit.given, &(const landask_reply){&g_kit.asked, &g_kit.service, &g_kit.found}, &g_kit.translated)
            == LANDASK_HOLDS);
    flip_found(&g_kit.found, pick);
    require(landask_answer(&g_kit.given, &(const landask_reply){&g_kit.asked, &g_kit.service, &g_kit.found}, &g_kit.translated)
            == expected_found_field(pick));
}

static void fuzz_generated(const uint8_t *data, size_t size) {
    core_buf_t into;
    fuzz_cursor cursor = {data, size, HEADER_BYTES};
    landask_kit_begin(&g_kit);
    g_kit.question.use = 1u + data[0] % USE_CHOICES;
    g_kit.question.tree = g_kit.trees[data[1] % TREE_CHOICES].name;
    g_kit.question.tree_ahead = g_kit.trees[data[2] % TREE_CHOICES].name;
    g_kit.question.target_count = data[3] % COUNT_CHOICES;
    g_kit.question.required_checks_ahead = data[4];
    g_kit.question.gone_count = data[5];
    if (g_kit.question.target_count == 0u) {
        g_kit.question.targets = (landquestion_digest){{0}};
    } else if ((data[6] & 1u) != 0) {
        memcpy(g_kit.question.targets.bytes, g_one_digest, BUILDASK_DIGEST_BYTES);
    } else {
        take_digest(&cursor, g_kit.question.targets.bytes, 11);
    }
    take_digest(&cursor, g_kit.question.gone.bytes, LANDASK_KIT_GONE);
    take_digest(&cursor, g_kit.question.rules_ahead.bytes, LANDASK_KIT_RULES);
    take_digest(&cursor, g_kit.question.image_ahead.bytes, LANDASK_KIT_IMAGE);
    take_digest(&cursor, g_kit.question.program_ahead.bytes, LANDASK_KIT_PROGRAM);
    take_digest(&cursor, g_kit.question.judge.bytes, LANDASK_KIT_JUDGE);
    require(core_buf_init(&into, g_kit.question_text, sizeof g_kit.question_text));
    if (landquestion_write(&into, &g_kit.question) != LANDQUESTION_FINE) {
        return;
    }
    memcpy(g_kit.tools[0].image.bytes, g_kit.question.image_ahead.bytes, BUILDASK_DIGEST_BYTES);
    memcpy(g_kit.tools[0].engine.bytes, g_kit.question.program_ahead.bytes, BUILDASK_DIGEST_BYTES);
    verify_roundtrip(&g_kit.table, data[7]);
}

static void fuzz_mutated(const uint8_t *data, size_t size) {
    size_t text_len;
    landask_table table;
    landask_kit_begin(&g_kit);
    text_len = strlen(g_kit.question_text);
    memcpy(g_mutated, g_kit.question_text, text_len);
    for (size_t index = 1; index + 1u < size; index += 2u) {
        g_mutated[data[index] % text_len] = (char)data[index + 1u];
    }
    if (landquestion_read((core_str_t){g_mutated, text_len}, &g_parsed) != LANDQUESTION_FINE) {
        return;
    }
    g_parsed_trees[0].name = g_parsed.tree;
    g_parsed_trees[1].name = g_parsed.tree_ahead;
    require(sha256_of(g_parsed.tree.ptr, g_parsed.tree.len, g_parsed_trees[0].tree.bytes));
    require(sha256_of(g_parsed.tree_ahead.ptr, g_parsed.tree_ahead.len, g_parsed_trees[1].tree.bytes));
    memcpy(g_parsed_tools[0].image.bytes, g_parsed.image_ahead.bytes, BUILDASK_DIGEST_BYTES);
    memcpy(g_parsed_tools[0].engine.bytes, g_parsed.program_ahead.bytes, BUILDASK_DIGEST_BYTES);
    g_kit.question = g_parsed;
    g_kit.given.question = &g_kit.question;
    table = (landask_table){g_parsed_trees, 2, g_parsed_tools, 1};
    verify_roundtrip(&table, data[0]);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) {
        return 0;
    }
    require(sha256_of(LANDASK_KIT_ONE, sizeof LANDASK_KIT_ONE - 1u, g_one_digest));
    fuzz_generated(data, size);
    fuzz_mutated(data, size);
    return 0;
}
