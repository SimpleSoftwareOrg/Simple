#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/parse.h"
#include "lib/ds/landproof/landproof.h"
#include "lib/ds/landproof/src/landproof_internal.h"

_Static_assert((int)LANDQUESTION_DIGEST_BYTES == (int)BUILDASK_DIGEST_BYTES, "both forms have the same digests");

enum { GIT_ID_BYTES = 20, NIBBLE = 16 };

static const uint32_t kinds[] = {
    [LANDQUESTION_LATEST] = BUILDASK_PARENTS,
    [LANDQUESTION_GOOD] = BUILDASK_WHOLE,
    [LANDQUESTION_ONE] = BUILDASK_PARENTS,
};

static uint32_t kind_of(uint32_t use) {
    return use < sizeof kinds / sizeof kinds[0] ? kinds[use] : 0;
}

static void copy(buildask_digest *into, const landquestion_digest *from) {
    memcpy(into->bytes, from->bytes, sizeof into->bytes);
}

bool landproof_digest_same(const uint8_t *left, const uint8_t *right) {
    return memcmp(left, right, BUILDASK_DIGEST_BYTES) == 0;
}

static bool id_of_tree(core_str_t name, buildask_digest *into) {
    core_str_t kind;
    core_str_t hex;
    memset(into, 0, sizeof *into);
    if (!core_str_split_once(name, core_str_from_cstr(":"), &kind, &hex) || !core_str_eq(kind, core_str_from_cstr("git"))) return false;
    if (hex.len != GIT_ID_BYTES * CORE_HEX_SIGNS_OF_BYTE) return false;
    for (size_t index = 0; index < hex.len; index++) {
        int nibble = core_parse_hex_nibble(hex.ptr[index]);
        if (nibble < 0) return false;
        uint32_t byte = into->bytes[index / CORE_HEX_SIGNS_OF_BYTE] * (uint32_t)NIBBLE + (nibble & INT32_MAX);
        if (byte > UINT8_MAX) return false;
        into->bytes[index / CORE_HEX_SIGNS_OF_BYTE] = byte & UINT8_MAX;
    }
    return true;
}

static bool is_tree(const buildask_digest *digest, core_str_t name) {
    buildask_digest wanted;
    return id_of_tree(name, &wanted) && landproof_digest_same(digest->bytes, wanted.bytes);
}

bool landproof_order(core_buf_t *into, buildask_order *order, const landquestion *question) {
    buildask_question *build = &order->question;
    if (!id_of_tree(question->tree, &build->tree) || !id_of_tree(question->tree_ahead, &build->against)) return false;
    copy(&build->required, &question->targets);
    copy(&build->policy, &question->rules_ahead);
    copy(&build->image, &question->image_ahead);
    copy(&build->engine, &question->program_ahead);
    copy(&build->asker, &question->digest);
    build->targets = (core_str_t){"", 0};
    build->part = 1;
    build->parts = 1;
    build->kind = kind_of(question->use);
    build->use = BUILDASK_LAND;
    build->modes = LANDPROOF_MODES;
    return buildask_order_write(into, order);
}

static bool same_shape(const buildask_question *build, uint32_t use) {
    return build->use == BUILDASK_LAND && build->kind == kind_of(use) && build->modes == LANDPROOF_MODES && build->parts == 1
        && build->targets.len == 0;
}

static bool same_tools(const buildask_question *build, const landquestion *question) {
    return landproof_digest_same(build->policy.bytes, question->rules_ahead.bytes)
        && landproof_digest_same(build->image.bytes, question->image_ahead.bytes)
        && landproof_digest_same(build->engine.bytes, question->program_ahead.bytes);
}

bool landproof_same(const buildask_order *order, const landquestion *question) {
    const buildask_question *build = &order->question;
    return landproof_digest_same(build->asker.bytes, question->digest.bytes)
        && landproof_digest_same(build->required.bytes, question->targets.bytes) && is_tree(&build->tree, question->tree)
        && is_tree(&build->against, question->tree_ahead) && same_tools(build, question) && same_shape(build, question->use);
}
