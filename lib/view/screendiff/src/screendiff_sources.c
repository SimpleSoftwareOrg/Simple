#include "lib/view/screendiff/src/screendiff_internal.h"

static const diff_row source_rows[] = {
    {"read", "\"~a\" comes from ~n now, before from ~w.", NULL, NULL},
    {"rows", "Of \"~a\" at most ~n are shown, before ~w.", "Of \"~a\" at most ~n are shown now.", "Of \"~a\" all are shown now, before at most ~w."}};

static const diff_row source_calm = {"calm", "When there is nothing, \"~a\" says \"~n\", before \"~w\".",
                                     "When there is nothing, \"~a\" says \"~n\", before nothing.",
                                     "When there is nothing, \"~a\" says nothing now, before \"~w\"."};

static const diff_row source_given = {NULL, "\"~a\" is read with ~k ~n, before ~w.", "\"~a\" is read with ~k ~n, before without it.",
                                      "\"~a\" is read without ~k now, before ~w."};
static const diff_row source_limit = {"limit", "\"~a\" shows up to ~n, before ~w.", "\"~a\" shows up to ~n now, before it had no limit of its own.",
                                      "\"~a\" has no limit of its own now, before up to ~w."};

static void source_about(diff_work *work, const json_value_t *source) {
    core_str_t name = diff_text(diff_get(source, "words"), "name");
    work->about = name.len > 0 ? name : diff_spaced(work, diff_text(source, "name"));
}

static void source_arguments(diff_work *work, const diff_pair *arguments, bool gone) {
    const json_value_t *from = gone ? arguments->before : arguments->after;
    for (size_t index = 0; index < json_len(from); index++) {
        core_str_t key = json_key_at(from, index);
        const diff_pair one = {.before = json_obj_get(arguments->before, key), .after = json_obj_get(arguments->after, key)};
        const diff_row *row = core_str_eq(key, core_str_from_cstr(source_limit.key)) ? &source_limit : &source_given;
        const char *form = row->both;
        if ((gone && one.after != NULL) || diff_same(work, &one)) continue;
        if (one.before == NULL) form = row->set;
        if (one.after == NULL) form = row->gone;
        diff_say(work, form, &(diff_said){.now = diff_value(work, one.after), .was = diff_value(work, one.before), .key = diff_spaced(work, key)});
    }
}

static void source_stands(diff_work *work, const diff_pair *pair) {
    static const diff_rows rows = {.rows = source_rows, .count = sizeof source_rows / sizeof source_rows[0], .told = "name arguments words",
                                   .other = "How \"~a\" is read changed: ~k."};
    const diff_pair arguments = diff_member(pair, "arguments");
    diff_fields(work, &rows, pair);
    source_arguments(work, &arguments, false);
    source_arguments(work, &arguments, true);
}

static void source_words(diff_work *work, const diff_pair *words, bool gone) {
    const json_value_t *from = gone ? words->before : words->after;
    for (size_t index = 0; index < json_len(from); index++) {
        core_str_t key = json_key_at(from, index);
        const diff_pair one = {.before = json_obj_get(words->before, key), .after = json_obj_get(words->after, key)};
        bool calm = core_str_eq(key, core_str_from_cstr(source_calm.key));
        bool plain = json_type(json_at(from, index)) == JSON_STRING;
        if ((gone && one.after != NULL) || diff_same(work, &one)) continue;
        if (calm && plain) diff_tell(work, &source_calm, &one);
        else if (!plain) diff_say(work, "The sentences of \"~a\" changed: ~k.", &(diff_said){.key = diff_spaced(work, key)});
        else diff_say(work, "The words for \"~k\" of \"~a\" are \"~n\", before \"~w\".",
                      &(diff_said){.now = diff_value(work, one.after), .was = diff_value(work, one.before), .key = diff_spaced(work, key)});
    }
}

static void sources_new(diff_work *work, const diff_pair *lists) {
    for (size_t index = 0; index < json_len(lists->after); index++) {
        const json_value_t *after = json_at(lists->after, index);
        const diff_pair one = {.before = diff_named(lists->before, "name", diff_text(after, "name")), .after = after};
        source_about(work, after);
        if (one.before != NULL) source_stands(work, &one);
        else diff_say(work, "It also shows \"~a\" now (~n).", &(diff_said){.now = diff_text(after, "read")});
    }
}

static void sources_words(diff_work *work, const diff_pair *lists) {
    for (size_t index = 0; index < json_len(lists->after); index++) {
        const json_value_t *after = json_at(lists->after, index);
        const diff_pair one = {.before = diff_named(lists->before, "name", diff_text(after, "name")), .after = after};
        const diff_pair words = diff_member(&one, "words");
        if (one.before == NULL) continue;
        source_about(work, after);
        source_words(work, &words, false);
        source_words(work, &words, true);
    }
}

void diff_sources(diff_work *work, const diff_pair *pair) {
    const diff_pair lists = diff_member(pair, "sources");
    sources_new(work, &lists);
    for (size_t index = 0; index < json_len(lists.before); index++) {
        const json_value_t *before = json_at(lists.before, index);
        if (diff_named(lists.after, "name", diff_text(before, "name")) != NULL) continue;
        source_about(work, before);
        diff_say(work, "It no longer shows \"~a\" (~w).", &(diff_said){.was = diff_text(before, "read")});
    }
    diff_order(work, "It reads the same in another order now.", "name", &lists);
    sources_words(work, &lists);
}
