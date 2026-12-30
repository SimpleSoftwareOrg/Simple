#include "lib/view/screendiff/src/screendiff_internal.h"

static const diff_row page_rows[] = {
    {"title", "The page is called \"~n\", before \"~w\".", NULL, NULL},
    {"short_title", "On a phone the page is called \"~n\", before \"~w\".", "On a phone the page is called \"~n\", before it had no short name.",
     "On a phone the page has no short name now, before \"~w\"."},
    {"says", "The list of pages says \"~n\", before \"~w\".", "The list of pages says \"~n\", before nothing.",
     "The list of pages says nothing about it now, before \"~w\"."}};

static const diff_row page_address = {"address", "The page opens at ~n, before at ~w.", NULL, NULL};
static const diff_row page_icon = {"icon", "The page has another sign in the menu.", NULL, NULL};
static const diff_rows page_menu_rows = {.rows = &page_icon, .count = 1, .told = "place with", .other = "Something changed in the menu: ~k."};

static core_str_t page_title(diff_work *work, core_str_t name) {
    if (name.len == 0) return name;
    return diff_title(work, &(screendiff_name){.name = name, .kind = SCREENDIFF_OF_PAGE});
}

static void page_parent(diff_work *work, const diff_pair *pair) {
    core_str_t now = diff_text(pair->after, "parent");
    core_str_t was = diff_text(pair->before, "parent");
    const char *form = "The way back leads to \"~n\", before to \"~w\".";
    if (core_str_eq(now, was)) return;
    if (was.len == 0) form = "The way back leads to \"~n\", before there was none.";
    if (now.len == 0) form = "There is no way back now, before to \"~w\".";
    diff_say(work, form, &(diff_said){.now = page_title(work, now), .was = page_title(work, was)});
}

static uint64_t menu_number(const json_value_t *menu) {
    uint64_t place = 0;
    return json_get_u64(diff_get(menu, "place"), &place) ? place : 0;
}

static void menu_beside(diff_work *work, const diff_pair *menu) {
    const diff_pair with = diff_member(menu, "with");
    const char *form = "For people who also have \"~k\" in the menu it stands at place ~n, before ~w.";
    if (diff_same(work, &with)) return;
    if (with.before == NULL) form = "For people who also have \"~k\" in the menu it stands at place ~n, before as for all others.";
    if (with.before != NULL && with.after != NULL && !core_str_eq(diff_text(with.before, "page"), diff_text(with.after, "page"))) {
        form = "For people who also have \"~k\" in the menu it stands at place ~n, before another page counted for this.";
    }
    if (with.after == NULL) form = "It stands at the same place in the menu for everybody now.";
    diff_say(work, form, &(diff_said){.now = diff_value(work, diff_get(with.after, "place")), .was = diff_value(work, diff_get(with.before, "place")),
                                      .key = page_title(work, diff_text(with.after, "page"))});
}

static void menu_place(diff_work *work, const diff_pair *menu) {
    uint64_t now = menu_number(menu->after);
    uint64_t was = menu_number(menu->before);
    const char *form = now < was ? "In the menu the page moves up to place ~n, before ~w." : "In the menu the page moves down to place ~n, before ~w.";
    if (menu->before == NULL) form = "The page is in the menu now, at place ~n.";
    if (menu->after == NULL) form = "The page is no longer in the menu, before at place ~w.";
    if (now == was) return;
    diff_say(work, form, &(diff_said){.now = diff_value(work, diff_get(menu->after, "place")), .was = diff_value(work, diff_get(menu->before, "place"))});
}

static void page_menu(diff_work *work, const diff_pair *pair) {
    const diff_pair menu = diff_member(pair, "menu");
    const diff_pair title = diff_member(pair, "title");
    const diff_pair says = diff_member(pair, "says");
    uint32_t before = work->found->count;
    work->found->in_menu = diff_same(work, &says) ? 0 : 1;
    if (menu.before == NULL && menu.after == NULL) return;
    menu_place(work, &menu);
    if (menu.before != NULL && menu.after != NULL) {
        menu_beside(work, &menu);
        work->name = diff_text(menu.after, page_icon.key);
        diff_fields(work, &page_menu_rows, &menu);
        work->name = (core_str_t){0};
    }
    work->found->in_menu += work->found->count - before;
    if (work->found->count > before || !diff_same(work, &title)) work->found->menu = menu.before == NULL ? SCREENDIFF_ADDED : SCREENDIFF_CHANGED;
}

void diff_page(diff_work *work, const diff_pair *pair) {
    static const diff_rows rows = {.rows = page_rows, .count = sizeof page_rows / sizeof page_rows[0], .told = "address need any parent menu blocks",
                                   .other = "Something changed that has no words here yet: ~k."};
    const diff_pair entries = diff_member(pair, "blocks");
    const diff_pair address = diff_member(pair, page_address.key);
    diff_people(work, "This page is now for ~n, before for ~w.", pair);
    diff_tell(work, &page_address, &address);
    page_parent(work, pair);
    diff_entries_gone(work, &entries);
    work->found->weighty = work->found->count;
    diff_fields(work, &rows, pair);
    page_menu(work, pair);
    diff_entries(work, &entries);
}
