#include <stddef.h>

#include "lib/base/core/narrow.h"
#include "lib/view/blockpage/words/blockpage_sound.h"
#include "lib/view/screenfile/src/screenfile_internal.h"
#include "lib/view/screenline/screenline.h"

static const char page_keys[] = "name title short_title family address parent thing says need any menu blocks";
static const char page_menu_keys[] = "place icon with";
static const char page_with_keys[] = "page place";
static const char page_entry_keys[] = "block title width settings self_titled counts when";

static void page_address(screenfile_work *work, const json_value_t *root, screenfile_page *page) {
    pageaddress_row *row = &page->address;
    row->name = screenfile_word(work, root, (screenfile_field){.key = "name", .most = SCREENFILE_NAME_BYTES, .needed = true});
    row->title = screenfile_word(work, root, (screenfile_field){.key = "title", .most = SCREENFILE_TITLE_BYTES, .needed = true});
    page->short_title = screenfile_word(work, root, (screenfile_field){.key = "short_title", .most = SCREENFILE_TITLE_BYTES});
    row->pattern = screenfile_word(work, root, (screenfile_field){.key = "address", .most = PAGEADDRESS_TEXT_BYTES, .needed = true});
    row->thing = screenfile_word(work, root, (screenfile_field){.key = "thing", .most = SCREENFILE_NAME_BYTES});
    const char *parent = screenfile_word(work, root, (screenfile_field){.key = "parent", .most = SCREENFILE_NAME_BYTES});
    const char *says = screenfile_word(work, root, (screenfile_field){.key = "says", .most = SCREENFILE_SAYS_BYTES});
    if (parent[0] != '\0') row->parent = parent;
    if (says[0] != '\0') row->says = says;
    row->takes = 1 << PAGEADDRESS_AFTER | 1 << PAGEADDRESS_TRY;
}

static uint16_t page_place(screenfile_work *work, const json_value_t *given, const char *path) {
    uint16_t place = core_at_most_u16(screenfile_count(work, given, "place", SCREENFILE_MENU_PLACES), SCREENFILE_MENU_PLACES);
    if (place == 0) screenfile_say(work, path, "is a whole number from 1.");
    return place;
}

static void page_menu_with(screenfile_work *work, const json_value_t *menu, screenfile_page *page) {
    const json_value_t *with = screenfile_get(menu, "with");
    if (with == NULL) return;
    screenfile_keys(work, with, page_with_keys);
    page->menu_with = screenfile_word(work, with, (screenfile_field){.key = "page", .most = SCREENFILE_NAME_BYTES});
    if (page->menu_with[0] == '\0') screenfile_say(work, "menu.with.page", "is missing.");
    page->menu_with_place = page_place(work, with, "menu.with.place");
}

static void page_menu(screenfile_work *work, const json_value_t *root, screenfile_page *page) {
    const json_value_t *menu = screenfile_get(root, "menu");
    page->icon = "";
    page->menu_with = "";
    if (menu == NULL) return;
    screenfile_keys(work, menu, page_menu_keys);
    page->icon = screenfile_word(work, menu, (screenfile_field){.key = "icon", .most = SCREENFILE_NAME_BYTES, .needed = true});
    if (page->icon[0] != '\0' && !blockpage_icon_known(core_str_from_cstr(page->icon))) screenfile_say(work, "menu.icon", "is no icon of the pages.");
    page->menu_place = page_place(work, menu, "menu.place");
    page_menu_with(work, menu, page);
    if (core_str_find(core_str_from_cstr(page->address.pattern), core_str_from_cstr("{")) == CORE_NPOS) return;
    screenfile_say(work, "menu", "leads only to a page whose address needs no value.");
}

static uint8_t page_width(screenfile_work *work, const json_value_t *given) {
    static const char *const widths[] = {[SCREENFILE_FULL] = "full", [SCREENFILE_HALF] = "half", [SCREENFILE_THIRD] = "third", [SCREENFILE_BROAD] = "broad"};
    core_str_t width = screenfile_text(screenfile_get(given, "width"));
    if (screenfile_get(given, "width") == NULL) return SCREENFILE_OWN;
    for (uint8_t index = SCREENFILE_FULL; index <= SCREENFILE_BROAD; index++) {
        if (core_str_eq(width, core_str_from_cstr(widths[index]))) return index;
    }
    screenfile_say(work, "width", "is full, half, third or broad.");
    return SCREENFILE_OWN;
}

