#include "lib/view/screendiff/src/screendiff_internal.h"

bool diff_is_told(const diff_work *work, const json_value_t *part) {
    for (uint32_t index = 0; index < work->told_count; index++) {
        const diff_told *told = &work->rooms->told[index];
        if (told->part == part && (told->prefix == work->prefix || told->prefix[0] == '\0')) return true;
    }
    return false;
}

void diff_mark_told(diff_work *work, const json_value_t *part) {
    if (part == NULL || work->told_count == DIFF_TOLD) return;
    work->rooms->told[work->told_count] = (diff_told){.part = part, .prefix = work->prefix};
    work->told_count++;
}

static bool called_moved(const diff_labels *labels) {
    return !core_str_eq(diff_text(labels->before.part, "id"), diff_text(labels->after.part, "id"));
}

static bool called_known(const diff_work *work, const diff_deed_place *place, const diff_labels *labels) {
    if (called_moved(labels)) return place->borrowed;
    return work->prefix[0] != '\0' && diff_is_told(work, labels->after.part);
}

static const char *called_form(const diff_labels *labels, bool still) {
    bool plain = labels->before.words.len > 0 && labels->after.words.len > 0;
    if (plain && core_str_eq(labels->before.words, labels->after.words)) return NULL;
    if (plain) return still ? "The button \"~a\" is called \"~n\" now. It still ~w." : "The button \"~a\" is called \"~n\" now.";
    if (!called_moved(labels)) return NULL;
    return still ? "The button \"~a\" carries other words now. It still ~w." : "The button \"~a\" carries other words now.";
}

void diff_called(diff_work *work, const diff_deed_place *place, const diff_labels *labels, const diff_pair *part) {
    const diff_pair action = diff_member(part, "action");
    bool still = diff_same(work, &action);
    const char *form = called_form(labels, still);
    core_str_t about = work->about;
    if (form == NULL || called_known(work, place, labels)) return;
    if (labels->before.words.len > 0) work->about = labels->before.words;
    diff_say(work, form, &(diff_said){.now = labels->after.words, .was = still ? diff_deed_words(work, part->after) : (core_str_t){0}});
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

void diff_called_inside(diff_work *work, const diff_deed_place *place) {
    called_words(work, place, &work->rooms->after);
    called_words(work, place, &work->rooms->before);
}
