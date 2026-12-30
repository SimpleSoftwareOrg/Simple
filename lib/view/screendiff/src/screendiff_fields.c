#include "lib/view/screendiff/src/screendiff_internal.h"

static const char fields_for_claude[] = "family pages needs_place weight";

void diff_tell(diff_work *work, const diff_row *row, const diff_pair *pair) {
    const char *form = row->both;
    if (diff_same(work, pair)) return;
    if (form == NULL) form = diff_empty(pair->after) ? row->gone : row->set;
    if (diff_empty(pair->before) && row->set != NULL) form = row->set;
    if (diff_empty(pair->after) && row->gone != NULL) form = row->gone;
    diff_said said = diff_middle(diff_value(work, pair->after), diff_value(work, pair->before), false);
    said.key = core_str_from_cstr(row->key);
    if (row->both != NULL && core_str_eq(said.now, said.was)) form = "Something inside it changed: ~k.";
    diff_say(work, form, &said);
}

static bool fields_know(const diff_rows *rows, core_str_t key) {
    for (uint32_t index = 0; index < rows->count; index++) {
        if (core_str_eq(core_str_from_cstr(rows->rows[index].key), key)) return true;
    }
    return diff_listed(rows->told, key);
}

static void fields_say(diff_work *work, const char *form, core_str_t key, bool one_sided) {
    bool for_claude = diff_listed(fields_for_claude, key);
    if (for_claude && one_sided) return;
    diff_say(work, for_claude ? "What only Claude reads about it changed: ~k." : form, &(diff_said){.key = key});
}

static void fields_other(diff_work *work, const diff_rows *rows, const diff_pair *pair, bool gone) {
    const json_value_t *from = gone ? pair->before : pair->after;
    for (size_t index = 0; index < json_len(from); index++) {
        core_str_t key = json_key_at(from, index);
        const diff_pair one = {.before = json_obj_get(pair->before, key), .after = json_obj_get(pair->after, key)};
        if (fields_know(rows, key) || (gone && one.after != NULL) || diff_same(work, &one)) continue;
        fields_say(work, rows->other, key, one.after == NULL || one.before == NULL);
    }
}

void diff_fields(diff_work *work, const diff_rows *rows, const diff_pair *pair) {
    for (uint32_t index = 0; index < rows->count; index++) {
        const diff_pair one = diff_member(pair, rows->rows[index].key);
        diff_tell(work, &rows->rows[index], &one);
    }
    fields_other(work, rows, pair, false);
    fields_other(work, rows, pair, true);
}

void diff_people(diff_work *work, const char *form, const diff_pair *pair) {
    const diff_pair need = diff_member(pair, "need");
    const diff_pair any = diff_member(pair, "any");
    if (diff_same(work, &need) && diff_same(work, &any)) return;
    diff_say(work, form, &(diff_said){.now = diff_who(work, pair->after), .was = diff_who(work, pair->before)});
}

void diff_order(diff_work *work, const char *form, const char *key, const diff_pair *lists) {
    bool moved = false;
    if (json_len(lists->before) != json_len(lists->after)) return;
    for (size_t index = 0; index < json_len(lists->after); index++) {
        core_str_t name = diff_text(json_at(lists->after, index), key);
        if (diff_named(lists->before, key, name) == NULL) return;
        moved = moved || !core_str_eq(name, diff_text(json_at(lists->before, index), key));
    }
    if (moved) diff_say(work, form, &(diff_said){0});
}
