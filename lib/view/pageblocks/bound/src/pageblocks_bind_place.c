#include "lib/view/pageblocks/bound/src/pageblocks_bound_internal.h"

const char pageblocks_form_place_why[] =
    "a form that is sent with a value of its page needs a read that is asked with the night, the month or the thing of the address.";

static uint8_t place_kind_bit(uint8_t kind) {
    if (kind == SCREENDOC_ARGUMENT_NIGHT) return PAGEBLOCKS_PLACE_NIGHT;
    if (kind == SCREENDOC_ARGUMENT_MONTH) return PAGEBLOCKS_PLACE_MONTH;
    return kind == SCREENDOC_ARGUMENT_PICK ? PAGEBLOCKS_PLACE_THING : 0u;
}

static uint8_t place_source_mask(const pageblocks_bound *bound, uint32_t place) {
    uint8_t mask = 0u;
    if (place >= bound->part->drawn->source_count) return 0u;
    const pageblocks_bound_source *source = &bound->sources[place];
    for (uint32_t index = 0; index < source->given_count; index++) {
        const pageblocks_given *given = &source->given[index];
        if (given->parameter == NULL) continue;
        if (pageblocks_setting_named(bound->part, core_str_from_cstr(given->parameter)) != NULL) continue;
        mask |= place_kind_bit(given->kind);
    }
    return mask;
}

static bool place_mark_source(pageblocks_bound *bound, uint32_t place) {
    uint8_t mask = place_source_mask(bound, place);
    if (mask == 0u) return false;
    bound->sources[place].form_places |= mask;
    return true;
}

static bool place_require_source(pageblocks_bound *bound, uint32_t place) {
    if (!pageblocks_joined(bound)) return place_mark_source(bound, place);
    for (uint32_t index = 0; index < bound->part->drawn->source_count; index++) {
        if (!place_mark_source(bound, index)) return false;
    }
    return true;
}

static bool place_context_flags(const json_value_t *context, bool *has_form, bool *has_page) {
    core_str_t path = {0};
    *has_form = false;
    *has_page = false;
    for (size_t index = 0; index < json_len(context); index++) {
        if (!json_get_str(json_obj_get(json_at(context, index), core_str_from_cstr("@path")), &path)) continue;
        if (core_str_starts_with(path, core_str_from_cstr("/form/"))) *has_form = true;
        else *has_page = true;
    }
    return *has_form && *has_page;
}

static uint32_t place_source_named(const screendoc *doc, core_str_t name) {
    uint32_t place = 0u;
    while (place < doc->source_count && !core_str_eq(doc->sources[place].name, name)) place++;
    return place;
}

static bool place_is_other_source(core_str_t path) {
    if (path.len == 0u || path.ptr[0] != '/') return false;
    return !core_str_starts_with(path, core_str_from_cstr("/form/")) && !core_str_starts_with(path, core_str_from_cstr("/page/"));
}

static bool place_check_paths(pageblocks_bound *bound, const screendoc *doc, const json_value_t *context, uint32_t *checked) {
    core_str_t path = {0};
    core_str_t name = {0};
    core_str_t rest = {0};
    for (size_t index = 0; index < json_len(context); index++) {
        if (!json_get_str(json_obj_get(json_at(context, index), core_str_from_cstr("@path")), &path)) continue;
        if (!place_is_other_source(path)) continue;
        core_str_halve((core_str_t){.ptr = path.ptr + 1u, .len = path.len - 1u}, core_str_from_cstr("/"), &name, &rest);
        uint32_t place = place_source_named(doc, name);
        if (place >= doc->source_count || !place_require_source(bound, place)) return false;
        (*checked)++;
    }
    return true;
}

bool pageblocks_button_place_ok(pageblocks_bound *bound, const screendoc *doc, const screendoc_part *button) {
    const json_value_t *event = json_obj_get(json_obj_get(button->value, core_str_from_cstr("action")), core_str_from_cstr("event"));
    const json_value_t *context = json_obj_get(event, core_str_from_cstr("context"));
    bool has_form = false;
    bool has_page = false;
    uint32_t checked = 0u;
    if (json_type(context) != JSON_OBJECT || !place_context_flags(context, &has_form, &has_page)) return true;
    if (button->scope != SCREENDOC_TOP) {
        if (!place_require_source(bound, button->source)) return false;
        checked++;
    }
    return place_check_paths(bound, doc, context, &checked) && checked > 0u;
}

bool pageblocks_bound_fits_place(const pageblocks_bound *bound, uint8_t places) {
    if (bound == NULL || bound->part == NULL || bound->part->drawn == NULL) return false;
    for (uint32_t place = 0; place < bound->part->drawn->source_count; place++) {
        uint8_t needed = bound->sources[place].form_places;
        if (needed != 0u && (needed & places) == 0u) return false;
    }
    return true;
}
