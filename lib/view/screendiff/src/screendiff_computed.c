#include "lib/view/screendiff/src/screendiff_internal.h"

enum { COMPUTED_LEAVES = 64 };

typedef struct computed_leaf {
    diff_pair pair;
    core_str_t key;
} computed_leaf;

typedef struct computed_leaves {
    computed_leaf *rows;
    uint32_t count;
    uint32_t unnamed;
} computed_leaves;

static const char computed_code[] = "$ { } ( ) : @";

static bool computed_plain(core_str_t text) {
    core_str_t rest = core_str_from_cstr(computed_code);
    core_str_t sign = {0};
    bool more = true;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr(" "), &sign, &rest);
        if (core_str_find(text, sign) != CORE_NPOS) return false;
    }
    return text.len > 0;
}

static void computed_push(diff_work *work, computed_leaves *leaves, const computed_leaf *leaf) {
    if (diff_same(work, &leaf->pair)) return;
    if (leaves->count == COMPUTED_LEAVES) {
        leaves->unnamed++;
        return;
    }
    leaves->rows[leaves->count] = *leaf;
    leaves->count++;
}

static void computed_side(diff_work *work, computed_leaves *leaves, const computed_leaf *leaf, bool gone) {
    const json_value_t *from = gone ? leaf->pair.before : leaf->pair.after;
    bool named = json_type(from) == JSON_OBJECT;
    for (size_t left = json_len(from); left > 0; left--) {
        size_t index = left - 1;
        core_str_t key = named ? json_key_at(from, index) : leaf->key;
        computed_leaf one = {.key = key, .pair = {.before = json_at(leaf->pair.before, index), .after = json_at(leaf->pair.after, index)}};
        if (named) one.pair = (diff_pair){.before = json_obj_get(leaf->pair.before, key), .after = json_obj_get(leaf->pair.after, key)};
        if (!gone || one.pair.after == NULL) computed_push(work, leaves, &one);
    }
}

static bool computed_open(diff_work *work, computed_leaves *leaves, const computed_leaf *leaf) {
    json_type_t type = json_type(leaf->pair.after);
    if (type != json_type(leaf->pair.before) || (type != JSON_OBJECT && type != JSON_ARRAY)) return false;
    computed_side(work, leaves, leaf, true);
    computed_side(work, leaves, leaf, false);
    return true;
}

static void computed_leaf_told(diff_work *work, computed_leaves *leaves, const computed_leaf *leaf) {
    diff_said said = diff_middle(diff_string(leaf->pair.after), diff_string(leaf->pair.before), true);
    if (core_str_eq(leaf->key, core_str_from_cstr("@path")) && said.now.len > 0 && said.was.len > 0) {
        said = (diff_said){.now = diff_spaced(work, said.now), .was = diff_spaced(work, said.was)};
        diff_say(work, "Words from the data changed: they come from \"~n\" now, before from \"~w\".", &said);
    } else if (computed_plain(said.now) && computed_plain(said.was)) {
        diff_say(work, "Words made from the data changed: \"~w\" becomes \"~n\".", &said);
    } else {
        leaves->unnamed++;
    }
}

static void computed_rest(diff_work *work, uint32_t unnamed) {
    core_buf_t out;
    if (unnamed == 0) return;
    if (unnamed == 1 || !diff_room(work, &out)) {
        diff_say(work, "Words made from the data changed: ~p.", &(diff_said){0});
        return;
    }
    core_buf_put_u64(&out, unnamed);
    diff_say(work, "Words made from the data changed at ~n places: ~p.", &(diff_said){.now = core_buf_str(&out)});
}

void diff_computed(diff_work *work, const diff_pair *text) {
    computed_leaves leaves = {.rows = core_arena_alloc(work->arena, sizeof(computed_leaf) * COMPUTED_LEAVES, _Alignof(computed_leaf))};
    const computed_leaf whole = {.pair = *text};
    if (leaves.rows == NULL) leaves.unnamed = 1;
    else computed_push(work, &leaves, &whole);
    while (leaves.count > 0) {
        const computed_leaf leaf = leaves.rows[leaves.count - 1];
        leaves.count--;
        if (!computed_open(work, &leaves, &leaf)) computed_leaf_told(work, &leaves, &leaf);
    }
    computed_rest(work, leaves.unnamed);
}

static void computed_member(diff_work *work, const diff_pair *part, const char *key) {
    const diff_pair text = diff_member(part, key);
    const diff_work kept = *work;
    size_t mark = core_arena_mark(work->arena);
    if (diff_same(work, &text)) return;
    if (json_type(text.before) == JSON_STRING && json_type(text.after) == JSON_STRING) {
        const diff_said said = diff_middle(diff_string(text.after), diff_string(text.before), false);
        diff_say(work, "The words \"~w\" become \"~n\".", &said);
        return;
    }
    work->about = (core_str_t){0};
    work->small = diff_text(part->after, "id");
    work->noun = "a text";
    diff_computed(work, &text);
    work->about = kept.about;
    work->small = kept.small;
    work->noun = kept.noun;
    work->full = work->full || !core_arena_reset_to(work->arena, mark);
}

void diff_words(diff_work *work, const diff_pair *part) {
    const json_value_t *stands = part->after == NULL ? part->before : part->after;
    const diff_said said = {.now = diff_text(stands, "text")};
    uint32_t before = work->found->count;
    if (diff_is_told(work, stands)) return;
    if (part->before != NULL && part->after != NULL) {
        computed_member(work, part, "text");
        computed_member(work, part, "label");
    } else if (said.now.len > 0) {
        diff_say(work, part->after == NULL ? "The words \"~n\" are gone." : "The words \"~n\" are new.", &said);
    }
    if (work->found->count > before) diff_mark_told(work, stands);
}
