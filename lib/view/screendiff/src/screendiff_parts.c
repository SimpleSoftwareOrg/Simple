#include "lib/view/screendiff/src/screendiff_internal.h"

typedef struct parts_form {
    const char *key;
    const char *prefix;
} parts_form;

typedef struct parts_count {
    uint32_t added;
    uint32_t gone;
    uint32_t changed;
} parts_count;

typedef struct parts_leaf {
    diff_pair pair;
    core_str_t key;
} parts_leaf;

static const parts_form parts_forms[] = {{"document", ""}, {"narrow", "On a phone: "}, {"pressed", "While buttons are on: "}};
static const char parts_told[] = "id text label action juiShown @checks";
static const char parts_code[] = "$ { } ( ) : @";

enum { PARTS_FORMS = sizeof parts_forms / sizeof parts_forms[0] };

static diff_deed_place parts_place(const diff_pair *pair, uint32_t form) {
    diff_deed_place place = {.list = diff_member(pair, parts_forms[form].key)};
    if (form > 0) place.base = diff_member(pair, parts_forms[0].key);
    return place;
}

static const json_value_t *parts_one(const json_value_t *list, const json_value_t *base, core_str_t name) {
    const json_value_t *part = diff_named(list, "id", name);
    return part == NULL ? diff_named(base, "id", name) : part;
}

static diff_pair parts_pair(const diff_deed_place *place, core_str_t name) {
    return (diff_pair){.before = parts_one(place->list.before, place->base.before, name), .after = parts_one(place->list.after, place->base.after, name)};
}

static size_t parts_all(const diff_deed_place *place) {
    return json_len(place->list.after) + json_len(place->list.before);
}

static bool parts_at(const diff_deed_place *place, size_t index, diff_pair *part) {
    size_t after = json_len(place->list.after);
    const json_value_t *one = index < after ? json_at(place->list.after, index) : json_at(place->list.before, index - after);
    core_str_t name = diff_text(one, "id");
    if (index >= after && diff_named(place->list.after, "id", name) != NULL) return false;
    *part = parts_pair(place, name);
    return true;
}

void diff_deeds(diff_work *work, const diff_pair *pair) {
    for (uint32_t form = 0; form < PARTS_FORMS; form++) {
        const diff_deed_place place = parts_place(pair, form);
        diff_pair part = {0};
        work->prefix = parts_forms[form].prefix;
        for (size_t index = 0; index < parts_all(&place); index++) {
            if (parts_at(&place, index, &part)) diff_deed(work, &place, &part);
        }
    }
    work->prefix = "";
}

static bool parts_step(diff_work *work, parts_leaf *leaf) {
    const diff_pair here = leaf->pair;
    bool named = json_type(here.after) == JSON_OBJECT;
    if (json_type(here.before) != json_type(here.after)) return false;
    for (size_t index = 0; index < json_len(here.after); index++) {
        core_str_t key = named ? json_key_at(here.after, index) : leaf->key;
        const diff_pair one = {.before = named ? json_obj_get(here.before, key) : json_at(here.before, index), .after = json_at(here.after, index)};
        if (diff_same(work, &one)) continue;
        *leaf = (parts_leaf){.pair = one, .key = key};
        return true;
    }
    return false;
}

static bool parts_plain(core_str_t text) {
    core_str_t rest = core_str_from_cstr(parts_code);
    core_str_t sign = {0};
    bool more = true;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr(" "), &sign, &rest);
        if (core_str_find(text, sign) != CORE_NPOS) return false;
    }
    return text.len > 0;
}

