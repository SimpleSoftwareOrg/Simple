#include <stdio.h>

#include "apps/club/screens/clubd_screens.h"
#include "ctest/ctest.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "lib/view/screendiff/screendiff.h"

enum { SEEN_TEXT_BYTES = SCREENBOOK_TEXT_BYTES * 2, SEEN_ROOM_BYTES = 1048576, SEEN_WHY_BYTES = 4096, SEEN_LANES = 12, SEEN_PARTS = 400, SEEN_ROUNDS = 3 };

typedef enum { SEEN_REMOVE = 0, SEEN_LIFT, SEEN_MOVE, SEEN_KEEP, SEEN_PHONE_REMOVE, SEEN_PHONE_LIFT, SEEN_KINDS } seen_kind;

typedef struct seen_spot {
    core_str_t name;
    uint64_t under;
    uint64_t button;
} seen_spot;

typedef struct seen_form {
    const json_value_t *wide;
    const json_value_t *phone;
    seen_spot spots[SEEN_PARTS];
    seen_spot texts[SEEN_PARTS];
    uint64_t buttons;
    uint64_t words;
    uint32_t count;
    uint32_t text_count;
} seen_form;

typedef struct seen_edit {
    const json_value_t *root;
    core_str_t part;
    core_str_t child;
    core_str_t into;
    seen_kind kind;
    uint8_t reserved[4];
} seen_edit;

