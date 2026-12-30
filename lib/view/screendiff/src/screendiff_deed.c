#include "lib/view/screendiff/src/screendiff_internal.h"

static const char deed_go[] = "_go";

typedef struct deed_move {
    const char *name;
    const char *words;
} deed_move;

static core_str_t deed_said(diff_work *work, const char *before, core_str_t words, const char *after) {
    core_buf_t out;
    if (!diff_room(work, &out)) return words;
    core_buf_put_str(&out, core_str_from_cstr(before));
    core_buf_put_str(&out, words);
    core_buf_put_str(&out, core_str_from_cstr(after));
    return core_buf_overflow(&out) ? words : core_buf_str(&out);
}

static core_str_t deed_leads(diff_work *work, const json_value_t *place) {
    core_str_t text = diff_string(place);
    core_str_t head = {0};
    core_str_t name = {0};
    if (core_str_split_once(text, core_str_from_cstr("link:"), &head, &name)) {
        return deed_said(work, "leads to the page \"", diff_spaced(work, name), "\" outside");
    }
    text = diff_text(place, "@path");
    if (core_str_split_once(text, core_str_from_cstr("to_"), &head, &name) && head.len == 0) {
        return deed_said(work, "leads to the ", diff_spaced(work, name), "");
    }
    if (core_str_eq(text, core_str_from_cstr("to"))) return core_str_from_cstr("leads where its row says");
    return deed_said(work, "leads where \"", text, "\" says");
}

core_str_t diff_deed_words(diff_work *work, const json_value_t *part) {
    static const deed_move moves[] = {{"_press", "does what its row says"}, {"_back", "goes back"}, {"_again", "reads the page again"},
                                      {"_next", "shows more"}, {"_first", "goes back to the first"}};
    const json_value_t *event = diff_get(diff_get(part, "action"), "event");
    core_str_t name = diff_text(event, "name");
    if (core_str_eq(name, core_str_from_cstr(deed_go))) return deed_leads(work, diff_get(diff_get(event, "context"), "to"));
    for (uint32_t index = 0; index < sizeof moves / sizeof moves[0]; index++) {
        if (core_str_eq(name, core_str_from_cstr(moves[index].name))) return core_str_from_cstr(moves[index].words);
    }
    core_str_t title = diff_title(work, &(screendiff_name){.name = name, .kind = SCREENDIFF_OF_DEED});
    return deed_said(work, "does \"", title, "\"");
}

static core_str_t deed_sent(diff_work *work, const json_value_t *value) {
    core_str_t path = diff_text(value, "@path");
    return path.len > 0 ? deed_said(work, "from \"", diff_spaced(work, path), "\" of its row") : diff_value(work, value);
}

static void deed_context(diff_work *work, const diff_pair *context, bool gone) {
    const json_value_t *from = gone ? context->before : context->after;
    for (size_t index = 0; index < json_len(from); index++) {
        core_str_t key = json_key_at(from, index);
        const diff_pair one = {.before = json_obj_get(context->before, key), .after = json_obj_get(context->after, key)};
        const char *form = "~b sends ~k ~n now, before ~w.";
        if ((gone && one.after != NULL) || diff_same(work, &one)) continue;
        if (one.before == NULL) form = "~b sends ~k ~n now, before not at all.";
        if (one.after == NULL) form = "~b no longer sends ~k, before ~w.";
        diff_say(work, form, &(diff_said){.now = deed_sent(work, one.after), .was = deed_sent(work, one.before), .key = diff_spaced(work, key)});
    }
}

static void deed_action(diff_work *work, const diff_pair *part) {
    const diff_pair action = diff_member(part, "action");
    const diff_pair event = diff_member(&action, "event");
    const diff_pair context = diff_member(&event, "context");
    const char *form = "~b ~n now, before: ~w.";
    uint32_t before = work->found->count;
    if (diff_same(work, &action)) return;
    diff_said said = {.now = action.after == NULL ? (core_str_t){0} : diff_deed_words(work, part->after),
                      .was = action.before == NULL ? (core_str_t){0} : diff_deed_words(work, part->before)};
    if (core_str_eq(said.now, said.was)) {
        deed_context(work, &context, false);
        deed_context(work, &context, true);
        if (work->found->count == before) diff_say(work, "What ~b does changed.", &said);
        return;
    }
    if (action.before == NULL) form = "~b is new: it ~n.";
    if (action.after == NULL) form = "~b is no longer there (it ~w).";
    diff_say(work, form, &said);
}