static void parts_computed(diff_work *work, const diff_pair *text) {
    parts_leaf leaf = {.pair = *text};
    uint32_t depth = 0;
    while (depth < JSON_MAX_DEPTH && parts_step(work, &leaf)) depth++;
    diff_said said = diff_middle(diff_string(leaf.pair.after), diff_string(leaf.pair.before), true);
    said.key = leaf.key;
    if (core_str_eq(leaf.key, core_str_from_cstr("@path")) && said.now.len > 0 && said.was.len > 0) {
        said = (diff_said){.now = diff_spaced(work, said.now), .was = diff_spaced(work, said.was)};
        diff_say(work, "Words from the data changed: they come from \"~n\" now, before from \"~w\".", &said);
    } else if (parts_plain(said.now) && parts_plain(said.was)) {
        diff_say(work, "Words made from the data changed: \"~w\" becomes \"~n\".", &said);
    } else {
        diff_say(work, "Words made from the data changed (\"~a\").", &said);
    }
}

static void parts_words(diff_work *work, const diff_pair *part, const char *key) {
    const diff_pair text = diff_member(part, key);
    if (diff_same(work, &text)) return;
    if (json_type(text.before) != JSON_STRING || json_type(text.after) != JSON_STRING) {
        work->about = diff_spaced(work, diff_text(part->after, "id"));
        parts_computed(work, &text);
        return;
    }
    const diff_said said = diff_middle(diff_string(text.after), diff_string(text.before), false);
    diff_say(work, "The words \"~w\" become \"~n\".", &said);
}

static bool parts_look(diff_work *work, const diff_pair *part, bool gone) {
    const json_value_t *from = gone ? part->before : part->after;
    for (size_t index = 0; index < json_len(from); index++) {
        core_str_t key = json_key_at(from, index);
        const diff_pair one = {.before = json_obj_get(part->before, key), .after = json_obj_get(part->after, key)};
        if (!diff_listed(parts_told, key) && !diff_same(work, &one)) return true;
    }
    return false;
}

static void parts_whole(diff_work *work, const diff_pair *part, parts_count *count) {
    const json_value_t *one = part->after == NULL ? part->before : part->after;
    const diff_said said = {.now = diff_text(one, "text")};
    if (said.now.len > 0) diff_say(work, part->after == NULL ? "The words \"~n\" are gone." : "The words \"~n\" are new.", &said);
    else if (part->after == NULL) count->gone++;
    else count->added++;
}

static void parts_light(diff_work *work, const diff_pair *part, parts_count *count) {
    if (diff_same(work, part)) return;
    if (part->before == NULL || part->after == NULL) {
        parts_whole(work, part, count);
        return;
    }
    parts_words(work, part, "text");
    parts_words(work, part, "label");
    if (parts_look(work, part, false) || parts_look(work, part, true)) count->changed++;
}

static void parts_counted(core_buf_t *out, uint32_t count, const char *words) {
    if (count == 0) return;
    if (core_buf_len(out) > 0) core_buf_put_str(out, core_str_from_cstr(", "));
    core_buf_put_u64(out, count);
    core_buf_put_str(out, core_str_from_cstr(count == 1 ? " part is " : " parts are "));
    core_buf_put_str(out, core_str_from_cstr(words));
}

static void parts_tell(diff_work *work, const parts_count *count) {
    core_buf_t out;
    if (count->added + count->gone + count->changed == 0) return;
    if (!diff_room(work, &out)) return;
    parts_counted(&out, count->added, "new");
    parts_counted(&out, count->gone, "gone");
    parts_counted(&out, count->changed, "changed");
    diff_say(work, "The way it is drawn changed: ~n.", &(diff_said){.now = core_buf_str(&out)});
}

void diff_parts(diff_work *work, const diff_pair *pair) {
    for (uint32_t form = 0; form < PARTS_FORMS; form++) {
        const diff_deed_place place = parts_place(pair, form);
        parts_count count = {0};
        diff_pair part = {0};
        work->prefix = parts_forms[form].prefix;
        for (size_t index = 0; index < parts_all(&place); index++) {
            if (parts_at(&place, index, &part)) parts_light(work, &part, &count);
        }
        parts_tell(work, &count);
    }
    work->prefix = "";
}
