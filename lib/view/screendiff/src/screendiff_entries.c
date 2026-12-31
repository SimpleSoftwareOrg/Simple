#include "lib/view/screendiff/src/screendiff_internal.h"

typedef struct entries_match {
    uint8_t before[SCREENDIFF_ENTRIES];
    uint8_t after[SCREENDIFF_ENTRIES];
    bool stays[SCREENDIFF_ENTRIES];
} entries_match;

typedef struct entries_width_words {
    const char *name;
    const char *words;
} entries_width_words;

static const diff_row entries_rows[] = {
    {"title", "\"~a\" is called \"~n\" on this page, before \"~w\".", "\"~a\" is called \"~n\" on this page, before by its own name.",
     "\"~a\" is called by its own name again, before \"~w\"."},
    {"self_titled", NULL, "\"~a\" writes its heading itself now.", "\"~a\" gets its heading from the page now."},
    {"counts", NULL, "\"~a\" shows how many there are now.", "\"~a\" no longer shows how many there are."}};

static const char *const entries_places[SCREENDIFF_ENTRIES] = {"first",   "second", "third", "fourth", "fifth",    "sixth",
                                                               "seventh", "eighth", "ninth", "tenth",  "eleventh", "twelfth"};

static uint32_t entries_count(const json_value_t *list) {
    size_t count = json_len(list);
    return count < SCREENDIFF_ENTRIES ? count & UINT8_MAX : SCREENDIFF_ENTRIES;
}

static core_str_t entries_name(const json_value_t *list, uint32_t index) {
    return diff_text(json_at(list, index), "block");
}

static void entries_pair(const diff_pair *pair, entries_match *match) {
    uint32_t before = entries_count(pair->before);
    uint32_t after = entries_count(pair->after);
    for (uint32_t index = 0; index < after; index++) {
        for (uint32_t place = 0; place < before && match->after[index] == 0; place++) {
            if (match->before[place] != 0 || !core_str_eq(entries_name(pair->after, index), entries_name(pair->before, place))) continue;
            match->after[index] = core_at_most_u8(place + 1, SCREENDIFF_ENTRIES);
            match->before[place] = core_at_most_u8(index + 1, SCREENDIFF_ENTRIES);
        }
    }
}

static uint32_t entries_longest(const entries_match *match, const uint8_t *lengths, uint32_t from, uint32_t above) {
    uint32_t best = SCREENDIFF_ENTRIES;
    for (uint32_t index = from; index < SCREENDIFF_ENTRIES; index++) {
        if (match->after[index] <= above) continue;
        if (best == SCREENDIFF_ENTRIES || lengths[index] >= lengths[best]) best = index;
    }
    return best;
}

static void entries_order(entries_match *match) {
    uint8_t lengths[SCREENDIFF_ENTRIES] = {0};
    for (uint32_t index = SCREENDIFF_ENTRIES; index > 0; index--) {
        uint32_t next = entries_longest(match, lengths, index, match->after[index - 1]);
        lengths[index - 1] = core_at_most_u8(next == SCREENDIFF_ENTRIES ? 1U : lengths[next] + 1U, SCREENDIFF_ENTRIES);
    }
    uint32_t next = entries_longest(match, lengths, 0, 0);
    while (next < SCREENDIFF_ENTRIES) {
        match->stays[next] = true;
        next = entries_longest(match, lengths, next + 1, match->after[next]);
    }
}

static void entries_about(diff_work *work, core_str_t name) {
    work->name = name;
    work->about = diff_title(work, &(screendiff_name){.name = name, .kind = SCREENDIFF_OF_BLOCK});
}

static void entries_mark(diff_work *work, uint32_t index, screendiff_sort sort) {
    if (work->found->entries[index] < sort) work->found->entries[index] = sort & UINT8_MAX;
}

static void entries_new(diff_work *work, const diff_pair *pair, uint32_t index) {
    const char *form = "\"~a\" is new on the page, as the ~n block.";
    if (index + 1 == entries_count(pair->after)) form = "\"~a\" is new on the page, at the end.";
    if (index == 0) form = "\"~a\" is new on the page, at the top.";
    entries_about(work, entries_name(pair->after, index));
    entries_mark(work, index, SCREENDIFF_ADDED);
    diff_say(work, form, &(diff_said){.now = core_str_from_cstr(entries_places[index])});
}

static uint32_t entries_stay_above(const entries_match *match, uint32_t limit, bool later) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < SCREENDIFF_ENTRIES; index++) {
        if (match->stays[index] && (later ? index : match->after[index] - 1U) < limit) count++;
    }
    return count;
}

static bool entries_stand_once(const json_value_t *list, core_str_t name) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < entries_count(list); index++) count += core_str_eq(entries_name(list, index), name) ? 1 : 0;
    return count == 1;
}

static bool entries_beside(const diff_pair *pair, const entries_match *match, uint32_t index, core_str_t *name) {
    bool down = entries_stay_above(match, index, true) > entries_stay_above(match, match->after[index] - 1U, false);
    for (uint32_t step = 1; step <= (down ? index : SCREENDIFF_ENTRIES - 1U - index); step++) {
        uint32_t other = down ? index - step : index + step;
        if (match->after[other] == 0 || (match->after[other] > match->after[index]) != down) continue;
        *name = entries_name(pair->after, other);
        if (entries_stand_once(pair->after, *name)) return down;
    }
    *name = (core_str_t){0};
    return down;
}

