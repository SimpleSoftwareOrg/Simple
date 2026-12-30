#include "lib/view/blockpage/pages/blockpage_pages.h"
#include "lib/view/blockpage/src/blockpage_internal.h"

_Static_assert(BLOCKPAGE_PAGES_MAX == BLOCKPAGE_ENTRIES, "pages card matches menu limit");
_Static_assert(BLOCKPAGE_PAGES_TITLE_BYTES == BLOCKPAGE_TITLE_BYTES, "pages card matches title limit");

enum { MENU_BADGE_MOST = 99 };

enum { MAIN_SHARES_OF_THIRDS = 2, SHARES_OF_THIRDS = 3, PAIR_COLUMNS = 2 };

static const core_str_t menu_none = {0};

static const char menu_bar[] = "'@catalogId':'io.github.simplesoftwareorg.jui.nav.v1','route':{'@path':'/nav/route'},'children':[";

static const char menu_side[] =
    ",{'id':'_side','component':'Column','children':['_side__all','_who']}"
    ",{'id':'_side__all','component':'List','weight':1,'children':['_menu']}";

static const blockpage_entry *menu_entry(const blockpage_page *page, uint32_t wanted) {
    uint32_t sound = 0;
    for (uint32_t index = 0; page->entries != NULL && index < page->entry_count; index++) {
        const blockpage_entry *entry = &page->entries[index];
        if (!blockpage_address_sound(entry->address) || !blockpage_says(entry->title)) continue;
        if (sound == wanted) return entry;
        sound++;
    }
    return NULL;
}

static uint32_t menu_count(const blockpage_page *page) {
    uint32_t count = 0;
    while (count < BLOCKPAGE_ENTRIES && menu_entry(page, count) != NULL) count++;
    return count;
}

bool blockpage_has_menu(const blockpage *build) {
    return !build->has_body && menu_count(&build->page) > 1;
}

static uint32_t menu_room_width(const blockpage_page *page) {
    uint32_t room = page->wide;
    if (room >= BLOCKPAGE_NARROW_BELOW && menu_count(page) > 1) room -= BLOCKPAGE_SIDE;
    return room;
}

static uint32_t menu_room_step(uint32_t room) {
    room -= room % BLOCKPAGE_ROOM_STEP;
    return room < BLOCKPAGE_ROOM_LEAST ? BLOCKPAGE_ROOM_LEAST : room;
}

uint32_t blockpage_room_one(const blockpage_page *page) {
    return page->wide < BLOCKPAGE_PAIR_FROM || page->broad ? BLOCKPAGE_ROOM_BROAD : BLOCKPAGE_ROOM_MOST;
}

uint32_t blockpage_room(const blockpage_page *page) {
    uint32_t room = menu_room_width(page);
    if (room > blockpage_room_one(page)) room = blockpage_room_one(page);
    return menu_room_step(room);
}

uint32_t blockpage_room_column(const blockpage_page *page, bool side) {
    if (!page->pair || page->wide < BLOCKPAGE_PAIR_FROM) return blockpage_room(page);
    uint32_t room = menu_room_width(page);
    uint32_t most = page->thirds ? BLOCKPAGE_ROOM_THIRDS : BLOCKPAGE_ROOM_PAIR;
    room = menu_room_step(room > most ? most : room);
    uint32_t column = page->thirds ? (side ? room / SHARES_OF_THIRDS : room * MAIN_SHARES_OF_THIRDS / SHARES_OF_THIRDS) : room / PAIR_COLUMNS;
    return menu_room_step(column);
}

static uint32_t menu_shown(const blockpage_page *page) {
    uint32_t count = menu_count(page);
    uint32_t most = BLOCKPAGE_ENTRIES;
    if (page->wide < BLOCKPAGE_NARROW_BELOW) most = BLOCKPAGE_BAR;
    if (page->wide < BLOCKPAGE_SMALL_BELOW) most = BLOCKPAGE_BAR_SMALL;
    return count < most ? count : most;
}

static bool menu_shows(const blockpage_page *page, core_str_t address) {
    uint32_t shown = menu_shown(page);
    for (uint32_t index = 0; index < shown; index++) {
        if (core_str_eq(menu_entry(page, index)->address, address)) return true;
    }
    return false;
}

core_str_t blockpage_menu_lit(const blockpage *build) {
    const blockpage_page *page = &build->page;
    core_str_t from = page->back.address;
    core_str_t rest = {0};
    core_str_t own = page->route;
    if (!blockpage_has_menu(build)) return page->route;
    core_str_halve(page->route, core_str_from_cstr("?"), &own, &rest);
    if (menu_shows(page, own)) return own;
    core_str_halve(page->back.address, core_str_from_cstr("?"), &from, &rest);
    if (menu_shows(page, from)) return from;
    return page->under.len > 0 && menu_shows(page, page->under) ? page->under : core_str_from_cstr("/menu");
}

static void menu_id(core_buf_t *out, uint32_t index) {
    frame_put(out, "'_go__", menu_none);
    core_buf_put_u64(out, index);
    core_buf_put_char(out, '"');
}

