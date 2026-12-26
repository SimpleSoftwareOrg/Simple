#include "lib/view/screendoc/src/screendoc_internal.h"
#include "lib/view/screentext/screentext.h"

static const char *const about_document[] = {"surfaceId", "catalogId", "metadata", "components"};
static const char *const about_metadata[] = {"extensions"};
static const char *const about_extensions[] = {"simple_screen"};
static const char *const about_screen[] = {"title", "icon", "sources"};

typedef struct about_level {
    const char *name;
    const char *const *keys;
    uint32_t key_count;
    uint8_t reserved[4];
} about_level;

static const about_level about_levels[] = {
    {.name = "metadata", .keys = about_metadata, .key_count = 1},
    {.name = "extensions", .keys = about_extensions, .key_count = 1},
    {.name = "simple_screen", .keys = about_screen, .key_count = 3},
};

static bool about_blank(core_str_t text) {
    return core_str_trim(text).len == 0;
}

static void about_title(screendoc_judge *judge, const json_value_t *value) {
    core_str_t title = screendoc_text(value);
    judge->doc->title = title;
    if (about_blank(title) || screentext_letters(title) > SCREENDOC_TITLE_MAX) {
        screendoc_say(judge, screendoc_at("title"), "must be text of 1 to 40 letters.");
        return;
    }
    screendoc_literal(judge, screendoc_at("title"), title);
}

static void about_icon(screendoc_judge *judge, const json_value_t *value) {
    screendoc_names icons = screendoc_names_text(screendoc_icons, screendoc_icon_count);
    core_str_t icon = screendoc_text(value);
    judge->doc->icon = icon;
    if (screendoc_names_have(&icons, icon)) return;
    if (icon.ptr == NULL) icon = core_str_from_cstr("");
    screendoc_refuse(judge, screendoc_at("icon"),
                     &(screendoc_reason){.before = "there is no icon ", .given = icon, .after = ".", .names = icons, .close = true});
}

static void about_sources(screendoc_judge *judge, const json_value_t *list) {
    screendoc *doc = judge->doc;
    if (json_type(list) != JSON_OBJECT) {
        screendoc_say(judge, screendoc_at("sources"), "must be an object: {\"name\":{\"read\":\"...\"}}.");
        return;
    }
    if (json_len(list) > SCREENDOC_SOURCES_MAX) {
        screendoc_say(judge, screendoc_at("sources"), "holds more than 8 sources.");
        return;
    }
    for (size_t index = 0; index < json_len(list); index++) {
        screendoc_source *source = &doc->sources[doc->source_count];
        doc->source_count++;
        *source = (screendoc_source){.value = json_at(list, index), .name = json_key_at(list, index)};
        screendoc_source_judge(judge, source);
    }
}

static void about_names(screendoc_judge *judge, const json_value_t *root) {
    if (!core_str_eq(screendoc_text(screendoc_get(root, "surfaceId")), judge->screen)) {
        screendoc_reason reason = {.before = "must be ", .given = judge->screen, .after = ", the name of the screen."};
        screendoc_refuse(judge, screendoc_at("surfaceId"), &reason);
    }
    if (!core_str_eq(screendoc_text(screendoc_get(root, "catalogId")), core_str_from_cstr(screendoc_catalog))) {
        screendoc_reason reason = {.before = "must be ", .after = "", .more = screendoc_catalog};
        screendoc_refuse(judge, screendoc_at("catalogId"), &reason);
    }
}

void screendoc_about(screendoc_judge *judge, const json_value_t *root) {
    const json_value_t *value = root;
    if (!screendoc_only(judge, screendoc_at("screen"), root, screendoc_names_text(about_document, 4))) return;
    about_names(judge, root);
    for (uint32_t index = 0; index < sizeof about_levels / sizeof *about_levels; index++) {
        const about_level *level = &about_levels[index];
        value = screendoc_get(value, level->name);
        if (!screendoc_only(judge, screendoc_at(level->name), value, screendoc_names_text(level->keys, level->key_count))) return;
    }
    about_title(judge, screendoc_get(value, "title"));
    about_icon(judge, screendoc_get(value, "icon"));
    about_sources(judge, screendoc_get(value, "sources"));
}

const screendoc_source *screendoc_source_named(const screendoc *doc, core_str_t name) {
    for (uint32_t index = 0; index < doc->source_count; index++) {
        if (core_str_eq(doc->sources[index].name, name)) return &doc->sources[index];
    }
    return NULL;
}