static void entries_moved_beside(diff_work *work, const diff_pair *pair, const entries_match *match, uint32_t index) {
    core_str_t name = {0};
    bool down = entries_beside(pair, match, index, &name);
    const char *form = down ? "\"~a\" stands after \"~n\" now." : "\"~a\" stands before \"~n\" now.";
    if (name.len == 0) form = down ? "\"~a\" stands further down among the others now." : "\"~a\" stands further up among the others now.";
    diff_say(work, form, &(diff_said){.now = diff_title(work, &(screendiff_name){.name = name, .kind = SCREENDIFF_OF_BLOCK})});
}

static void entries_moved(diff_work *work, const diff_pair *pair, const entries_match *match, uint32_t index) {
    uint32_t was = match->after[index] - 1U;
    const diff_said said = {.now = core_str_from_cstr(entries_places[index]), .was = core_str_from_cstr(entries_places[was])};
    bool counted = entries_stay_above(match, was, false) == was;
    const char *form = counted && entries_stay_above(match, index, true) == index ? "\"~a\" moves to ~n place (was ~w)." : NULL;
    if (index + 1 == entries_count(pair->after)) form = counted ? "\"~a\" moves to the end (was ~w)." : "\"~a\" moves to the end.";
    if (index == 0) form = counted ? "\"~a\" moves to the top (was ~w)." : "\"~a\" moves to the top.";
    entries_mark(work, index, SCREENDIFF_MOVED);
    if (form != NULL) diff_say(work, form, &said);
    else entries_moved_beside(work, pair, match, index);
}

static core_str_t entries_width(const json_value_t *entry) {
    static const entries_width_words widths[] = {
        {"full", "the full width"}, {"half", "half the width"}, {"third", "a third of the width"}, {"broad", "a broad place"}};
    core_str_t width = diff_text(entry, "width");
    for (uint32_t index = 0; index < sizeof widths / sizeof widths[0]; index++) {
        if (core_str_eq(width, core_str_from_cstr(widths[index].name))) return core_str_from_cstr(widths[index].words);
    }
    return width.len > 0 ? width : core_str_from_cstr("its usual width");
}

static void entries_settings(diff_work *work, const diff_pair *settings, bool gone) {
    const json_value_t *from = gone ? settings->before : settings->after;
    for (size_t index = 0; index < json_len(from); index++) {
        core_str_t key = json_key_at(from, index);
        const diff_pair one = {.before = json_obj_get(settings->before, key), .after = json_obj_get(settings->after, key)};
        const char *form = "\"~a\": ~k is ~n, before ~w.";
        if ((gone && one.after != NULL) || diff_same(work, &one)) continue;
        if (one.before == NULL) form = "\"~a\": ~k is ~n, before its usual value.";
        if (one.after == NULL) form = "\"~a\": ~k has its usual value again, before ~w.";
        core_str_t title = diff_title(work, &(screendiff_name){.name = work->name, .key = key, .kind = SCREENDIFF_OF_SETTING});
        diff_say(work, form, &(diff_said){.now = diff_value(work, one.after), .was = diff_value(work, one.before), .key = title});
    }
}

static void entries_changed(diff_work *work, const diff_pair *pair, uint32_t index) {
    static const diff_rows rows = {.rows = entries_rows, .count = sizeof entries_rows / sizeof entries_rows[0], .told = "block width settings",
                                   .other = "Something of \"~a\" changed that has no words here yet: ~k."};
    const diff_pair settings = diff_member(pair, "settings");
    const diff_said width = {.now = entries_width(pair->after), .was = entries_width(pair->before)};
    uint32_t before = work->found->count;
    diff_fields(work, &rows, pair);
    if (!core_str_eq(width.now, width.was)) diff_say(work, "\"~a\" gets ~n, before ~w.", &width);
    entries_settings(work, &settings, false);
    entries_settings(work, &settings, true);
    if (work->found->count > before) entries_mark(work, index, SCREENDIFF_CHANGED);
}

static void entries_stands(diff_work *work, const diff_pair *pair, const entries_match *match, uint32_t index) {
    uint32_t was = match->after[index] - 1U;
    const diff_pair one = {.before = json_at(pair->before, was), .after = json_at(pair->after, index)};
    entries_about(work, entries_name(pair->after, index));
    if (!match->stays[index]) entries_moved(work, pair, match, index);
    entries_changed(work, &one, index);
}

void diff_entries_gone(diff_work *work, const diff_pair *pair) {
    entries_match match = {0};
    entries_pair(pair, &match);
    for (uint32_t index = 0; index < entries_count(pair->before); index++) {
        if (match.before[index] != 0) continue;
        entries_about(work, entries_name(pair->before, index));
        diff_say(work, "\"~a\" is no longer on the page (was ~w).", &(diff_said){.was = core_str_from_cstr(entries_places[index])});
    }
    work->name = (core_str_t){0};
}

void diff_entries(diff_work *work, const diff_pair *pair) {
    entries_match match = {0};
    entries_pair(pair, &match);
    entries_order(&match);
    for (uint32_t index = 0; index < entries_count(pair->after); index++) {
        if (match.after[index] == 0) entries_new(work, pair, index);
        else entries_stands(work, pair, &match, index);
    }
    work->name = (core_str_t){0};
}
