#include "lib/base/core/parse.h"
#include "lib/view/pageblocks/src/pageblocks_internal.h"

enum { SETTING_SENTENCE = 64 };

static bool setting_same(const char *one, core_str_t other) {
    return core_str_eq(core_str_from_cstr(one), other);
}

static const screenblock_setting *setting_named(const pageblocks_part *part, core_str_t name) {
    for (uint32_t index = 0; index < part->setting_count; index++) {
        if (setting_same(part->settings[index].key, name)) return &part->settings[index];
    }
    return NULL;
}

static bool setting_takes(const screenblock_setting *setting, core_str_t value) {
    char words[SETTING_SENTENCE];
    core_buf_t sentence;
    return core_buf_init(&sentence, words, sizeof words) && screenblock_setting_takes(setting, value, &sentence);
}

bool pageblocks_settings_sound(const pageblocks_part *part) {
    if (part->setting_count > PAGEBLOCKS_SETTINGS || (part->settings == NULL && part->setting_count > 0)) return false;
    for (uint32_t index = 0; index < part->setting_count; index++) {
        const screenblock_setting *setting = &part->settings[index];
        if (setting->key == NULL || !setting_takes(setting, core_str_from_cstr(setting->first))) return false;
        if (setting_named(part, core_str_from_cstr(setting->key)) != setting) return false;
    }
    return true;
}

static bool setting_counts(const screenblock_setting *setting) {
    if (setting->kind != SCREENBLOCK_CHOICE || core_str_from_cstr(setting->counting_word).len == 0) return false;
    for (uint32_t index = 0; index < setting->choice_count; index++) {
        uint64_t number = 0;
        if (!core_parse_u64(core_str_from_cstr(setting->choices[index]), &number)) return false;
    }
    return true;
}

static uint8_t setting_kind(const screenblock_setting *setting) {
    if (setting->kind == SCREENBLOCK_NUMBER || setting_counts(setting)) return SCREENDOC_ARGUMENT_NUMBER;
    return setting->kind == SCREENBLOCK_CHOICE ? SCREENDOC_ARGUMENT_CHOICE : SCREENDOC_ARGUMENT_PICK;
}

bool pageblocks_documents(screendoc_rules *all, const pageblocks_part *part, const screendoc_rules *page, core_arena_t *arena) {
    size_t room = (size_t)part->setting_count + page->parameter_count;
    *all = *page;
    if (part->setting_count == 0) return true;
    screendoc_parameter *parameters = core_arena_alloc(arena, room * sizeof *parameters, _Alignof(screendoc_parameter));
    if (parameters == NULL) return false;
    for (uint32_t index = 0; index < part->setting_count; index++) {
        parameters[index] = (screendoc_parameter){.name = part->settings[index].key, .kind = setting_kind(&part->settings[index])};
    }
    all->parameters = parameters;
    all->parameter_count = part->setting_count;
    for (uint32_t index = 0; index < page->parameter_count; index++) {
        if (setting_named(part, core_str_from_cstr(page->parameters[index].name)) != NULL) continue;
        parameters[all->parameter_count] = page->parameters[index];
        all->parameter_count++;
    }
    return all->parameter_count <= SCREENDOC_PARAMETERS_MAX;
}

static bool setting_within(const face_argument *argument, uint64_t least, uint64_t most) {
    int64_t low = argument->least;
    int64_t high = argument->most;
    return most <= INT32_MAX && (int64_t)least >= low && (int64_t)most <= high;
}

static bool setting_offered(const face_argument *argument, const char *choice) {
    for (uint32_t index = 0; index < argument->choice_count; index++) {
        if (setting_same(argument->choices[index], core_str_from_cstr(choice))) return true;
    }
    return false;
}

bool pageblocks_setting_fits(const pageblocks_part *part, const char *parameter, const face_argument *argument) {
    const screenblock_setting *setting = setting_named(part, core_str_from_cstr(parameter));
    if (setting == NULL) return true;
    if (setting->kind == SCREENBLOCK_NUMBER) {
        return setting_within(argument, setting->least, setting->most);
    }
    bool counts = setting_counts(setting);
    for (uint32_t index = 0; setting->kind == SCREENBLOCK_CHOICE && index < setting->choice_count; index++) {
        uint64_t number = 0;
        if (!counts && !setting_offered(argument, setting->choices[index])) return false;
        if (counts && core_parse_u64(core_str_from_cstr(setting->choices[index]), &number) && !setting_within(argument, number, number)) return false;
    }
    return true;
}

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
    const screenblock_setting *setting = setting_named(own->bound->part, name);
    if (setting == NULL) return setting_find(look->plan.values, look->plan.value_count, name, value);
    bool found = setting_find(own->values, own->value_count, name, value) || setting_find(look->plan.values, look->plan.value_count, name, value);
    if (!found || !setting_takes(setting, *value)) *value = core_str_from_cstr(setting->first);
    return true;
}
