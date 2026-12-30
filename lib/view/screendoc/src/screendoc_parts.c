#include "lib/view/screendoc/src/screendoc_internal.h"

enum { PARTS_ID_MAX = 48 };

const screendoc_kind *screendoc_kind_of(const json_value_t *part) {
    core_str_t name = screendoc_text(screendoc_get(part, "component"));
    for (uint32_t index = 0; index < screendoc_kind_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(screendoc_kinds[index].name))) return &screendoc_kinds[index];
    }
    return NULL;
}

static void parts_add(screendoc_judge *judge, const json_value_t *value) {
    screendoc *doc = judge->doc;
    core_str_t name = screendoc_text(screendoc_get(value, "id"));
    screendoc_where where = {.what = "part", .name = name};
    if (json_type(value) != JSON_OBJECT) {
        screendoc_say(judge, screendoc_at("components"), "holds something that is no part. A part is {\"id\":\"...\",\"component\":\"...\"}.");
        return;
    }
    if (!screendoc_name_sound(name, PARTS_ID_MAX)) {
        screendoc_say(judge, where, "needs an id of at most 48 small letters, digits and _, a letter first. It holds no __ and does not end in _.");
        return;
    }
    if (screendoc_part_named(doc, name) < doc->part_count) {
        screendoc_say(judge, where, "is there twice.");
        return;
    }
    doc->parts[doc->part_count] = (screendoc_part){.value = value, .name = name};
    doc->part_count++;
}

static void parts_needed(const screendoc_spot *spot, const screendoc_kind *kind) {
    for (uint32_t index = 0; index < kind->setting_count; index++) {
        const screendoc_setting *setting = &kind->settings[index];
        if (!setting->needed || screendoc_get(spot->part->value, setting->name) != NULL) continue;
        screendoc_reason reason = {.before = "needs ", .given = core_str_from_cstr(setting->name), .after = "."};
        if (setting->kind == SCREENDOC_CHOICE) {
            reason.after = ". Possible: ";
            reason.names = screendoc_names_text(setting->choices, setting->choice_count);
        }
        screendoc_refuse(spot->judge, spot->where, &reason);
    }
}

static void parts_catalog(const screendoc_spot *spot, const screendoc_kind *kind) {
    const json_value_t *given = screendoc_get(spot->part->value, "@catalogId");
    if (kind->catalog == NULL) {
        if (given != NULL) screendoc_say(spot->judge, spot->where, "takes no \"@catalogId\".");
        return;
    }
    if (core_str_eq(screendoc_text(given), core_str_from_cstr(kind->catalog))) return;
    screendoc_reason reason = {.before = "needs \"@catalogId\": ", .after = "", .more = kind->catalog};
    screendoc_refuse(spot->judge, spot->where, &reason);
}

static bool parts_hides(const json_value_t *part, const json_value_t *given) {
    bool hidden = false;
    if (json_len(given) != 1 || !json_get_bool(screendoc_get(given, "hidden"), &hidden) || !hidden) return false;
    return screendoc_is(part, "Text") && json_type(screendoc_get(part, "text")) == JSON_STRING;
}

static void parts_label(const screendoc_spot *spot, const json_value_t *given) {
    static const char *const keys[] = {"label", "description"};
    enum { KEYS = sizeof keys / sizeof *keys };
    if (parts_hides(spot->part->value, given)) return;
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(keys, KEYS))) return;
    for (uint32_t index = 0; index < KEYS; index++) {
        const json_value_t *words = screendoc_get(given, keys[index]);
        if (words != NULL) screendoc_words(spot, words);
    }
}

static const screendoc_setting *parts_setting(const screendoc_kind *kind, core_str_t name) {
    for (uint32_t index = 0; index < kind->setting_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(kind->settings[index].name))) return &kind->settings[index];
    }
    return NULL;
}

static void parts_one(screendoc_spot *spot, const screendoc_kind *kind, core_str_t name, const json_value_t *given) {
    const screendoc_setting *setting = parts_setting(kind, name);
    bool button = screendoc_is(spot->part->value, "Button");
    spot->where.setting = name;
    if (core_str_eq(name, core_str_from_cstr("juiBusyOnPress")) && button) return;
    if (core_str_eq(name, core_str_from_cstr("@accessibility"))) {
        parts_label(spot, given);
    } else if (core_str_eq(name, core_str_from_cstr("@checks")) && button) {
        screendoc_checks_judge(spot, given);
    } else if (setting != NULL) {
        screendoc_setting_judge(spot, setting, given);
    } else {
        screendoc_refuse(spot->judge, spot->where,
                         &(screendoc_reason){.before = "is not known here. Possible: ", .after = "", .names = screendoc_names_settings(kind)});
    }
}

