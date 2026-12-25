#include "lib/view/pageblocks/src/pageblocks_internal.h"

static bool setting_find(const pageblocks_value *values, uint32_t count, core_str_t name, core_str_t *value) {
    for (uint32_t index = 0; index < count; index++) {
        if (!core_str_eq(values[index].name, name)) continue;
        *value = values[index].value;
        return true;
    }
    return false;
}

bool pageblocks_value_of(const pageblocks *look, uint32_t block, const char *parameter, core_str_t *value) {
    const pageblocks_block *own = &look->plan.blocks[block];
    core_str_t name = core_str_from_cstr(parameter);
    const screenblock_setting *setting = pageblocks_setting_named(own->bound->part, name);
    if (setting == NULL) return setting_find(look->plan.values, look->plan.value_count, name, value);
    bool found = setting_find(own->values, own->value_count, name, value) || setting_find(look->plan.values, look->plan.value_count, name, value);
    if (!found || !pageblocks_setting_takes(setting, *value)) *value = core_str_from_cstr(setting->first);
    return true;
}
