#include <string.h>

#include "lib/base/core/hex.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/parse.h"
#include "lib/mod/landing/hands/src/hands_part.h"

enum { NIBBLE = 16, TREE_COUNT = 2 };

core_str_t hands_hex(char name[HANDS_NAME_BYTES], const uint8_t *bytes, uint32_t count) {
    uint32_t taken = count < LANDING_DIGEST_BYTES ? count : LANDING_DIGEST_BYTES;
    uint32_t used = taken * CORE_HEX_SIGNS_OF_BYTE;
    core_hex_write(name, bytes, taken);
    name[used] = '\0';
    return (core_str_t){name, used};
}

bool hands_is_set(const uint8_t digest[LANDING_DIGEST_BYTES]) {
    uint32_t together = 0;
    for (uint32_t index = 0; index < LANDING_DIGEST_BYTES; index++) together |= digest[index];
    return together != 0;
}

bool hands_id(core_str_t hex, uint8_t place[LANDING_DIGEST_BYTES]) {
    memset(place, 0, LANDING_DIGEST_BYTES);
    if (hex.len != HANDS_HEX_SHORT) return false;
    for (uint32_t index = 0; index < LANDING_ID_BYTES_LEAST; index++) {
        int high = core_parse_hex_nibble(hex.ptr[index * CORE_HEX_SIGNS_OF_BYTE]);
        int low = core_parse_hex_nibble(hex.ptr[index * CORE_HEX_SIGNS_OF_BYTE + 1]);
        if (high < 0 || low < 0) return false;
        int byte = high * NIBBLE + low;
        if (!core_narrow_u8((uint64_t)byte, &place[index])) return false;
    }
    return true;
}

static bool tree_of(core_str_t name, landask_tree *tree) {
    core_str_t kind;
    core_str_t hex;
    tree->name = name;
    if (!core_str_split_once(name, core_str_from_cstr(":"), &kind, &hex) || !core_str_eq(kind, core_str_from_cstr("git"))) return false;
    return hands_id(hex, tree->tree.bytes);
}

static bool fill_question(core_buf_t *into, const hands_build *from, hands_scratch *scratch) {
    const landquestion *asked = &scratch->asked;
    landask_tree trees[TREE_COUNT];
    landask_tools tools;
    memcpy(tools.image.bytes, asked->image_ahead.bytes, sizeof tools.image.bytes);
    memcpy(tools.engine.bytes, asked->program_ahead.bytes, sizeof tools.engine.bytes);
    if (!tree_of(asked->tree, &trees[0]) || !tree_of(asked->tree_ahead, &trees[1])) return false;
    landask_table table = {.trees = trees, .tree_count = TREE_COUNT, .tools = &tools, .tool_count = 1};
    landask_case given = {.question = asked, .project = core_str_from_cstr(from->project->build_name),
                          .wall_limit_ms = from->question->limit_ms, .memory_limit_bytes = from->project->memory_limit_bytes,
                          .modes = BUILDASK_RELEASE | BUILDASK_SANITIZER,
                          .store = from->question->fresh != 0 ? BUILDASK_STORE_NONE : BUILDASK_STORE_ANY};
    if (landask_question(into, &given, &table, &scratch->build.question) != LANDASK_FINE) return false;
    return memcmp(scratch->build.question.key.bytes, from->question->key, sizeof from->question->key) == 0;
}

bool hands_build_order(const hands_build *from, hands_scratch *scratch, core_str_t *text) {
    core_buf_t into;
    core_str_t asked = {from->question->text, from->question->text_bytes};
    memset(&scratch->build, 0, sizeof scratch->build);
    if (!core_buf_init(&into, scratch->build_text, sizeof scratch->build_text)) return false;
    if (landquestion_read(asked, &scratch->asked) != LANDQUESTION_FINE || !fill_question(&into, from, scratch)) return false;
    core_buf_truncate(&into, 0);
    scratch->build.workspace = from->question->project;
    scratch->build.edit = from->question->build;
    scratch->build.avoid = from->question->not_machines;
    if (!buildask_order_write(&into, &scratch->build)) return false;
    *text = core_buf_str(&into);
    return true;
}

bool hands_write_order(hands_scratch *scratch, core_str_t *text) {
    core_buf_t into;
    if (!core_buf_init(&into, scratch->text, sizeof scratch->text) || landorder_write(&into, &scratch->order) != LANDORDER_FINE) return false;
    *text = core_buf_str(&into);
    return true;
}
