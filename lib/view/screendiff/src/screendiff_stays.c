#include "lib/view/screendiff/src/screendiff_internal.h"

typedef struct stays_same {
    bool deed;
    bool words;
    bool shown;
    bool checks;
    bool inside;
} stays_same;

typedef struct stays_form {
    const char *plain;
    const char *worded;
} stays_form;

static const stays_form stays_shown[DIFF_SHOWN_KINDS] = {
    [DIFF_ALWAYS] = {"~p stays as it was, without a condition.", "~p stays as it was, without a condition."},
    [DIFF_NEVER] = {"~p stays as it was: it is never shown.", "~p stays as it was: it is never shown."},
    [DIFF_UNDER] = {"The condition of ~p stays as it was.", "The condition of ~p stays as it was: it is shown only when ~n."}};
static const stays_form stays_checks[DIFF_SHOWN_KINDS] = {
    [DIFF_ALWAYS] = {"~b stays as it was: it can always be pressed.", "~b stays as it was: it can always be pressed."},
    [DIFF_NEVER] = {"~b stays as it was: it can never be pressed.", "~b stays as it was: it can never be pressed."},
    [DIFF_UNDER] = {"The condition of ~b stays as it was.", "The condition of ~b stays as it was: it can be pressed only when ~n."}};

static const json_value_t *stays_text(const diff_tree *tree, uint32_t *next) {
    const json_value_t *text = NULL;
    while (text == NULL && *next < tree->count) {
        text = diff_get(diff_tree_part(tree, *next), "text");
        (*next)++;
    }
    return text;
}

static bool stays_words(diff_work *work, const diff_labels *labels) {
    diff_pair text = {.before = labels->before.part, .after = labels->after.part};
    uint32_t before = 0;
    uint32_t after = 0;
    bool same = core_str_eq(labels->before.words, labels->after.words);
    while (same && (text.before != NULL || text.after != NULL)) {
        text = (diff_pair){.before = stays_text(&work->rooms->before, &before), .after = stays_text(&work->rooms->after, &after)};
        same = diff_same(work, &text);
    }
    return same;
}

static bool stays_member(diff_work *work, const diff_pair *part, const char *key) {
    const diff_pair one = diff_member(part, key);
    return diff_same(work, &one);
}

static stays_same stays_of(diff_work *work, const diff_labels *labels, const diff_pair *part) {
    return (stays_same){.deed = stays_member(work, part, "action"), .words = stays_words(work, labels), .shown = stays_member(work, part, "juiShown"),
                        .checks = stays_member(work, part, "@checks"), .inside = !diff_others(work)};
}

static stays_same stays_document(diff_work *work, const diff_deed_place *place, const diff_pair *part) {
    const diff_deed_place document = {.list = place->base};
    const diff_labels labels = diff_labels_read(work, &document, part);
    return stays_of(work, &labels, part);
}

static void stays_condition(diff_work *work, const stays_form *forms, const json_value_t *condition) {
    const diff_said said = {.now = diff_when(work, condition)};
    const stays_form *form = &forms[diff_shown_of(condition)];
    diff_say(work, said.now.len > 0 ? form->worded : form->plain, &said);
}

static void stays_deed(diff_work *work, const stays_same *document, const stays_same *form, const json_value_t *part) {
    if (diff_get(part, "action") == NULL || !form->deed) return;
    if (document->deed && (document->words || !form->words)) return;
    diff_say(work, form->words ? "~b stays as it was (it ~w)." : "~b still ~w.", &(diff_said){.was = diff_deed_words(work, part)});
}

static bool stays_all(const stays_same *same) {
    return same->deed && same->words && same->shown && same->checks && same->inside;
}

static void stays_lines(diff_work *work, const stays_same *document, const stays_same *form, const json_value_t *part) {
    const json_value_t *shown = diff_get(part, "juiShown");
    bool under = diff_shown_of(shown) == DIFF_UNDER && form->shown && form->inside;
    stays_deed(work, document, form, part);
    if (form->shown && !document->shown) stays_condition(work, stays_shown, shown);
    if (form->checks && !document->checks) stays_condition(work, stays_checks, diff_check(diff_get(part, "@checks")));
    if (under && document->shown && !document->inside) diff_say(work, "What stands under the condition of ~p stays as it was.", &(diff_said){0});
}

static void stays_tell(diff_work *work, const diff_deed_place *place, core_str_t name) {
    const diff_pair part = diff_part(place, name);
    const diff_pair within = {.before = diff_named(place->base.before, "id", name), .after = diff_named(place->base.after, "id", name)};
    if (!diff_any_deed(&part) && !diff_any_deed(&within)) return;
    const stays_same document = stays_document(work, place, &within);
    if (stays_all(&document)) return;
    const diff_labels labels = diff_labels_read(work, place, &part);
    const stays_same form = stays_of(work, &labels, &part);
    diff_about(work, &labels, &part);
    stays_lines(work, &document, &form, part.after);
    diff_about_nobody(work);
}

void diff_stays(diff_work *work, const diff_deed_place *place, const diff_stands *stands) {
    size_t own = json_len(place->list.after);
    if (diff_same(work, &place->base)) return;
    for (uint32_t index = 0; index < stands->after.count; index++) {
        core_str_t name = stands->after.names[index];
        size_t mark = core_arena_mark(work->arena);
        if (index >= own && diff_named(place->list.after, "id", name) != NULL) continue;
        if (diff_stand_of(stands, name) != DIFF_STAYS) continue;
        stays_tell(work, place, name);
        work->full = work->full || !core_arena_reset_to(work->arena, mark);
    }
}
