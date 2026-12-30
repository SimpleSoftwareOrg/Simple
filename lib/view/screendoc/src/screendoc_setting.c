#include "lib/base/core/narrow.h"
#include "lib/view/screendoc/src/screendoc_internal.h"

static const char *const setting_template[] = {"path", "componentId"};

static void setting_choice(const screendoc_spot *spot, const screendoc_setting *setting, const json_value_t *given) {
    screendoc_names choices = screendoc_names_text(setting->choices, setting->choice_count);
    if (json_type(given) == JSON_STRING && screendoc_names_have(&choices, screendoc_text(given))) return;
    if (setting->computed && screendoc_get(given, "@call") != NULL) {
        screendoc_chosen(spot, setting, given);
        return;
    }
    if (setting->bound && screendoc_get(given, "@path") != NULL) {
        screendoc_words(spot, given);
        return;
    }
    screendoc_refuse(spot->judge, spot->where,
                     &(screendoc_reason){.before = "is chosen by name in the screen, never taken from the data. Possible: ", .after = "", .names = choices});
}

static void setting_icon(const screendoc_spot *spot, const json_value_t *given) {
    screendoc_names icons = screendoc_names_text(screendoc_icons, screendoc_icon_count);
    if (json_type(given) != JSON_STRING) {
        screendoc_say(spot->judge, spot->where,
                      "is chosen by name in the screen, not from the data. For a mark that changes, make one short list for each mark.");
        return;
    }
    if (screendoc_names_have(&icons, screendoc_text(given))) return;
    screendoc_reason reason = {.before = "there is no icon ", .given = screendoc_text(given), .after = ".", .names = icons, .close = true};
    screendoc_refuse(spot->judge, spot->where, &reason);
}

static bool setting_refused(const screendoc_spot *spot, core_str_t name, const char *why) {
    screendoc_reason reason = {.before = "", .given = name, .after = why};
    if (name.ptr == NULL) reason.given = core_str_from_cstr("");
    screendoc_refuse(spot->judge, spot->where, &reason);
    return false;
}

static bool setting_free(const screendoc_spot *spot, core_str_t name, uint32_t index) {
    const screendoc *doc = spot->judge->doc;
    if (name.ptr == NULL || index == doc->part_count) return setting_refused(spot, name, " is not a part of this screen.");
    if (doc->parts[index].placed) return setting_refused(spot, name, " already stands somewhere else. A part has one place.");
    if (spot->part->depth < SCREENDOC_DEPTH_MAX) return true;
    screendoc_say(spot->judge, spot->where, "is nested deeper than 16 parts.");
    return false;
}

static uint32_t setting_number_of(const screendoc *doc, const screendoc_part *part) {
    return screendoc_part_named(doc, part->name) + 1;
}

static bool setting_series(const screendoc_spot *spot, core_str_t name, uint32_t index) {
    bool chart = screendoc_is(spot->part->value, "BarChart");
    bool series = screendoc_is(spot->judge->doc->parts[index].value, "Series");
    if (chart && !series) return setting_refused(spot, name, " is not a Series. BarChart.children only holds Series parts.");
    if (!chart && series) return setting_refused(spot, name, " is a Series. A Series stands only in the children of a BarChart.");
    return true;
}

static bool setting_calendar_entry(const screendoc_spot *spot, core_str_t name, uint32_t index) {
    const screendoc *doc = spot->judge->doc;
    bool parent_calendar = screendoc_is(spot->part->value, "Calendar");
    bool child_entry = screendoc_is(doc->parts[index].value, "CalendarEntry");
    if (parent_calendar && !child_entry) {
        return setting_refused(spot, name, " is not a CalendarEntry. Calendar.children only holds CalendarEntry parts.");
    }
    if (!parent_calendar && child_entry) {
        return setting_refused(spot, name, " is a CalendarEntry. A CalendarEntry stands only in the children of a Calendar.");
    }
    return true;
}

static bool setting_fits(const screendoc_spot *spot, core_str_t name, uint32_t index) {
    return setting_free(spot, name, index) && setting_calendar_entry(spot, name, index) && setting_series(spot, name, index);
}

