#include "lib/view/screendoc/kinds/screendoc_kinds.h"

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
static const char *const text_jui_size[] = {"title", "figure"};
static const screendoc_setting text_settings[] = {
    {.name = "text", .kind = SCREENDOC_WORDS, .needed = true},
    {.name = "variant", .kind = SCREENDOC_CHOICE, .choices = text_variant, .choice_count = 2},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
    {.name = "juiTone", .kind = SCREENDOC_CHOICE, .choices = text_jui_tone, .choice_count = 5, .computed = true},
    {.name = "juiStrong", .kind = SCREENDOC_FLAG},
    {.name = "juiSize", .kind = SCREENDOC_CHOICE, .choices = text_jui_size, .choice_count = 2},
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
    {.name = "juiTone", .kind = SCREENDOC_CHOICE, .choices = icon_jui_tone, .choice_count = 5, .computed = true},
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
    {.name = "juiShown", .kind = SCREENDOC_SHOWN},
};

static const char *const card_jui_tone[] = {"warning"};
static const screendoc_setting card_settings[] = {
    {.name = "child", .kind = SCREENDOC_CHILD, .needed = true},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
    {.name = "juiTone", .kind = SCREENDOC_CHOICE, .choices = card_jui_tone, .choice_count = 1, .computed = true},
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

static const char *const calendar_days[] = {"signs", "boxes"};
static const screendoc_setting calendar_settings[] = {
    {.name = "value", .kind = SCREENDOC_DAY, .needed = true},
    {.name = "today", .kind = SCREENDOC_DAY, .needed = true},
    {.name = "emptyText", .kind = SCREENDOC_WORDS, .needed = true},
    {.name = "days", .kind = SCREENDOC_CHOICE, .choices = calendar_days, .choice_count = 2},
    {.name = "children", .kind = SCREENDOC_CHILDREN, .needed = true},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
};

static const char *const calendar_entry_jui_tone[] = {"quiet", "accent", "success", "warning", "error"};
static const screendoc_setting calendar_entry_settings[] = {
    {.name = "day", .kind = SCREENDOC_DAY, .needed = true},
    {.name = "text", .kind = SCREENDOC_WORDS, .needed = true},
    {.name = "time", .kind = SCREENDOC_WORDS},
    {.name = "state", .kind = SCREENDOC_WORDS},
    {.name = "juiTone", .kind = SCREENDOC_CHOICE, .choices = calendar_entry_jui_tone, .choice_count = 5, .computed = true, .bound = true},
    {.name = "action", .kind = SCREENDOC_PRESS, .needed = true},
    {.name = "weight", .kind = SCREENDOC_NUMBER, .least = 1, .most = 9},
};

const screendoc_kind screendoc_kinds[] = {
    {.name = "Text", .settings = text_settings, .setting_count = 6},
    {.name = "Image", .settings = image_settings, .setting_count = 5},
    {.name = "Icon", .settings = icon_settings, .setting_count = 3},
    {.name = "Row", .settings = row_settings, .setting_count = 4},
    {.name = "Column", .settings = column_settings, .setting_count = 6},
    {.name = "Card", .settings = card_settings, .setting_count = 3},
    {.name = "Divider", .settings = divider_settings, .setting_count = 1},
    {.name = "Button", .settings = button_settings, .setting_count = 4},
    {.name = "Descriptions", .catalog = "io.github.simplesoftwareorg.jui.table.v1", .settings = descriptions_settings, .setting_count = 4},
    {.name = "DescriptionItem", .catalog = "io.github.simplesoftwareorg.jui.table.v1", .settings = description_item_settings, .setting_count = 3},
    {.name = "Calendar", .catalog = "io.github.simplesoftwareorg.jui.form.v1", .settings = calendar_settings, .setting_count = 6},
    {.name = "CalendarEntry", .catalog = "io.github.simplesoftwareorg.jui.form.v1", .settings = calendar_entry_settings, .setting_count = 7},
};
const uint32_t screendoc_kind_count = 12;