static char seen_text[SEEN_TEXT_BYTES];
static char seen_hashed[SEEN_TEXT_BYTES];
static char seen_copy[SEEN_TEXT_BYTES];
static char seen_why[SEEN_WHY_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char seen_room[SEEN_ROOM_BYTES];
static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char seen_trees[3][SEEN_ROOM_BYTES];
static screendiff seen_found;
static seen_form seen_forms[2];
static seen_form seen_below;

static const json_value_t *seen_get(const json_value_t *node, const char *key) {
    return json_type(node) == JSON_OBJECT ? json_obj_get(node, core_str_from_cstr(key)) : NULL;
}

static core_str_t seen_string(const json_value_t *node) {
    core_str_t text = {0};
    return json_get_str(node, &text) ? text : (core_str_t){0};
}

static uint64_t seen_mix(uint64_t one, uint64_t other) {
    return (one ^ (other + 0x9E3779B97F4A7C15ULL + (one << 6) + (one >> 2))) * 0x100000001B3ULL;
}

static uint64_t seen_hash(const json_value_t *node) {
    core_buf_t out;
    uint64_t hash = 14695981039346656037ULL;
    CORE_BUF_START(&out, seen_hashed);
    if (node == NULL || !json_write(&out, node)) return 1;
    core_str_t written = core_buf_str(&out);
    for (size_t index = 0; index < written.len; index++) hash = (hash ^ (unsigned char)written.ptr[index]) * 0x100000001B3ULL;
    return hash;
}

static const json_value_t *seen_named(const json_value_t *list, core_str_t name) {
    for (size_t index = 0; index < json_len(list); index++) {
        if (core_str_eq(seen_string(seen_get(json_at(list, index), "id")), name)) return json_at(list, index);
    }
    return NULL;
}

static const json_value_t *seen_part(const seen_form *form, core_str_t name) {
    const json_value_t *part = seen_named(form->phone, name);
    return part == NULL ? seen_named(form->wide, name) : part;
}

static void seen_add(seen_form *form, core_str_t name, const seen_spot *above) {
    if (name.len == 0 || form->count == SEEN_PARTS) return;
    form->spots[form->count] = (seen_spot){.name = name, .under = above->under, .button = above->button};
    form->count++;
}

static void seen_inside(seen_form *form, const json_value_t *part, const seen_spot *spot) {
    const json_value_t *children = seen_get(part, "children");
    seen_add(form, seen_string(seen_get(part, "child")), spot);
    seen_add(form, seen_string(seen_get(children, "componentId")), spot);
    if (json_type(children) != JSON_ARRAY) return;
    for (size_t index = 0; index < json_len(children); index++) seen_add(form, seen_string(json_at(children, index)), spot);
}

static void seen_judge(seen_form *form, const json_value_t *part, seen_spot *spot) {
    const json_value_t *text = seen_get(part, "text");
    if (seen_get(part, "juiShown") != NULL) spot->under = seen_mix(spot->under, seen_hash(seen_get(part, "juiShown")));
    if (seen_get(part, "action") != NULL) {
        spot->button = seen_mix(seen_mix(spot->under, seen_hash(seen_get(part, "action"))), seen_hash(seen_get(part, "@checks")));
        form->buttons += spot->button;
    }
    if (text == NULL) return;
    if (spot->button != 0) form->words += seen_mix(seen_mix(spot->button, seen_hash(text)), spot->under);
    if (spot->button != 0 || form->text_count == SEEN_PARTS) return;
    form->texts[form->text_count] = *spot;
    form->text_count++;
}

static void seen_walk(seen_form *form, const json_value_t *root, core_str_t first, bool phone) {
    const seen_spot start = {.under = 7};
    form->wide = seen_get(root, "document");
    form->phone = phone ? seen_get(root, "narrow") : NULL;
    form->buttons = form->words = form->count = form->text_count = 0;
    seen_add(form, first, &start);
    for (uint32_t next = 0; next < form->count; next++) {
        const json_value_t *part = seen_part(form, form->spots[next].name);
        seen_judge(form, part, &form->spots[next]);
        const seen_spot spot = form->spots[next];
        seen_inside(form, part, &spot);
    }
}

static bool seen_texts_alike(const seen_form *one, const seen_form *other) {
    for (uint32_t index = 0; index < one->text_count; index++) {
        for (uint32_t there = 0; there < other->text_count; there++) {
            if (core_str_eq(one->texts[index].name, other->texts[there].name) && one->texts[index].under != other->texts[there].under) return false;
        }
    }
    return true;
}

static bool seen_differs(const json_value_t *before, const json_value_t *after) {
    bool differs = false;
    for (uint32_t phone = 0; phone < 2; phone++) {
        seen_walk(&seen_forms[0], before, core_str_from_cstr("root"), phone == 1);
        seen_walk(&seen_forms[1], after, core_str_from_cstr("root"), phone == 1);
        differs = differs || seen_forms[0].buttons != seen_forms[1].buttons || seen_forms[0].words != seen_forms[1].words;
        differs = differs || !seen_texts_alike(&seen_forms[0], &seen_forms[1]);
    }
    return differs;
}

static void seen_names(core_buf_t *out, const json_value_t *list, core_str_t without) {
    for (size_t index = 0; index < json_len(list); index++) {
        core_str_t name = seen_string(json_at(list, index));
        if (core_str_eq(name, without)) continue;
        core_buf_put_char(out, '"');
        core_buf_put_str(out, name);
        core_buf_put_str(out, core_str_from_cstr("\","));
    }
}

static void seen_children(core_buf_t *out, const seen_edit *edit, const json_value_t *children, bool cuts) {
    const seen_form whole = {.wide = seen_get(edit->root, "document"), .phone = edit->kind >= SEEN_PHONE_REMOVE ? seen_get(edit->root, "narrow") : NULL};
    bool lifts = cuts && (edit->kind == SEEN_LIFT || edit->kind == SEEN_PHONE_LIFT);
    core_buf_put_char(out, '[');
    size_t start = core_buf_len(out);
    seen_names(out, children, cuts ? edit->child : (core_str_t){0});
    if (lifts) seen_names(out, seen_get(seen_part(&whole, edit->child), "children"), (core_str_t){0});
    if (!cuts) {
        core_buf_put_char(out, '"');
        core_buf_put_str(out, edit->child);
        core_buf_put_str(out, core_str_from_cstr("\","));
    }
    if (core_buf_len(out) > start) core_buf_truncate(out, core_buf_len(out) - 1);
    core_buf_put_char(out, ']');
}

static bool seen_put_part(core_buf_t *out, const seen_edit *edit, const json_value_t *part) {
    core_str_t name = seen_string(seen_get(part, "id"));
    bool cuts = core_str_eq(name, edit->part);
    if (!cuts && !core_str_eq(name, edit->into)) return json_write(out, part);
    core_buf_put_str(out, core_str_from_cstr("{\"children\":"));
    seen_children(out, edit, seen_get(part, "children"), cuts);
    for (size_t index = 0; index < json_len(part); index++) {
        if (core_str_eq(json_key_at(part, index), core_str_from_cstr("children"))) continue;
        core_buf_put_str(out, core_str_from_cstr(",\""));
        core_buf_put_str(out, json_key_at(part, index));
        core_buf_put_str(out, core_str_from_cstr("\":"));
        if (!json_write(out, json_at(part, index))) return false;
    }
    core_buf_put_char(out, '}');
    return true;
}

static bool seen_dropped(const seen_edit *edit, core_str_t name) {
    if (edit->kind == SEEN_LIFT) return core_str_eq(name, edit->child);
    for (uint32_t index = 0; (edit->kind == SEEN_REMOVE || edit->kind == SEEN_KEEP) && index < seen_below.count; index++) {
        if (core_str_eq(seen_below.spots[index].name, name)) return true;
    }
    return false;
}

static bool seen_put_parts(core_buf_t *out, const seen_edit *edit, const json_value_t *list) {
    bool good = true;
    for (size_t index = 0; index < json_len(list); index++) {
        if (seen_dropped(edit, seen_string(seen_get(json_at(list, index), "id")))) continue;
        good = good && seen_put_part(out, edit, json_at(list, index));
        core_buf_put_char(out, ',');
    }
    return good;
}

static bool seen_put_forms(core_buf_t *out, const seen_edit *edit) {
    static const seen_edit nothing = {.kind = SEEN_KINDS};
    const json_value_t *wide = seen_get(edit->root, "document");
    const json_value_t *phone = seen_get(edit->root, "narrow");
    bool late = edit->kind >= SEEN_PHONE_REMOVE;
    core_buf_put_str(out, core_str_from_cstr("\"document\":["));
    bool good = seen_put_parts(out, late ? &nothing : edit, wide);
    core_buf_truncate(out, core_buf_len(out) - 1);
    core_buf_put_char(out, ']');
    if (!late && phone == NULL) return good;
    core_buf_put_str(out, core_str_from_cstr(",\"narrow\":["));
    good = good && seen_put_parts(out, edit->kind == SEEN_KEEP ? &nothing : edit, phone);
    if (late && seen_named(phone, edit->part) == NULL) good = good && seen_put_part(out, edit, seen_named(wide, edit->part));
    else core_buf_truncate(out, core_buf_len(out) - 1);
    core_buf_put_char(out, ']');
    return good;
}

static core_str_t seen_changed(const seen_edit *edit) {
    core_buf_t out;
    CORE_BUF_START(&out, seen_text);
    if (edit->kind == SEEN_REMOVE || edit->kind == SEEN_KEEP) seen_walk(&seen_below, edit->root, edit->child, false);
    core_buf_put_char(&out, '{');
    bool good = seen_put_forms(&out, edit);
    for (size_t index = 0; index < json_len(edit->root); index++) {
        core_str_t key = json_key_at(edit->root, index);
        if (core_str_eq(key, core_str_from_cstr("document")) || core_str_eq(key, core_str_from_cstr("narrow"))) continue;
        core_buf_put_str(&out, core_str_from_cstr(",\""));
        core_buf_put_str(&out, key);
        core_buf_put_str(&out, core_str_from_cstr("\":"));
        good = good && json_write(&out, json_at(edit->root, index));
    }
    core_buf_put_char(&out, '}');
    return !good || core_buf_overflow(&out) ? (core_str_t){0} : core_buf_str(&out);
}

static bool seen_all_kept(void) {
    uint32_t gone = 0;
    uint32_t kept = 0;
    for (uint32_t index = 0; index < screendiff_shown(&seen_found); index++) {
        core_str_t line = screendiff_words(&seen_found, index);
        bool phone = core_str_starts_with(line, core_str_from_cstr("On a phone: "));
        gone += !phone && core_str_find(line, core_str_from_cstr(" is no longer there (it ")) != CORE_NPOS ? 1 : 0;
        kept += phone && core_str_find(line, core_str_from_cstr(" stays as it was (it ")) != CORE_NPOS ? 1 : 0;
    }
    return kept >= gone || seen_found.count > SCREENDIFF_LINES;
}

static uint32_t seen_hidden(const clubd_screens_change *stands, const seen_edit *edit) {
    clubd_screens_change change = *stands;
    const json_value_t *after = NULL;
    core_arena_t arena;
    core_buf_t why;
    change.text = seen_changed(edit);
    CORE_ARENA_START(&arena, seen_trees[1]);
    if (json_parse(&arena, change.text, NULL, (json_output_t){&after, NULL}) != JSON_OK || !seen_differs(edit->root, after)) return 0;
    const screendiff_ask ask = {.before = stands->text, .after = change.text};
    CORE_ARENA_START(&arena, seen_room);
    bool told = screendiff_read(&ask, &arena, &seen_found) && seen_found.weighty > 0;
    if (told && (edit->kind != SEEN_KEEP || seen_all_kept())) return 0;
    CORE_BUF_START(&why, seen_why);
    if (!clubd_screens_check(&change, &why)) return 0;
    (void)printf("not told: %.*s, kind %d, %.*s out of %.*s\n", (int)stands->name.len, stands->name.ptr, (int)edit->kind,
                 (int)edit->child.len, edit->child.ptr, (int)edit->part.len, edit->part.ptr);
    return 1;
}

static uint32_t seen_moves(const clubd_screens_change *stands, seen_edit *edit) {
    static uint32_t seed = 5;
    const json_value_t *list = seen_get(edit->root, "document");
    uint32_t hidden = 0;
    edit->kind = SEEN_MOVE;
    for (uint32_t round = 0; round < SEEN_ROUNDS; round++) {
        seed = seed * 1664525U + 1013904223U;
        const json_value_t *other = json_at(list, (seed >> 16) % json_len(list));
        edit->into = seen_string(seen_get(other, "id"));
        if (json_type(seen_get(other, "children")) == JSON_ARRAY && !core_str_eq(edit->into, edit->part)) hidden += seen_hidden(stands, edit);
    }
    edit->into = (core_str_t){0};
    return hidden;
}

static uint32_t seen_block(const clubd_screens_change *stands, const json_value_t *root, seen_kind kind) {
    const json_value_t *list = seen_get(root, "document");
    uint32_t hidden = 0;
    for (size_t index = 0; index < json_len(list); index++) {
        const json_value_t *part = json_at(list, index);
        const json_value_t *children = seen_get(part, "children");
        for (size_t spot = 0; json_type(children) == JSON_ARRAY && spot < json_len(children); spot++) {
            seen_edit edit = {.root = root, .part = seen_string(seen_get(part, "id")), .child = seen_string(json_at(children, spot)), .kind = kind};
            hidden += kind == SEEN_MOVE ? seen_moves(stands, &edit) : seen_hidden(stands, &edit);
        }
    }
    return hidden;
}

static uint32_t seen_kept_by_a_phone(const clubd_screens_change *stands, const json_value_t *root) {
    const json_value_t *both = NULL;
    clubd_screens_change change = *stands;
    core_arena_t arena;
    core_buf_t out;
    if (seen_get(root, "narrow") != NULL) return 0;
    CORE_BUF_START(&out, seen_copy);
    if (!json_write(&out, root)) return 1;
    core_buf_truncate(&out, core_buf_len(&out) - 1);
    core_buf_put_str(&out, core_str_from_cstr(",\"narrow\":"));
    if (!json_write(&out, seen_get(root, "document"))) return 1;
    core_buf_put_char(&out, '}');
    CORE_ARENA_START(&arena, seen_trees[2]);
    change.text = core_buf_str(&out);
    if (core_buf_overflow(&out) || json_parse(&arena, change.text, NULL, (json_output_t){&both, NULL}) != JSON_OK) return 1;
    return seen_block(&change, both, SEEN_KEEP);
}

static void seen_lane(ctest_t *test, uint32_t lane) {
    clubd_screens_change stands = {.kind = SCREENBOOK_BLOCK};
    for (uint32_t index = lane; clubd_screens_standard_at(SCREENBOOK_BLOCK, index, &stands.name, &stands.text); index += SEEN_LANES) {
        const json_value_t *root = NULL;
        core_arena_t arena;
        CORE_ARENA_START(&arena, seen_trees[0]);
        CHECK(test, json_parse(&arena, stands.text, NULL, (json_output_t){&root, NULL}) == JSON_OK);
        for (uint32_t kind = SEEN_REMOVE; kind < SEEN_KINDS; kind++) {
            CHECK_EQ_U64(test, kind == SEEN_KEEP ? seen_kept_by_a_phone(&stands, root) : seen_block(&stands, root, kind), 0);
        }
    }
}

static void t_lane_0(ctest_t *test) {
    seen_lane(test, 0);
}

static void t_lane_1(ctest_t *test) {
    seen_lane(test, 1);
}

static void t_lane_2(ctest_t *test) {
    seen_lane(test, 2);
}

static void t_lane_3(ctest_t *test) {
    seen_lane(test, 3);
}

static void t_lane_4(ctest_t *test) {
    seen_lane(test, 4);
}

static void t_lane_5(ctest_t *test) {
    seen_lane(test, 5);
}

static void t_lane_6(ctest_t *test) {
    seen_lane(test, 6);
}

static void t_lane_7(ctest_t *test) {
    seen_lane(test, 7);
}

static void t_lane_8(ctest_t *test) {
    seen_lane(test, 8);
}

static void t_lane_9(ctest_t *test) {
    seen_lane(test, 9);
}

static void t_lane_10(ctest_t *test) {
    seen_lane(test, 10);
}

static void t_lane_11(ctest_t *test) {
    seen_lane(test, 11);
}

CTEST_SUITE("clubd_screens_seen", {"lane_0", t_lane_0}, {"lane_1", t_lane_1}, {"lane_2", t_lane_2}, {"lane_3", t_lane_3},
            {"lane_4", t_lane_4}, {"lane_5", t_lane_5}, {"lane_6", t_lane_6}, {"lane_7", t_lane_7},
            {"lane_8", t_lane_8}, {"lane_9", t_lane_9}, {"lane_10", t_lane_10}, {"lane_11", t_lane_11})
