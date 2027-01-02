#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "lib/base/core/narrow.h"

static bool merge_put(core_buf_t *out, core_str_t key, const json_value_t *value) {
    if (core_buf_len(out) > 1) core_buf_put_char(out, ',');
    core_buf_put_char(out, '"');
    core_buf_put_str(out, key);
    core_buf_put_str(out, core_str_from_cstr("\":"));
    return json_write(out, value);
}

bool press_form_merge(const press_form_looking *looking, press_form_command *command) {
    core_buf_t out;
    const json_value_t *sets = NULL;
    core_str_t given = core_buf_str(&looking->room->sets);
    if (given.len > 0 && json_parse(&looking->room->arena, given, NULL, (json_output_t){&sets, NULL}) != JSON_OK) return false;
    core_buf_start(&out, command->args, sizeof command->args);
    core_buf_put_char(&out, '{');
    for (size_t index = 0; !looking->room->sets_replaces && index < json_len(looking->args); index++) {
        core_str_t key = json_key_at(looking->args, index);
        if (json_obj_get(sets, key) == NULL && !merge_put(&out, key, json_at(looking->args, index))) return false;
    }
    for (size_t index = 0; index < json_len(sets); index++) {
        if (!merge_put(&out, json_key_at(sets, index), json_at(sets, index))) return false;
    }
    core_buf_put_char(&out, '}');
    command->args_bytes = core_at_most_u32(core_buf_len(&out), sizeof command->args);
    return !core_buf_overflow(&out);
}
