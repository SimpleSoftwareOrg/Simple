#include "lib/view/blockpage/src/blockpage_internal.h"

enum { MENU_BADGE_MOST = 99 };

static const core_str_t menu_none = {0};
static const char *const menu_icons[] = {
    "accountCircle", "add", "arrowBack", "arrowForward", "attachFile", "calendarToday", "call", "camera", "check",
    "close", "delete", "download", "edit", "event", "error", "fastForward", "favorite", "favoriteOff", "folder", "help",
    "home", "info", "locationOn", "lock", "lockOpen", "mail", "menu", "moreVert", "moreHoriz", "notificationsOff",
    "notifications", "pause", "payment", "person", "phone", "photo", "play", "print", "refresh", "rewind", "search",
    "send", "settings", "share", "shoppingCart", "skipNext", "skipPrevious", "star", "starHalf", "starOff", "stop",
    "upload", "visibility", "visibilityOff", "volumeDown", "volumeMute", "volumeOff", "volumeUp", "warning",
};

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

uint32_t blockpage_room(const blockpage_page *page) {
    uint32_t room = page->wide;
    if (room >= BLOCKPAGE_NARROW_BELOW && menu_count(page) > 1) room -= BLOCKPAGE_SIDE;
    if (room > BLOCKPAGE_ROOM_MOST) room = BLOCKPAGE_ROOM_MOST;
    room -= room % BLOCKPAGE_ROOM_STEP;
    return room < BLOCKPAGE_ROOM_LEAST ? BLOCKPAGE_ROOM_LEAST : room;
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
    if (!blockpage_has_menu(build) || menu_shows(page, page->route)) return page->route;
    (void)core_str_split_once(page->back.address, core_str_from_cstr("?"), &from, &rest);
    return menu_shows(page, from) ? from : core_str_from_cstr("/menu");
}

static bool menu_icon_known(core_str_t icon) {
    for (size_t index = 0; index < sizeof menu_icons / sizeof *menu_icons; index++) {
        if (core_str_eq(icon, core_str_from_cstr(menu_icons[index]))) return true;
    }
    return false;
}

static void menu_id(core_buf_t *out, uint32_t index) {
    frame_put(out, "'_go__", menu_none);
    core_buf_put_u64(out, index);
    core_buf_put_char(out, '"');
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
    if (menu_icon_known(entry->icon)) frame_put(out, ",'icon':'~'", entry->icon);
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

static void menu_page(blockpage_work *work, const blockpage_entry *entry, uint32_t index) {
    core_buf_t *out = &work->parts;
    core_str_t number;
    core_buf_truncate(&work->words, 0);
    core_buf_put_u64(&work->words, index);
    number = core_buf_str(&work->words);
    frame_put(out, ",{'id':'_page__~','component':'Button','variant':'borderless','child':'_page__~__in'", number);
    blockpage_go(out, "_go", entry->address);
    frame_put(out, ",{'id':'_page__~__in','component':'Row','align':'center','children':['_page__~__t']}", number);
    frame_put(out, ",{'id':'_page__~__t','component':'Text','weight':1,'juiVerbatim':true,'text':", number);
    core_buf_truncate(&work->words, 0);
    blockpage_clean(&work->words, entry->title, BLOCKPAGE_TITLE_BYTES);
    frame_put_string(out, core_buf_str(&work->words));
    core_buf_put_char(out, '}');
}

void blockpage_pages_parts(blockpage_work *work) {
    const blockpage_page *page = &work->build->page;
    core_buf_t *out = &work->parts;
    uint32_t from = blockpage_has_menu(work->build) ? menu_shown(page) : 0;
    uint32_t count = menu_count(page);
    frame_put(out, ",{'id':'_pages','component':'Column','juiRows':true,'children':[", menu_none);
    for (uint32_t index = from; index < count; index++) {
        frame_put(out, index == from ? "'_page__" : ",'_page__", menu_none);
        core_buf_put_u64(out, index - from);
        core_buf_put_char(out, '"');
    }
    frame_put(out, "]}", menu_none);
    for (uint32_t index = from; index < count; index++) menu_page(work, menu_entry(page, index), index - from);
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
        frame_put(out, "',", menu_none);
    }
}