static void parts_settings(screendoc_spot *spot, const screendoc_kind *kind) {
    static const char *const frame[] = {"id", "component", "@catalogId", "juiVerbatim"};
    enum { FRAME_OF_TEXT = sizeof frame / sizeof *frame, FRAME_OF_OTHERS = FRAME_OF_TEXT - 1 };
    screendoc_names framed = screendoc_names_text(frame, screendoc_is(spot->part->value, "Text") ? FRAME_OF_TEXT : FRAME_OF_OTHERS);
    const json_value_t *value = spot->part->value;
    for (size_t index = 0; index < json_len(value); index++) {
        core_str_t name = json_key_at(value, index);
        if (!screendoc_names_have(&framed, name)) parts_one(spot, kind, name, json_at(value, index));
    }
}

static bool parts_root(const screendoc_spot *spot) {
    if (screendoc_is(spot->part->value, "Series")) {
        screendoc_say(spot->judge, spot->where, "stands only in the children of a BarChart, never as the root.");
        return false;
    }
    if (screendoc_is(spot->part->value, "CalendarEntry")) {
        screendoc_say(spot->judge, spot->where, "stands only in the children of a Calendar, never as the root.");
        return false;
    }
    return true;
}

static void parts_judge(screendoc_judge *judge, const screendoc_part *part) {
    const screendoc_kind *kind = screendoc_kind_of(part->value);
    screendoc_spot spot = {.judge = judge, .part = part, .where = {.what = "part", .name = part->name}};
    if (kind == NULL) {
        core_str_t name = screendoc_text(screendoc_get(part->value, "component"));
        if (name.ptr == NULL) name = core_str_from_cstr("");
        screendoc_reason reason = {.before = "", .given = name, .after = " cannot be used. Possible parts: ", .names = screendoc_names_kinds()};
        screendoc_refuse(judge, spot.where, &reason);
        return;
    }
    if (part->depth == 1 && !parts_root(&spot)) return;
    parts_catalog(&spot, kind);
    parts_needed(&spot, kind);
    screendoc_verbatim(&spot);
    screendoc_press_busy(&spot);
    parts_settings(&spot, kind);
    if (screendoc_get(part->value, "value") != NULL &&
        (screendoc_is(part->value, "Series") || screendoc_is(part->value, "PieChart"))) screendoc_whole_judge(&spot);
}

static void parts_left(screendoc_judge *judge) {
    bool sound = judge->reason_count == 0;
    for (uint32_t index = 0; sound && index < judge->doc->part_count; index++) {
        const screendoc_part *part = &judge->doc->parts[index];
        if (part->placed) continue;
        screendoc_say(judge, (screendoc_where){.what = "part", .name = part->name},
                      "stands nowhere. Put its id into the children of another part, or leave it out.");
    }
}

void screendoc_parts(screendoc_judge *judge, const json_value_t *list) {
    screendoc *doc = judge->doc;
    if (json_type(list) != JSON_ARRAY || json_len(list) > SCREENDOC_PARTS_MAX) {
        screendoc_say(judge, screendoc_at("components"), "must be a list of at most 160 parts.");
        return;
    }
    for (size_t index = 0; index < json_len(list); index++) parts_add(judge, json_at(list, index));
    uint32_t root = screendoc_part_named(doc, core_str_from_cstr("root"));
    if (root == doc->part_count) {
        screendoc_say(judge, screendoc_at("root"), "is missing. One part must have the id \"root\"; it holds all others.");
        return;
    }
    doc->parts[root].placed = true;
    doc->parts[root].depth = 1;
    doc->order[0] = root;
    judge->placed = 1;
    for (uint32_t next = 0; next < judge->placed; next++) parts_judge(judge, &doc->parts[doc->order[next]]);
    parts_left(judge);
    if (judge->reason_count == 0) screendoc_buttons(judge);
}