bool diff_any_deed(const diff_pair *part) {
    static const char *const wanted[] = {"action", "@checks", "juiShown"};
    for (uint32_t index = 0; index < sizeof wanted / sizeof wanted[0]; index++) {
        const diff_pair one = diff_member(part, wanted[index]);
        if (one.before != NULL || one.after != NULL) return true;
    }
    return false;
}

diff_labels diff_labels_read(diff_work *work, const diff_deed_place *place, const diff_pair *part) {
    diff_rooms *rooms = work->rooms;
    rooms->before.list = place->list.before;
    rooms->before.base = place->base.before;
    rooms->after.list = place->list.after;
    rooms->after.base = place->base.after;
    diff_tree_walk(&rooms->before, part->before);
    diff_tree_walk(&rooms->after, part->after);
    return (diff_labels){.before = diff_label_of(&rooms->before, part->before), .after = diff_label_of(&rooms->after, part->after)};
}

void diff_about(diff_work *work, const diff_labels *labels, const diff_pair *part) {
    bool gone = part->after == NULL;
    const json_value_t *stands = gone ? part->before : part->after;
    work->about = gone ? labels->before.words : labels->after.words;
    work->small = diff_text(stands, "id");
    work->noun = diff_noun(gone ? &work->rooms->before : &work->rooms->after, stands);
}

void diff_about_nobody(diff_work *work) {
    work->about = (core_str_t){0};
    work->small = (core_str_t){0};
}

static bool deed_kept(const diff_stands *stands, const diff_tree *tree) {
    for (uint32_t index = 0; index < tree->count; index++) {
        if (diff_stand_of(stands, tree->names[index]) == DIFF_STAYS) return true;
    }
    return tree->count == DIFF_PLACES;
}

static void deed_stood(diff_work *work, const diff_deed_place *place, const diff_stands *stands, const diff_pair *part) {
    const diff_labels labels = diff_labels_read(work, place, part);
    const diff_pair action = diff_member(part, "action");
    diff_about(work, &labels, part);
    if (action.after != NULL) diff_say(work, "~b stands there now: it ~n.", &(diff_said){.now = diff_deed_words(work, part->after)});
    if (action.before != NULL) diff_say(work, "~b is gone (it ~w).", &(diff_said){.was = diff_deed_words(work, part->before)});
    if (part->after != NULL || (action.before == NULL && deed_kept(stands, &work->rooms->before))) diff_conditions(work, part);
    diff_about_nobody(work);
}

void diff_deed_stood(diff_work *work, const diff_deed_place *place, const diff_stands *stands, core_str_t name) {
    size_t mark = core_arena_mark(work->arena);
    diff_stand stand = diff_stand_of(stands, name);
    diff_pair part = diff_part(place, name);
    if (stand != DIFF_CAME && stand != DIFF_LEFT) return;
    if (stand == DIFF_CAME) part.before = NULL;
    else part.after = NULL;
    if (diff_any_deed(&part)) deed_stood(work, place, stands, &part);
    work->full = work->full || !core_arena_reset_to(work->arena, mark);
}

static bool deed_touched(const diff_tree *tree) {
    for (uint32_t index = 0; index < tree->count; index++) {
        if (diff_named(tree->list, "id", tree->names[index]) != NULL) return true;
    }
    return tree->count == DIFF_PLACES;
}

static bool deed_as_in_document(const diff_work *work, const diff_deed_place *place) {
    return place->borrowed && !deed_touched(&work->rooms->before) && !deed_touched(&work->rooms->after);
}

static void deed_told(diff_work *work, const diff_deed_place *place, const diff_pair *part) {
    const diff_labels labels = diff_labels_read(work, place, part);
    const diff_pair action = diff_member(part, "action");
    const diff_pair same = {.before = part->after, .after = part->after};
    bool fresh = place->list.before == NULL && place->base.before == NULL;
    bool both = action.before != NULL && action.after != NULL;
    if (deed_as_in_document(work, place)) return;
    diff_about(work, &labels, part);
    if (both) diff_called(work, &labels, part);
    if (!place->borrowed) deed_action(work, part);
    if (!fresh) diff_conditions(work, place->borrowed ? &same : part);
    if (both) diff_called_inside(work, place, &labels);
    diff_about_nobody(work);
}

void diff_deed(diff_work *work, const diff_deed_place *place, const diff_pair *part) {
    size_t mark = core_arena_mark(work->arena);
    if (!diff_any_deed(part)) return;
    deed_told(work, place, part);
    work->full = work->full || !core_arena_reset_to(work->arena, mark);
}
