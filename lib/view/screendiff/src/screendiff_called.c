#include "lib/view/screendiff/src/screendiff_internal.h"

bool diff_is_told(const diff_work *work, const json_value_t *part) {
    for (uint32_t index = 0; index < work->told_count; index++) {
        const diff_told *told = &work->rooms->told[index];
        if (told->part == part && (told->prefix == work->prefix || told->prefix[0] == '\0')) return true;
    }
    return false;
}

bool diff_told_room(diff_work *work, const diff_pair *pair) {
    static const char *const forms[] = {"document", "narrow", "pressed"};
    size_t count = 1;
    for (uint32_t index = 0; index < sizeof forms / sizeof forms[0]; index++) {
        count += json_len(diff_get(pair->before, forms[index])) + json_len(diff_get(pair->after, forms[index]));
    }
    work->rooms->told = diff_take(work, count * sizeof(diff_told) * (sizeof forms / sizeof forms[0]), _Alignof(diff_told));
    return work->rooms->told != NULL;
}

void diff_mark_told(diff_work *work, const json_value_t *part) {
    if (part == NULL || diff_is_told(work, part)) return;
    work->rooms->told[work->told_count] = (diff_told){.part = part, .prefix = work->prefix};
    work->told_count++;
}

static bool called_moved(const diff_labels *labels) {
    return !core_str_eq(diff_text(labels->before.part, "id"), diff_text(labels->after.part, "id"));
}

static bool called_known(const diff_work *work, const diff_labels *labels) {
    return !called_moved(labels) && work->prefix[0] != '\0' && diff_is_told(work, labels->after.part);
}

static const char *called_form(const diff_labels *labels, bool still) {
    bool plain = labels->before.words.len > 0 && labels->after.words.len > 0;
    if (plain && core_str_eq(labels->before.words, labels->after.words)) return NULL;
    if (plain) return still ? "~b is called \"~n\" now. It still ~w." : "~b is called \"~n\" now.";
    if (!called_moved(labels)) return NULL;
    return still ? "~b carries other words now. It still ~w." : "~b carries other words now.";
}

void diff_called(diff_work *work, const diff_labels *labels, const diff_pair *part) {
    const diff_pair action = diff_member(part, "action");
    bool still = diff_same(work, &action);
    const char *form = called_form(labels, still);
    core_str_t about = work->about;
    if (form == NULL || called_known(work, labels)) return;
    if (labels->before.words.len > 0) work->about = labels->before.words;
    diff_say_once(work, form, &(diff_said){.now = labels->after.words, .was = still ? diff_deed_words(work, part->after) : (core_str_t){0}});
    work->about = about;
    if (labels->before.computed || labels->after.computed) return;
    diff_mark_told(work, labels->before.part);
    diff_mark_told(work, labels->after.part);
}

static void called_words(diff_work *work, const diff_deed_place *place, const diff_tree *tree) {
    for (uint32_t index = 0; index < tree->count; index++) {
        const diff_pair one = diff_part(place, tree->names[index]);
        diff_words(work, &one);
    }
}

static bool called_holds(const diff_tree *tree, core_str_t name) {
    for (uint32_t index = 0; index < tree->count; index++) {
        if (core_str_eq(tree->names[index], name)) return true;
    }
    return false;
}

static bool called_crosses(diff_work *work, const json_value_t *part, bool gone) {
    const json_value_t *text = diff_get(part, "text");
    const char *form = gone ? "The words \"~n\" no longer stand in ~b." : "The words \"~n\" stand in ~b now.";
    core_str_t words = diff_string(text);
    if (text == NULL) return true;
    if (words.len == 0) {
        form = gone ? "Words from \"~n\" no longer stand in ~b." : "Words from \"~n\" stand in ~b now.";
        words = diff_spaced(work, diff_text(text, "@path"));
    }
    if (words.len > 0) diff_say_once(work, form, &(diff_said){.now = words});
    return words.len > 0;
}

static void called_unnamed(diff_work *work, uint32_t unnamed, bool gone) {
    const char *form = gone ? "Words made from the data no longer stand in ~b." : "Words made from the data stand in ~b now.";
    core_buf_t out;
    if (unnamed == 0) return;
    if (unnamed == 1 || !diff_room(work, &out)) {
        diff_say_once(work, form, &(diff_said){0});
        return;
    }
    form = gone ? "Words made from the data no longer stand in ~b, at ~n places." : "Words made from the data stand in ~b now, at ~n places.";
    core_buf_put_u64(&out, unnamed);
    diff_say_once(work, form, &(diff_said){.now = core_buf_str(&out)});
}

static bool called_elsewhere(const diff_labels *labels, const diff_pair *one, const json_value_t *part) {
    if (part == labels->before.part || part == labels->after.part) return true;
    return (one->before == NULL || one->after == NULL) && diff_text(part, "text").len > 0;
}

static void called_crossed(diff_work *work, const diff_deed_place *place, const diff_labels *labels, bool gone) {
    const diff_tree *from = gone ? &work->rooms->before : &work->rooms->after;
    const diff_tree *other = gone ? &work->rooms->after : &work->rooms->before;
    uint32_t unnamed = 0;
    for (uint32_t index = 0; index < from->count; index++) {
        const diff_pair one = diff_part(place, from->names[index]);
        const json_value_t *part = gone ? one.before : one.after;
        if (called_holds(other, from->names[index]) || called_elsewhere(labels, &one, part)) continue;
        if (!called_crosses(work, part, gone)) unnamed++;
    }
    called_unnamed(work, unnamed, gone);
}

void diff_called_inside(diff_work *work, const diff_deed_place *place, const diff_labels *labels) {
    called_crossed(work, place, labels, false);
    called_crossed(work, place, labels, true);
    called_words(work, place, &work->rooms->after);
    called_words(work, place, &work->rooms->before);
}