static void page_values(screenfile_work *work, const json_value_t *given, screenfile_entry *entry) {
    const json_value_t *settings = screenfile_get(given, "settings");
    if (settings == NULL) return;
    if (json_type(settings) != JSON_OBJECT || json_len(settings) > SCREENFILE_VALUES) {
        screenfile_say(work, "settings", "is an object of at most 8 texts.");
        return;
    }
    for (size_t index = 0; index < json_len(settings); index++) {
        core_str_t value = screenfile_text(json_at(settings, index));
        if (value.len == 0 || value.len > SCREENDOC_ARGUMENT_BYTES) screenfile_say(work, "settings", "holds texts of 1 to 64 bytes.");
        entry->values[index] = (screenfile_value){.key = screenfile_kept(work, json_key_at(settings, index)), .value = screenfile_kept(work, value)};
        entry->value_count++;
    }
}

static uint8_t page_when(screenfile_work *work, const json_value_t *given) {
    static const char *const whens[] = {
        [SCREENFILE_WHEN_WIDE] = "wide", [SCREENFILE_WHEN_NARROW] = "narrow",
        [SCREENFILE_WHEN_BROAD] = "broad", [SCREENFILE_WHEN_NOT_BROAD] = "not_broad"};
    const json_value_t *value = screenfile_get(given, "when");
    core_str_t text = screenfile_text(value);
    if (value == NULL) return SCREENFILE_WHEN_ALWAYS;
    for (uint8_t index = SCREENFILE_WHEN_WIDE; index <= SCREENFILE_WHEN_NOT_BROAD; index++) {
        if (core_str_eq(text, core_str_from_cstr(whens[index]))) return index;
    }
    screenfile_say(work, "when", "is wide, narrow, broad or not_broad.");
    return SCREENFILE_WHEN_ALWAYS;
}

static void page_entry(screenfile_work *work, const json_value_t *given, screenfile_entry *entry) {
    screenfile_keys(work, given, page_entry_keys);
    entry->block = screenfile_word(work, given, (screenfile_field){.key = "block", .most = SCREENFILE_NAME_BYTES, .needed = true});
    if (entry->block[0] != '\0' && !screenline_is_name(core_str_from_cstr(entry->block))) screenfile_say(work, "block", "is no name of a block.");
    entry->title = screenfile_word(work, given, (screenfile_field){.key = "title", .most = SCREENFILE_TITLE_BYTES});
    entry->self_titled = screenfile_flag(work, given, "self_titled");
    entry->counts = screenfile_flag(work, given, "counts");
    entry->width = page_width(work, given);
    entry->when = page_when(work, given);
    page_values(work, given, entry);
}

static void page_entries(screenfile_work *work, const json_value_t *root, screenfile_page *page) {
    const json_value_t *list = screenfile_list(work, root, "blocks", SCREENFILE_ENTRIES);
    if (json_type(list) != JSON_ARRAY) screenfile_say(work, "blocks", "is a list of at most 12 blocks.");
    if (json_type(list) == JSON_ARRAY && json_len(list) == 0) screenfile_say(work, "blocks", "names no block, so the page would be empty.");
    for (size_t index = 0; index < json_len(list); index++) {
        screenfile_at(work, "blocks", index);
        page_entry(work, json_at(list, index), &page->entries[index]);
        page->entry_count++;
    }
    screenfile_at(work, "", 0);
}

const screenfile_page *screenfile_page_read(const screenfile_desk *desk, const screenfile_ask *ask) {
    screenfile_work work = {.desk = desk, .good = true};
    size_t mark = core_arena_mark(desk->scratch);
    size_t kept = core_arena_mark(desk->room);
    screenfile_page *page = screenfile_room(&work, sizeof *page, _Alignof(screenfile_page));
    if (page == NULL) return NULL;
    const json_value_t *root = screenfile_open(&work, ask->name, ask->text);
    if (root != NULL) {
        screenfile_keys(&work, root, page_keys);
        page_address(&work, root, page);
        page_menu(&work, root, page);
        screenfile_need(&work, root, &page->need);
        page_entries(&work, root, page);
    }
    if (core_arena_reset_to(desk->scratch, mark) && work.good) return page;
    if (!core_arena_reset_to(desk->room, kept)) screenfile_say(&work, "document", "leaves its room behind.");
    return NULL;
}
