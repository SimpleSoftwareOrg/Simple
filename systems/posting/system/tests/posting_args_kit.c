#include <stddef.h>
#include <stdio.h>

#include "lib/base/core/arena.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/posting/system/posting_system.h"
#include "systems/posting/system/tests/posting_args_kit.h"

enum { ARGS_KIT_ARENA = 262144 };

static _Alignas(16) unsigned char args_kit_room[ARGS_KIT_ARENA];

static const declare_table *args_kit_table(uint16_t slot) {
    if (slot == POSTING_EDITORIAL_SLOT) return &posting_editorial_tools_table;
    if (slot == POSTING_CHANNELS_SLOT) return &posting_channels_tools_table;
    return slot == POSTING_ASSIST_SLOT ? &posting_assist_tools_table : NULL;
}

const char *posting_args_kit_schema(uint16_t slot, uint16_t tool) {
    const declare_table *table = args_kit_table(slot);
    return table == NULL || tool >= table->tool_count ? NULL : table->tools[tool].schema;
}

static const json_value_t *args_kit_parse(core_arena_t *arena, const char *text) {
    const json_value_t *root = NULL;
    size_t offset = 0;
    return json_parse(arena, core_str_from_cstr(text), NULL, (json_output_t){&root, &offset}) == JSON_OK ? root : NULL;
}

static bool args_kit_all_named(const json_value_t *given, const json_value_t *named) {
    for (size_t index = 0; index < json_len(given); index++) {
        core_str_t key = json_key_at(given, index);
        if (json_obj_get(named, key) != NULL) continue;
        (void)fputs("the served schema does not name the argument ", stderr);
        (void)fwrite(key.ptr, 1, key.len, stderr);
        (void)fputs("\n", stderr);
        return false;
    }
    return true;
}

bool posting_args_kit_served(uint16_t slot, uint16_t tool, const char *args) {
    const char *schema = posting_args_kit_schema(slot, tool);
    const json_value_t *given;
    const json_value_t *named;
    core_arena_t arena;
    if (schema == NULL || !core_arena_init(&arena, args_kit_room, sizeof args_kit_room)) return false;
    given = args_kit_parse(&arena, args);
    named = json_obj_get(args_kit_parse(&arena, schema), core_str_from_cstr("properties"));
    return json_type(given) == JSON_OBJECT && json_type(named) == JSON_OBJECT && args_kit_all_named(given, named);
}

void posting_args_kit_hex(const uint8_t *bytes, size_t len, char *out) {
    static const char digits[16] = "0123456789abcdef";
    for (size_t index = 0; index < len; index++) {
        out[index * 2u] = digits[(bytes[index] >> 4) & 0x0Fu];
        out[index * 2u + 1u] = digits[bytes[index] & 0x0Fu];
    }
    out[len * 2u] = '\0';
}
