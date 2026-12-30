#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screenframe/screenframe.h"

enum { ABLE_DEPTH = 16, ABLE_ELEMENTS = 4096 };

static bool able_listed(const json_value_t *list, const char *name) {
    core_str_t text = {0};
    if (json_type(list) != JSON_ARRAY) return false;
    for (size_t index = 0; index < json_len(list); index++) {
        if (json_get_str(json_at(list, index), &text) && core_str_eq(text, core_str_from_cstr(name))) return true;
    }
    return false;
}

static bool able_read(core_str_t capabilities, core_arena_t *arena) {
    static const json_limits_t limits = {.max_depth = ABLE_DEPTH,
                                         .max_input = SCREENFRAME_CAPABILITIES_MAX,
                                         .max_string = SCREENFRAME_CAPABILITIES_MAX,
                                         .max_elements = ABLE_ELEMENTS};
    const json_value_t *root = NULL;
    if (json_parse(arena, capabilities, &limits, (json_output_t){&root, NULL}) != JSON_OK) return false;
    const json_value_t *basic = json_obj_get(root, core_str_from_cstr("org_simplesoftware_jui_basic"));
    return able_listed(json_obj_get(basic, core_str_from_cstr("Text")), "juiVerbatim");
}

bool screenframe_draws_verbatim(core_str_t capabilities, core_arena_t *arena) {
    size_t mark = core_arena_mark(arena);
    bool able = able_read(capabilities, arena);
    return core_arena_reset_to(arena, mark) && able;
}
