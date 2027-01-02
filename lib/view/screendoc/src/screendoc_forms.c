#include "lib/view/screendoc/src/screendoc_internal.h"

enum { FORMS_VALUE_BYTES = 512 };

typedef struct forms_work {
    const screendoc *doc;
    char bytes[2][FORMS_VALUE_BYTES];
    uint32_t kept[SCREENDOC_PARTS_MAX];
    uint32_t spare[SCREENDOC_PARTS_MAX];
    uint32_t count;
} forms_work;

static bool forms_value_same(forms_work *work, const json_value_t *one, const json_value_t *other) {
    core_buf_t texts[2];
    CORE_BUF_START(&texts[0], work->bytes[0]);
    CORE_BUF_START(&texts[1], work->bytes[1]);
    if (!json_write(&texts[0], one) || !json_write(&texts[1], other)) return false;
    if (core_buf_overflow(&texts[0]) || core_buf_overflow(&texts[1])) return false;
    return core_str_eq(core_buf_str(&texts[0]), core_buf_str(&texts[1]));
}

static bool forms_pair(forms_work *work, const json_value_t *one, const json_value_t *other) {
    const screendoc *doc = work->doc;
    uint32_t kept = screendoc_part_named(doc, screendoc_text(one));
    uint32_t spare = screendoc_part_named(doc, screendoc_text(other));
    if (kept == doc->part_count || spare == doc->part_count || work->count == SCREENDOC_PARTS_MAX) return false;
    work->kept[work->count] = kept;
    work->spare[work->count] = spare;
    work->count++;
    return true;
}

static bool forms_children(forms_work *work, const json_value_t *one, const json_value_t *other) {
    if (json_type(one) != json_type(other) || json_len(one) != json_len(other)) return false;
    if (json_type(one) == JSON_OBJECT) {
        return forms_value_same(work, screendoc_get(one, "path"), screendoc_get(other, "path")) &&
               forms_pair(work, screendoc_get(one, "componentId"), screendoc_get(other, "componentId"));
    }
    for (size_t index = 0; index < json_len(one); index++) {
        if (!forms_pair(work, json_at(one, index), json_at(other, index))) return false;
    }
    return true;
}

static bool forms_setting_same(forms_work *work, core_str_t name, const json_value_t *one, const json_value_t *other) {
    if (core_str_eq(name, core_str_from_cstr("id"))) return true;
    if (other == NULL) return false;
    if (core_str_eq(name, core_str_from_cstr("children"))) return forms_children(work, one, other);
    if (core_str_eq(name, core_str_from_cstr("child"))) return forms_pair(work, one, other);
    return forms_value_same(work, one, other);
}

static bool forms_own(const json_value_t *part) {
    return screendoc_is(part, "Button") || screendoc_is(part, "Series") || screendoc_chart_is(part) || screendoc_row_input_kind(part);
}

static bool forms_part_same(forms_work *work, uint32_t place) {
    const screendoc_part *kept = &work->doc->parts[work->kept[place]];
    const screendoc_part *spare = &work->doc->parts[work->spare[place]];
    if (json_len(kept->value) != json_len(spare->value) || forms_own(kept->value) || kept->button != spare->button) return false;
    for (size_t index = 0; index < json_len(kept->value); index++) {
        core_str_t name = json_key_at(kept->value, index);
        if (!forms_setting_same(work, name, json_at(kept->value, index), json_obj_get(spare->value, name))) return false;
    }
    return true;
}

static bool forms_same(forms_work *work, uint32_t kept, uint32_t spare) {
    work->kept[0] = kept;
    work->spare[0] = spare;
    work->count = 1;
    for (uint32_t place = 0; place < work->count; place++) {
        if (!forms_part_same(work, place)) return false;
    }
    return true;
}

static uint32_t forms_row(const screendoc *doc, uint32_t place) {
    const json_value_t *children = screendoc_get(doc->parts[doc->order[place]].value, "children");
    if (json_type(children) != JSON_OBJECT) return doc->part_count;
    return screendoc_part_named(doc, screendoc_text(screendoc_get(children, "componentId")));
}

static bool forms_take(screendoc *doc, const forms_work *work) {
    doc->parts[work->spare[0]].form = work->kept[0];
    for (uint32_t index = 0; index < work->count; index++) doc->parts[work->spare[index]].spare = true;
    return true;
}

static void forms_share(screendoc *doc, forms_work *work, uint32_t place) {
    uint32_t row = forms_row(doc, place);
    bool taken = row == doc->part_count || doc->parts[row].spare;
    for (uint32_t before = 0; before < place && !taken; before++) {
        uint32_t earlier = forms_row(doc, before);
        taken = earlier < doc->part_count && !doc->parts[earlier].spare && forms_same(work, earlier, row) && forms_take(doc, work);
    }
}

bool screendoc_forms(screendoc *doc, core_arena_t *arena) {
    size_t mark = core_arena_mark(arena);
    forms_work *work = core_arena_alloc(arena, sizeof *work, _Alignof(forms_work));
    for (uint32_t index = 0; index < doc->part_count; index++) doc->parts[index].form = index;
    if (work == NULL) return true;
    work->doc = doc;
    for (uint32_t place = 0; place < doc->part_count; place++) forms_share(doc, work, place);
    return core_arena_reset_to(arena, mark);
}

core_str_t screendoc_form_named(const screendoc *doc, core_str_t name) {
    uint32_t index = screendoc_part_named(doc, name);
    return index < doc->part_count ? doc->parts[doc->parts[index].form].name : name;
}
