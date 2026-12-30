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

typedef struct parts_spot {
    core_str_t name;
    size_t index;
} parts_spot;

static const parts_form parts_forms[] = {{"document", ""}, {"narrow", "On a phone: "}, {"pressed", "While buttons are on: "}};
static const char parts_told[] = "id text label action juiShown @checks";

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

diff_pair diff_part(const diff_deed_place *place, core_str_t name) {
    return (diff_pair){.before = parts_one(place->list.before, place->base.before, name), .after = parts_one(place->list.after, place->base.after, name)};
}

static const json_value_t *parts_near(const json_value_t *list, const json_value_t *base, const parts_spot *spot) {
    const json_value_t *part = json_at(list, spot->index);
    return part != NULL && core_str_eq(diff_text(part, "id"), spot->name) ? part : parts_one(list, base, spot->name);
}

static size_t parts_all(const diff_deed_place *place) {
    return json_len(place->list.after) + json_len(place->list.before);
}

static bool parts_at(const diff_deed_place *place, size_t index, diff_pair *part) {
    size_t after = json_len(place->list.after);
    const json_value_t *one = index < after ? json_at(place->list.after, index) : json_at(place->list.before, index - after);
    core_str_t name = diff_text(one, "id");
    if (index >= after && diff_named(place->list.after, "id", name) != NULL) return false;
    const parts_spot spot = {.name = name, .index = index < after ? index : index - after};
    *part = (diff_pair){.before = parts_near(place->list.before, place->base.before, &spot), .after = parts_near(place->list.after, place->base.after, &spot)};
    return true;
}

static void parts_borrowed(diff_work *work, const diff_deed_place *place, const diff_stands *stands) {
    diff_deed_place borrowed = *place;
    borrowed.borrowed = true;
    for (size_t index = 0; index < json_len(place->base.after); index++) {
        core_str_t name = diff_text(json_at(place->base.after, index), "id");
        if (diff_named(place->list.after, "id", name) != NULL || diff_named(place->list.before, "id", name) != NULL) continue;
        if (diff_stand_of(stands, name) != DIFF_STAYS) continue;
        const diff_pair part = diff_part(place, name);
        diff_deed(work, &borrowed, &part);
    }
}

static void parts_stood(diff_work *work, const diff_deed_place *place, const diff_stands *stands) {
    size_t own = json_len(place->list.after);
    for (uint32_t index = 0; index < stands->after.count; index++) {
        core_str_t name = stands->after.names[index];
        if (index < own || diff_named(place->list.after, "id", name) == NULL) diff_deed_stood(work, place, stands, name);
    }
}

static void parts_own(diff_work *work, const diff_deed_place *place, const diff_stands *stands) {
    diff_pair part = {0};
    for (size_t index = 0; index < parts_all(place); index++) {
        if (!parts_at(place, index, &part)) continue;
        diff_stand stand = stands == NULL ? DIFF_STAYS : diff_stand_of(stands, diff_text(part.after, "id"));
        if (stand != DIFF_CAME && stand != DIFF_LEFT) diff_deed(work, place, &part);
    }
}

static void parts_formed(diff_work *work, const diff_deed_place *place) {
    diff_stands stands = {0};
    size_t mark = core_arena_mark(work->arena);
    if (parts_all(place) == 0 || !diff_stands_read(work, place, &stands)) return;
    parts_stood(work, place, &stands);
    parts_own(work, place, &stands);
    parts_borrowed(work, place, &stands);
    diff_stays(work, place, &stands);
    work->full = work->full || !core_arena_reset_to(work->arena, mark);
}

void diff_deeds(diff_work *work, const diff_pair *pair) {
    for (uint32_t form = 0; form < PARTS_FORMS; form++) {
        const diff_deed_place place = parts_place(pair, form);
        work->prefix = parts_forms[form].prefix;
        if (form == 0) parts_own(work, &place, NULL);
        else parts_formed(work, &place);
    }
    work->prefix = "";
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
    if (diff_text(part->after == NULL ? part->before : part->after, "text").len > 0) diff_words(work, part);
    else if (part->after == NULL) count->gone++;
    else count->added++;
}

static void parts_light(diff_work *work, const diff_pair *part, parts_count *count) {
    if (diff_same(work, part)) return;
    if (part->before == NULL || part->after == NULL) {
        parts_whole(work, part, count);
        return;
    }
    diff_words(work, part);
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
