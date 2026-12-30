#include "lib/view/screendiff/src/screendiff_internal.h"

enum { DEED_PLACES = 16 };
enum { DEED_ONLY = 0, DEED_ALWAYS, DEED_ANOTHER, DEED_FORMS };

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

static core_str_t deed_words(diff_work *work, const json_value_t *part) {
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
        const char *form = "The button \"~a\" sends ~k ~n now, before ~w.";
        if ((gone && one.after != NULL) || diff_same(work, &one)) continue;
        if (one.before == NULL) form = "The button \"~a\" sends ~k ~n now, before not at all.";
        if (one.after == NULL) form = "The button \"~a\" no longer sends ~k, before ~w.";
        diff_say(work, form, &(diff_said){.now = deed_sent(work, one.after), .was = deed_sent(work, one.before), .key = diff_spaced(work, key)});
    }
}

static void deed_action(diff_work *work, const diff_pair *part) {
    const diff_pair action = diff_member(part, "action");
    const diff_pair event = diff_member(&action, "event");
    const diff_pair context = diff_member(&event, "context");
    const char *form = "The button \"~a\" ~n now, before: ~w.";
    uint32_t before = work->found->count;
    if (diff_same(work, &action)) return;
    diff_said said = {.now = action.after == NULL ? (core_str_t){0} : deed_words(work, part->after),
                      .was = action.before == NULL ? (core_str_t){0} : deed_words(work, part->before)};
    if (core_str_eq(said.now, said.was)) {
        deed_context(work, &context, false);
        deed_context(work, &context, true);
        if (work->found->count == before) diff_say(work, "What the button \"~a\" does changed.", &said);
        return;
    }
    if (action.before == NULL) form = "The button \"~a\" is new: it ~n.";
    if (action.after == NULL) form = "The button \"~a\" is no longer there (it ~w).";
    diff_say(work, form, &said);
}

static void deed_condition(diff_work *work, const char *const forms[DEED_FORMS], const diff_pair *condition) {
    if (diff_same(work, condition)) return;
    if (condition->before == NULL) diff_say(work, forms[DEED_ONLY], &(diff_said){0});
    else if (condition->after == NULL) diff_say(work, forms[DEED_ALWAYS], &(diff_said){0});
    else diff_say(work, forms[DEED_ANOTHER], &(diff_said){0});
}

static void deed_checks(diff_work *work, const diff_pair *part) {
    static const char *const forms[DEED_FORMS] = {"The button \"~a\" can be pressed only under a condition now.",
                                                 "The button \"~a\" can always be pressed now.",
                                                 "The button \"~a\" can be pressed under another condition now."};
    const diff_pair checks = diff_member(part, "@checks");
    const diff_pair first = {.before = json_at(checks.before, 0), .after = json_at(checks.after, 0)};
    const diff_pair condition = diff_member(&first, "condition");
    const diff_pair message = diff_member(&first, "message");
    uint32_t before = work->found->count;
    if (diff_same(work, &checks)) return;
    deed_condition(work, forms, &condition);
    if (first.before == NULL || first.after == NULL) return;
    if (diff_same(work, &message)) {
        if (work->found->count == before) diff_say(work, "When the button \"~a\" can be pressed changed.", &(diff_said){0});
        return;
    }
    diff_say(work, "Where the button \"~a\" cannot be pressed it says \"~n\", before \"~w\".",
             &(diff_said){.now = diff_string(message.after), .was = diff_string(message.before)});
}

static uint32_t deed_inside(const json_value_t *part, core_str_t *names, uint32_t count) {
    const json_value_t *children = diff_get(part, "children");
    core_str_t child = diff_text(part, "child");
    if (child.len > 0 && count < DEED_PLACES) {
        names[count] = child;
        count++;
    }
    for (size_t index = 0; json_type(children) == JSON_ARRAY && index < json_len(children) && count < DEED_PLACES; index++) {
        names[count] = diff_string(json_at(children, index));
        count++;
    }
    return count;
}

static core_str_t deed_label(const json_value_t *part, bool *computed) {
    const json_value_t *text = diff_get(part, "text");
    *computed = *computed || json_type(text) == JSON_OBJECT;
    return diff_string(text);
}

static core_str_t deed_name(diff_work *work, const json_value_t *list, const json_value_t *base, const json_value_t *part) {
    core_str_t names[DEED_PLACES] = {0};
    core_str_t words = diff_text(diff_get(part, "@accessibility"), "label");
    uint32_t count = deed_inside(part, names, 0);
    bool computed = false;
    if (words.len == 0) words = deed_label(part, &computed);
    for (uint32_t index = 0; words.len == 0 && !computed && index < count; index++) {
        const json_value_t *one = diff_named(list, "id", names[index]);
        if (one == NULL) one = diff_named(base, "id", names[index]);
        words = deed_label(one, &computed);
        count = deed_inside(one, names, count);
    }
    return words.len > 0 ? words : diff_spaced(work, diff_text(part, "id"));
}

void diff_deed(diff_work *work, const diff_deed_place *place, const diff_pair *part) {
    static const char *const forms[DEED_FORMS] = {"\"~a\" is shown only under a condition now.", "\"~a\" is always shown now.",
                                                 "\"~a\" is shown under another condition now."};
    const diff_pair shown = diff_member(part, "juiShown");
    if (diff_same(work, part)) return;
    if (part->after != NULL) work->about = deed_name(work, place->list.after, place->base.after, part->after);
    else work->about = deed_name(work, place->list.before, place->base.before, part->before);
    deed_action(work, part);
    if (part->before == NULL || part->after == NULL) return;
    deed_checks(work, part);
    deed_condition(work, forms, &shown);
}