static void menu_marked(blockpage_work *work, bool alone) {
    core_buf_put_str(&work->words, core_str_from_cstr(", changed"));
    frame_put(&work->parts, alone ? ",'badge':'\u2022','@accessibility':{'label':" : ",'@accessibility':{'label':", menu_none);
    frame_put_string(&work->parts, core_buf_str(&work->words));
    core_buf_put_char(&work->parts, '}');
}

static void menu_item(blockpage_work *work, const blockpage_entry *entry, uint32_t index) {
    core_buf_t *out = &work->parts;
    frame_put(out, ",{'id':", menu_none);
    menu_id(out, index);
    frame_put(out, ",'component':'NavItem','@catalogId':'io.github.simplesoftwareorg.jui.nav.v1','route':", menu_none);
    frame_put_string(out, entry->address);
    frame_put(out, ",'label':", menu_none);
    core_buf_truncate(&work->words, 0);
    blockpage_clean(&work->words, entry->title, BLOCKPAGE_TITLE_BYTES);
    frame_put_string(out, core_buf_str(&work->words));
    if (entry->mark != BLOCKPAGE_UNMARKED) menu_marked(work, !entry->counts);
    if (blockpage_icon_known(entry->icon)) frame_put(out, ",'icon':'~'", entry->icon);
    if (entry->counts) {
        frame_put(out, ",'badge':{'@path':'/_/badge__", menu_none);
        core_buf_put_u64(out, index);
        frame_put(out, "'}", menu_none);
    }
    blockpage_go(out, "_go", entry->address);
}

void blockpage_menu_parts(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    core_buf_t *out = &work->parts;
    uint32_t shown = menu_shown(page);
    bool narrow = page->wide < BLOCKPAGE_NARROW_BELOW;
    blockpage_entry more = {.address = core_str_from_cstr("/menu"), .icon = core_str_from_cstr("moreHoriz")};
    more.title = core_str_from_cstr(narrow ? "More" : "All pages");
    if (!narrow) frame_put(out, menu_side, menu_none);
    frame_put(out, narrow ? ",{'id':'_menu','component':'NavBar'," : ",{'id':'_menu','component':'Drawer','variant':'permanent','dense':true,", menu_none);
    frame_put(out, menu_bar, menu_none);
    for (uint32_t index = 0; index < shown; index++) {
        menu_id(out, index);
        core_buf_put_char(out, ',');
    }
    menu_id(out, shown);
    frame_put(out, "]}", menu_none);
    for (uint32_t index = 0; index < shown; index++) menu_item(work, menu_entry(page, index), index);
    menu_item(work, &more, shown);
}

bool blockpage_lists_pages(const blockpage *build) {
    uint32_t from = blockpage_has_menu(build) ? menu_shown(&build->page) : 0;
    return build->page.lists_pages && !build->has_body && menu_count(&build->page) > from;
}

bool blockpage_has_side(const blockpage *build) {
    return blockpage_has_menu(build) && build->page.wide >= BLOCKPAGE_NARROW_BELOW;
}

bool blockpage_names_who(const blockpage *build) {
    return !blockpage_has_menu(build) || blockpage_has_side(build) || build->page.lists_pages;
}

static void blockpage_menu_emit_pages(blockpage_work *work, uint32_t from, uint32_t count) {
    const blockpage_page *page = &work->build->page;
    uint32_t sound = 0;
    for (uint32_t index = 0; page->entries != NULL && index < page->entry_count && sound < count; index++) {
        const blockpage_entry *entry = &page->entries[index];
        if (!blockpage_address_sound(entry->address) || !blockpage_says(entry->title)) continue;
        if (sound >= from) {
            blockpage_pages_item item = {
                .address = entry->address, .title = entry->title, .says = entry->says, .show_says = !work->build->pages_plain};
            blockpage_pages_row(&work->parts, &work->words, sound - from, &item);
        }
        sound++;
    }
}

void blockpage_pages_parts(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    uint32_t from = blockpage_has_menu(work->build) ? menu_shown(page) : 0;
    uint32_t count = menu_count(page);
    if (count <= from) return;
    blockpage_pages_head(&work->parts, count - from);
    blockpage_menu_emit_pages(work, from, count);
}

void blockpage_menu_words(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    core_buf_t *out = &work->data;
    if (work->build->has_body) return;
    work->entries_lost = page->entries_left + page->entry_count - menu_count(page);
    for (uint32_t index = 0; blockpage_has_menu(work->build) && index < menu_shown(page); index++) {
        const blockpage_entry *entry = menu_entry(page, index);
        if (!entry->counts) continue;
        frame_put(out, "'badge__", menu_none);
        core_buf_put_u64(out, index);
        frame_put(out, "':'", menu_none);
        if (entry->badge > 0) core_buf_put_u64(out, entry->badge < MENU_BADGE_MOST ? entry->badge : MENU_BADGE_MOST);
        if (entry->badge > MENU_BADGE_MOST) core_buf_put_char(out, '+');
        if (entry->mark != BLOCKPAGE_UNMARKED) core_buf_put_str(out, core_str_from_cstr(entry->badge > 0 ? " \u2022" : "\u2022"));
        frame_put(out, "',", menu_none);
    }
}