void screendoc_place(const screendoc_spot *spot, const json_value_t *given, const screendoc_column *under) {
    screendoc_judge *judge = spot->judge;
    core_str_t name = screendoc_text(given);
    uint32_t index = screendoc_part_named(judge->doc, name);
    uint8_t above = 0;
    if (!setting_fits(spot, name, index)) return;
    if (!core_narrow_u8(setting_number_of(judge->doc, spot->part), &above) || above > SCREENDOC_PARTS_MAX) return;
    screendoc_part *part = &judge->doc->parts[index];
    part->placed = true;
    part->depth = spot->part->depth + 1;
    part->above = above;
    part->button = screendoc_is(spot->part->value, "Button") ? setting_number_of(judge->doc, spot->part) : spot->part->button;
    part->table = under == NULL ? spot->part->table : under->table;
    part->shape = under == NULL ? spot->part->shape : under->shape;
    part->scope = under == NULL ? spot->part->scope : under->scope;
    part->source = under == NULL ? spot->part->source : under->source;
    judge->doc->order[judge->placed] = index;
    judge->placed++;
}

static void setting_from_data(const screendoc_spot *spot, const json_value_t *given) {
    if (!screendoc_only(spot->judge, spot->where, given, screendoc_names_text(setting_template, sizeof setting_template / sizeof *setting_template))) return;
    screendoc_column column = screendoc_column_named(spot, screendoc_text(screendoc_get(given, "path")));
    if (!column.known) return;
    if (!column.list) {
        screendoc_say(spot->judge, spot->where, "needs the path of a list. This path is a single value.");
        return;
    }
    screendoc_place(spot, screendoc_get(given, "componentId"), &column);
}

static void setting_children(const screendoc_spot *spot, const json_value_t *given) {
    bool series = json_type(given) == JSON_ARRAY && json_len(given) >= 1 && json_len(given) <= SCREENDOC_SERIES_MAX;
    if (screendoc_is(spot->part->value, "BarChart") && !series) {
        screendoc_say(spot->judge, spot->where, "is a written list of 1 to 5 ids of Series parts.");
        return;
    }
    if (json_type(given) == JSON_OBJECT) {
        setting_from_data(spot, given);
        return;
    }
    if (screendoc_is(spot->part->value, "Calendar")) {
        screendoc_say(spot->judge, spot->where, "must be {\"path\":\"...\",\"componentId\":\"...\"} of a list of CalendarEntry parts.");
        return;
    }
    if (json_type(given) != JSON_ARRAY || json_len(given) > SCREENDOC_LISTED_MAX) {
        screendoc_say(spot->judge, spot->where, "is a list of at most 24 ids, or {\"path\":\"...\",\"componentId\":\"...\"}.");
        return;
    }
    for (size_t index = 0; index < json_len(given); index++) screendoc_place(spot, json_at(given, index), NULL);
}

static void setting_number(const screendoc_spot *spot, const screendoc_setting *setting, const json_value_t *given) {
    if (screendoc_within(given, setting->least, setting->most)) return;
    screendoc_refuse_range(spot->judge, spot->where, setting->least, setting->most);
}

static void setting_flag(const screendoc_spot *spot, const json_value_t *given) {
    bool is_on = false;
    if (json_get_bool(given, &is_on) && is_on) return;
    screendoc_say(spot->judge, spot->where, "is written true in the screen, or left out.");
}

static void setting_child(const screendoc_spot *spot, const json_value_t *given) {
    screendoc_place(spot, given, NULL);
}

static void (*const setting_judges[])(const screendoc_spot *, const json_value_t *) = {
    [SCREENDOC_WORDS] = screendoc_words,
    [SCREENDOC_PICTURE] = screendoc_picture,
    [SCREENDOC_ICON] = setting_icon,
    [SCREENDOC_CHILD] = setting_child,
    [SCREENDOC_CHILDREN] = setting_children,
    [SCREENDOC_PRESS] = screendoc_press_judge,
    [SCREENDOC_FLAG] = setting_flag,
    [SCREENDOC_DAY] = screendoc_day,
    [SCREENDOC_SHOWN] = screendoc_shown_when,
    [SCREENDOC_FIELD] = screendoc_field_judge,
    [SCREENDOC_FAULT] = screendoc_fault_judge,
    [SCREENDOC_WRITTEN] = screendoc_written_judge,
    [SCREENDOC_ROWS] = screendoc_rows_judge,
    [SCREENDOC_POINT] = screendoc_point_judge,
    [SCREENDOC_AMOUNT] = screendoc_amount_judge,
    [SCREENDOC_STATE] = screendoc_known_judge,
};

void screendoc_setting_judge(const screendoc_spot *spot, const screendoc_setting *setting, const json_value_t *given) {
    if (setting->kind == SCREENDOC_CHOICE) {
        setting_choice(spot, setting, given);
    } else if (setting->kind == SCREENDOC_NUMBER) {
        setting_number(spot, setting, given);
    } else {
        setting_judges[setting->kind](spot, given);
    }
}
