#include "lib/view/screendoc/table/screendoc_table.h"

const char screendoc_catalog[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";

const char *const screendoc_icons[] = {
    "add",
    "arrowForward",
    "calendarToday",
    "check",
    "close",
    "edit",
    "error",
    "event",
    "help",
    "home",
    "info",
    "mail",
    "notifications",
    "pause",
    "person",
    "phone",
    "photo",
    "refresh",
    "send",
    "settings",
    "star",
    "stop",
    "warning",
};
const uint32_t screendoc_icon_count = 23;

static const char *const text_variant[] = {"body", "caption"};
static const char *const text_jui_tone[] = {"quiet", "accent", "success", "warning", "error"};
static const screendoc_setting text_settings[] = {
    {.name = "text", .kind = SCREENDOC_WORDS, .needed = true},
    {.name = "variant", .kind = SCREENDOC_CHOICE, .choices = text_variant, .choice_count = 2},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
    {.name = "juiTone", .kind = SCREENDOC_CHOICE, .choices = text_jui_tone, .choice_count = 5},
    {.name = "juiStrong", .kind = SCREENDOC_FLAG},
};

static const char *const image_fit[] = {"contain", "cover"};
static const char *const image_variant[] = {"icon", "avatar", "smallFeature", "largeFeature"};
static const screendoc_setting image_settings[] = {
    {.name = "url", .kind = SCREENDOC_PICTURE, .needed = true},
    {.name = "description", .kind = SCREENDOC_WORDS, .needed = true},
    {.name = "fit", .kind = SCREENDOC_CHOICE, .choices = image_fit, .choice_count = 2, .needed = true},
    {.name = "variant", .kind = SCREENDOC_CHOICE, .choices = image_variant, .choice_count = 4},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
};

static const char *const icon_jui_tone[] = {"quiet", "accent", "success", "warning", "error"};
static const screendoc_setting icon_settings[] = {
    {.name = "name", .kind = SCREENDOC_ICON, .needed = true},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
    {.name = "juiTone", .kind = SCREENDOC_CHOICE, .choices = icon_jui_tone, .choice_count = 5},
};

static const char *const row_justify[] = {"start", "center", "end", "spaceBetween"};
static const char *const row_align[] = {"start", "center", "end", "stretch"};
static const screendoc_setting row_settings[] = {
    {.name = "children", .kind = SCREENDOC_CHILDREN, .needed = true},
    {.name = "justify", .kind = SCREENDOC_CHOICE, .choices = row_justify, .choice_count = 4},
    {.name = "align", .kind = SCREENDOC_CHOICE, .choices = row_align, .choice_count = 4},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
};

static const char *const column_justify[] = {"start", "center", "end", "spaceBetween"};
static const char *const column_align[] = {"start", "center", "end", "stretch"};
static const screendoc_setting column_settings[] = {
    {.name = "children", .kind = SCREENDOC_CHILDREN, .needed = true},
    {.name = "justify", .kind = SCREENDOC_CHOICE, .choices = column_justify, .choice_count = 4},
    {.name = "align", .kind = SCREENDOC_CHOICE, .choices = column_align, .choice_count = 4},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
    {.name = "juiRows", .kind = SCREENDOC_FLAG},
};

static const screendoc_setting card_settings[] = {
    {.name = "child", .kind = SCREENDOC_CHILD, .needed = true},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
};

static const screendoc_setting divider_settings[] = {
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
};

static const char *const button_variant[] = {"default", "primary", "borderless"};
static const screendoc_setting button_settings[] = {
    {.name = "child", .kind = SCREENDOC_CHILD, .needed = true},
    {.name = "action", .kind = SCREENDOC_PRESS, .needed = true},
    {.name = "variant", .kind = SCREENDOC_CHOICE, .choices = button_variant, .choice_count = 3},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
};

static const screendoc_setting descriptions_settings[] = {
    {.name = "title", .kind = SCREENDOC_WORDS, .needed = true},
    {.name = "children", .kind = SCREENDOC_CHILDREN, .needed = true},
    {.name = "columns", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
};

static const screendoc_setting description_item_settings[] = {
    {.name = "label", .kind = SCREENDOC_WORDS, .needed = true},
    {.name = "child", .kind = SCREENDOC_CHILD, .needed = true},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
};

static const char *const pace_bar_tone[] = {"quiet", "accent", "success", "warning", "error"};
static const screendoc_setting pace_bar_settings[] = {
    {.name = "label", .kind = SCREENDOC_WRITTEN, .needed = true},
    {.name = "value", .kind = SCREENDOC_SHARE},
    {.name = "tone", .kind = SCREENDOC_CHOICE, .choices = pace_bar_tone, .choice_count = 5},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
};

const screendoc_kind screendoc_kinds[] = {
    {.name = "Text", .settings = text_settings, .setting_count = 5},
    {.name = "Image", .settings = image_settings, .setting_count = 5},
    {.name = "Icon", .settings = icon_settings, .setting_count = 3},
    {.name = "Row", .settings = row_settings, .setting_count = 4},
    {.name = "Column", .settings = column_settings, .setting_count = 5},
    {.name = "Card", .settings = card_settings, .setting_count = 2},
    {.name = "Divider", .settings = divider_settings, .setting_count = 1},
    {.name = "Button", .settings = button_settings, .setting_count = 4},
    {.name = "Descriptions", .catalog = "io.github.simplesoftwareorg.jui.table.v1", .settings = descriptions_settings, .setting_count = 4},
    {.name = "DescriptionItem", .catalog = "io.github.simplesoftwareorg.jui.table.v1", .settings = description_item_settings, .setting_count = 3},
    {.name = "PaceBar", .catalog = "io.github.simplesoftwareorg.jui.work.v1", .settings = pace_bar_settings, .setting_count = 4},
};
const uint32_t screendoc_kind_count = 11;
