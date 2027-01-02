#include "apps/club/clubd/plan/clubd_page_plan_desk.h"

#include <string.h>

#include "apps/club/clubd/plan/clubd_page_need.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/plan/clubd_page_strip.h"
#include "apps/club/face/face_collect_keys.h"
#include "apps/club/face/face_collect_system.h"
#include "apps/club/face/reach/face_states.h"
#include "lib/base/core/narrow.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/front/shared/watchbook/watchbook.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { PLAN_NARROW_BELOW = 360 };

_Static_assert(CLUBD_PAGES_MENU == (int)BLOCKPAGE_ENTRIES, "no more pages are taken into the menu than it shows");

static const may_person plan_viewer = {.flags = MAY_IS_ACTIVE | MAY_IS_OWNER};
static const char *const plan_viewer_pages[] = {"tonight", "nights", "night", "shifts", "bar", "group",
                                                "product", "knowhow", "article", "posts", "post", "menu"};
const char *const clubd_plan_off_names[CLUBD_PLAN_OFF_NAMES] = {"/nights", "/shifts", "/bar", "/knowhow", "/posts", "/night/{night}/money",
                                                             "/money/{month}", "costs", "system-on"};

typedef struct plan_off_page {
    const char *page;
    uint32_t bit;
    bool must_be_named;
    uint8_t reserved[3];
} plan_off_page;

static const plan_off_page plan_off_pages[CLUBD_PLAN_CLOSED] = {
    {.page = "nights", .bit = 0},      {.page = "shifts", .bit = 1},     {.page = "bar", .bit = 2},
    {.page = "knowhow", .bit = 3},     {.page = "posts", .bit = 4},      {.page = "money_night", .bit = 5},
    {.page = "sold_night", .bit = 5},  {.page = "money", .bit = 6},      {.page = "money_month", .bit = 6},
    {.page = "system", .bit = CLUBD_PLAN_SYSTEM_ON, .must_be_named = true}};

static bool plan_named(const char *name, const char *wanted) {
    return strcmp(name, wanted) == 0;
}

void clubd_plan_open(clubd_plan_desk *desk, pageblocks_rules *rules, clubd_screens_room *screens) {
    memset(desk, 0, sizeof *desk);
    desk->rules = rules;
    desk->screens = screens;
}

static void plan_take(clubd_plan_desk *desk, const clubd_pages *pages) {
    desk->pages = pages;
    desk->rules->addresses = pages == NULL ? NULL : pages->rows;
    desk->rules->address_count = pages == NULL ? 0 : pages->count;
}

bool clubd_plan_fresh_in(clubd_plan_desk *desk, const screenbook_book *book) {
    desk->book = book;
    plan_take(desk, clubd_pages_live_in(desk->screens, book));
    return desk->pages != NULL;
}

void clubd_plan_look_in(clubd_plan_desk *desk, const clubd_try *tried) {
    const clubd_pages_tried asked = {.name = tried->found.name, .text = tried->found.text, .number = tried->number};
    if (!tried->given || tried->kind != SCREENBOOK_PAGE) return;
    const clubd_pages *pages = clubd_pages_tried_in(desk->screens, &desk->tried, desk->book, &asked);
    if (pages != NULL) plan_take(desk, pages);
}

void clubd_plan_looked_in(clubd_plan_desk *desk) {
    if (desk->pages != NULL && desk->pages->tried != 0) plan_take(desk, desk->pages->stands);
}

uint64_t clubd_plan_changes(const clubd_plan_desk *desk) {
    return desk->pages == NULL ? 0 : desk->pages->changes;
}

static const clubd_pages *plan_table(clubd_plan_desk *desk) {
    static const clubd_pages none;
    if (desk->pages != NULL && desk->pages->made) return desk->pages;
    return clubd_plan_fresh_in(desk, desk->book) ? desk->pages : &none;
}

const pageaddress_row *clubd_plan_row_in(clubd_plan_desk *desk, const char *page) {
    return clubd_pages_row(plan_table(desk), page);
}

void clubd_plan_off_set_in(clubd_plan_desk *desk, uint64_t off_bits) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < CLUBD_PLAN_CLOSED; index++) {
        bool named = (off_bits >> plan_off_pages[index].bit & 1) != 0;
        if (named == plan_off_pages[index].must_be_named) continue;
        desk->closed[count] = plan_off_pages[index].page;
        count++;
    }
    clubd_pages_close(&desk->screens->pages, desk->closed, count);
    clubd_pages_close(&desk->tried, desk->closed, count);
    desk->off_costs = (off_bits >> CLUBD_PLAN_OFF_COSTS & 1) != 0;
}

bool clubd_plan_costs_off(const clubd_plan_desk *desk) {
    return desk->off_costs;
}

bool clubd_plan_page_off(clubd_plan_desk *desk, const char *page) {
    const clubd_page_about *about = clubd_pages_about(plan_table(desk), page);
    return about != NULL && about->closed;
}

static bool plan_read_address(clubd_plan_desk *desk, core_str_t address, pageaddress *found) {
    const clubd_pages *pages = plan_table(desk);
    return pageaddress_read(pages->rows, pages->count, address, found) && !clubd_plan_page_off(desk, found->row->name);
}

core_str_t clubd_plan_name(clubd_plan_desk *desk, core_str_t address) {
    pageaddress found;
    if (!plan_read_address(desk, address, &found) || !clubd_pages_about(plan_table(desk), found.row->name)->built_in) return core_str_from_cstr("other");
    return core_str_from_cstr(found.row->name);
}

const may_person *clubd_plan_asker(const may_asking *asking) {
    return asking->caller == MAY_CALLER_VIEWER ? &plan_viewer : asking->person;
}

static bool plan_opens(const may_asking *asking, const char *page) {
    if (asking->caller != MAY_CALLER_VIEWER) return true;
    for (size_t index = 0; index < sizeof plan_viewer_pages / sizeof plan_viewer_pages[0]; index++) {
        if (plan_named(plan_viewer_pages[index], page)) return true;
    }
    return false;
}

static bool plan_stands_open(clubd_plan_desk *desk, const may_asking *asking, const char *page) {
    const clubd_pages *stands = plan_table(desk)->stands;
    const clubd_page_about *about = stands == NULL ? NULL : clubd_pages_about(stands, page);
    return about == NULL || clubd_plan_sees(asking, &about->need);
}

bool clubd_plan_leads_in(clubd_plan_desk *desk, const may_asking *asking, const pageaddress_row *page) {
    const clubd_page_about *about = clubd_pages_about(plan_table(desk), page->name);
    if (about == NULL || about->closed || !plan_stands_open(desk, asking, page->name)) return false;
    return plan_opens(asking, page->name) && clubd_plan_sees(asking, &about->need);
}

static void plan_sources_add(clubd_plan_sources *into, clubd_plan_sources more) {
    into->homes |= more.homes;
    into->outside |= more.outside;
}

static clubd_plan_sources plan_sources_read(const face_look *look) {
    const char *const *names;
    uint32_t count = face_states_of(look, &names);
    clubd_plan_sources sources = {0};
    for (uint32_t index = 0; index < count; index++) sources.homes |= clubd_page_home(names[index]);
    if (face_is_system(look)) sources.outside |= CLUBD_PLAN_OUTSIDE_SYSTEM;
    if (face_is_keys(look)) sources.outside |= CLUBD_PLAN_OUTSIDE_KEYS;
    return sources;
}

static clubd_plan_sources plan_sources_text(const screenfile_desk *desk, screenshelf *shelf, core_str_t name, core_str_t text) {
    screenfile_glance glance;
    clubd_plan_sources sources = {0};
    const screenfile_ask ask = clubd_plan_ask(name, text);
    if (!screenshelf_glance(shelf, desk, &ask, &glance)) return sources;
    for (uint32_t index = 0; index < glance.look_count; index++) plan_sources_add(&sources, plan_sources_read(glance.looks[index]));
    return sources;
}

static clubd_plan_sources plan_sources_block(const screenfile_desk *desk, const clubd_choice *choice, core_str_t name) {
    core_str_t texts[CLUBD_PLAN_TEXTS] = {0};
    uint32_t count = clubd_plan_texts(choice, SCREENBOOK_BLOCK, name, texts);
    clubd_plan_sources sources = {0};
    for (uint32_t index = 0; index < count; index++) plan_sources_add(&sources, plan_sources_text(desk, choice->shelf, name, texts[index]));
    return sources;
}

static clubd_plan_sources plan_sources_listed(const screenfile_desk *desk, const clubd_choice *choice, const screenfile_ask *ask) {
    size_t mark = core_arena_mark(desk->room);
    const screenfile_page *page = screenshelf_page(choice->shelf, desk, ask);
    clubd_plan_sources sources = {0};
    for (uint32_t index = 0; page != NULL && index < page->entry_count; index++) {
        plan_sources_add(&sources, plan_sources_block(desk, choice, core_str_from_cstr(page->entries[index].block)));
    }
    return core_arena_reset_to(desk->room, mark) ? sources : (clubd_plan_sources){0};
}

static clubd_choice plan_choice_of(clubd_plan_desk *desk, const char *page, const clubd_try *tried, screenshelf *shelf) {
    const clubd_page_about *about = clubd_pages_about(plan_table(desk), page);
    return (clubd_choice){.book = desk->book, .tried = tried, .shelf = shelf, .page_kept = about != NULL && about->kept};
}

static clubd_plan_sources plan_sources_page(clubd_plan_desk *desk, const char *page, const clubd_try *tried, screenshelf *shelf) {
    clubd_plan_sources sources = {.homes = clubd_page_home("venue.people")};
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk reading;
    core_str_t texts[CLUBD_PLAN_TEXTS] = {0};
    const clubd_choice choice = plan_choice_of(desk, page, tried, shelf);
    uint32_t count = clubd_plan_texts(&choice, SCREENBOOK_PAGE, core_str_from_cstr(page), texts);
    clubd_screens_desk_in(desk->screens, &reading, &room, &scratch);
    if (tried->given && tried->kind == SCREENBOOK_BLOCK) plan_sources_add(&sources, plan_sources_block(&reading, &choice, tried->found.name));
    for (uint32_t index = 0; index < count; index++) {
        plan_sources_add(&sources, plan_sources_listed(&reading, &choice, &(screenfile_ask){.name = core_str_from_cstr(page), .text = texts[index]}));
    }
    return sources;
}

uint32_t clubd_plan_homes_in(clubd_plan_desk *desk, const char *page) {
    return plan_sources_page(desk, page, &(clubd_try){0}, NULL).homes;
}

clubd_plan_sources clubd_plan_sources_at_in(clubd_plan_desk *desk, core_str_t address, const clubd_try *tried, screenshelf *shelf) {
    pageaddress found;
    if (plan_read_address(desk, address, &found)) return plan_sources_page(desk, found.row->name, tried, shelf);
    return plan_sources_page(desk, "", &(clubd_try){0}, shelf);
}

uint32_t clubd_plan_homes_at_in(clubd_plan_desk *desk, core_str_t address, const clubd_try *tried, screenshelf *shelf) {
    return clubd_plan_sources_at_in(desk, address, tried, shelf).homes;
}

static bool plan_night(clubd_plan_desk *desk, const pageaddress *address, const pageblocks_ask *ask, int32_t *day) {
    bool given = clubd_page_is_night(address->row) && address->path_count == 1;
    *day = words_shown_day(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (given && (!eutime_day_from_text(address->path[0], day) || *day <= 0 || *day > WORDS_LAST_DAY)) return false;
    return words_date_text(*day, desk->now.night, sizeof desk->now.night) == sizeof desk->now.night;
}

static core_str_t plan_title(clubd_plan_desk *desk, const screenfile_page *page, const pageblocks_ask *ask, int32_t day) {
    core_str_t plain = core_str_from_cstr(page->address.title);
    if (page->short_title[0] != '\0' && ask->wide < BLOCKPAGE_NARROW_BELOW) return core_str_from_cstr(page->short_title);
    if (clubd_page_is_month(&page->address)) return clubd_page_month_title(desk->now.month, desk->now.title, sizeof desk->now.title);
    if (!clubd_page_is_night(&page->address)) return plain;
    char year[WORDS_YEAR_BYTES];
    int32_t today = words_shown_day(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    core_buf_t title;
    if (!core_buf_init(&title, desk->now.title, sizeof desk->now.title)) return plain;
    core_str_t words = clubd_page_day_title(&page->address, day, ask->wide < PLAN_NARROW_BELOW, &title);
    if (words.ptr != desk->now.title) return words;
    core_buf_put_str(&title, (core_str_t){year, words_other_year(day, today, year, sizeof year)});
    return core_buf_overflow(&title) ? words : core_buf_str(&title);
}

static core_str_t plan_owners(clubd_plan_desk *desk, const clubd_plan_facts *facts) {
    const venue_people_people *people = clubd_page_people(facts->ports);
    core_buf_t names;
    if (!core_buf_init(&names, desk->now.owners, sizeof desk->now.owners)) return (core_str_t){0};
    for (uint32_t place = 0; place < PEOPLE_OWNERS_MAX; place++) {
        core_str_t name = venue_people_name(people, clubd_page_owner(facts->ports, place));
        if (name.len == 0) continue;
        core_buf_put_str(&names, core_str_from_cstr(core_buf_len(&names) > 0 ? ", " : ""));
        core_buf_put_str(&names, name);
    }
    return core_buf_overflow(&names) ? (core_str_t){0} : core_buf_str(&names);
}

static uint32_t plan_menu_place(clubd_plan_desk *desk, const may_asking *asking, const clubd_pages *pages, uint32_t index) {
    const clubd_page_about *about = &pages->about[index];
    const pageaddress_row *with = about->menu_with_place == 0 ? NULL : clubd_pages_row(pages, about->menu_with);
    return with != NULL && clubd_plan_leads_in(desk, asking, with) ? about->menu_with_place : about->menu_place;
}

static uint32_t plan_menu_rank(clubd_plan_desk *desk, const may_asking *asking, const clubd_pages *pages, uint32_t index) {
    return plan_menu_place(desk, asking, pages, index) * (uint32_t)PAGEADDRESS_ROWS_MAX + index;
}

static uint32_t plan_menu_next(clubd_plan_desk *desk, const may_asking *asking, const clubd_pages *pages, uint32_t after) {
    uint32_t best = pages->count;
    for (uint32_t index = 0; index < pages->count; index++) {
        if (pages->about[index].menu_place == 0 || plan_menu_rank(desk, asking, pages, index) <= after) continue;
        if (best == pages->count || plan_menu_rank(desk, asking, pages, index) < plan_menu_rank(desk, asking, pages, best)) best = index;
    }
    return best;
}

static uint8_t plan_menu_mark(const clubd_plan_desk *desk, const clubd_try *tried, const pageaddress_row *row) {
    return clubd_try_is(tried, SCREENBOOK_PAGE, core_str_from_cstr(row->name)) ? desk->now.marks.menu : 0;
}

static uint32_t plan_alarms(const clubd_plan_facts *facts, const char *page) {
    if (!plan_named(page, "system")) return 0;
    const watchbook_state *book = clubd_page_state(facts->ports, "notify.watch", sizeof(watchbook_state));
    return book == NULL ? 0 : book->open_count;
}

static blockpage_entry plan_entry(const clubd_plan_facts *facts, const pageaddress_row *row, const char *icon, uint8_t mark) {
    const uint32_t alarms = plan_alarms(facts, row->name);
    return (blockpage_entry){.address = core_str_from_cstr(row->pattern), .title = core_str_from_cstr(row->title), .icon = core_str_from_cstr(icon),
                             .says = row->says == NULL ? (core_str_t){0} : core_str_from_cstr(row->says), .badge = alarms, .counts = alarms > 0, .mark = mark};
}

static void plan_menu(clubd_plan_desk *desk, const clubd_plan_asked *asked, blockpage_page *page) {
    const may_asking *asking = asked->ask->asking;
    const clubd_pages *pages = plan_table(desk);
    page->entries = desk->now.entries;
    uint32_t index = plan_menu_next(desk, asking, pages, 0);
    while (index < pages->count && page->entry_count < BLOCKPAGE_ENTRIES) {
        const pageaddress_row *row = &pages->rows[index];
        const clubd_page_about *about = &pages->about[index];
        if (clubd_plan_leads_in(desk, asking, row)) {
            desk->now.entries[page->entry_count] = plan_entry(asked->facts, row, about->icon, plan_menu_mark(desk, &asked->facts->tried, row));
            page->entry_count++;
        }
        index = plan_menu_next(desk, asking, pages, plan_menu_rank(desk, asking, pages, index));
    }
}

static bool plan_link_opens(const clubd_plan_facts *facts, const may_person *person, const root_page_link *link) {
    if (facts->viewer) return core_str_eq(link->name, core_str_from_cstr("site")) && clubd_page_link_met(link, false);
    return clubd_page_link_met(link, (person->flags & MAY_IS_OWNER) != 0);
}

static bool plan_links(clubd_plan_desk *desk, const clubd_plan_facts *facts, const may_person *person, blockpage_page *page) {
    bool outside = false;
    page->links = desk->now.links;
    for (size_t index = 0; index < facts->link_count && index < ROOT_PAGE_LINKS; index++) {
        const root_page_link *link = &facts->links[index];
        if (!plan_link_opens(facts, person, link)) continue;
        const bool is_store = core_str_eq(link->name, core_str_from_cstr("store"));
        if (is_store) {
            page->link_count += core_at_most_u32(
                clubd_page_store_links(link->address, facts->keys, &desk->now.store, &desk->now.links[page->link_count]),
                CLUBD_STORE_LINKS);
        }
        if (is_store) continue;
        desk->now.links[page->link_count] = (blockpage_link){.name = link->name, .address = link->address};
        page->link_count++;
        outside = outside || !core_str_eq(link->name, core_str_from_cstr("shift_sheet"));
    }
    return outside;
}

static void plan_head(clubd_plan_desk *desk, const clubd_plan_asked *asked, blockpage_page *page) {
    const pageaddress *address = asked->address;
    const pageaddress_row *above = address->row->parent == NULL ? NULL : clubd_plan_row_in(desk, address->row->parent);
    size_t clock = words_clock_text(asked->ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S, desk->now.clock, sizeof desk->now.clock);
    page->as_of = (core_str_t){desk->now.clock, clock};
    page->owners = plan_owners(desk, asked->facts);
    page->next_answered = true;
    page->lists_pages = plan_named(address->row->name, "menu");
    page->empty = core_str_from_cstr(page->lists_pages ? "No other pages are set here yet." : "There is nothing here to show you now.");
    if (above != NULL && above->parent != NULL) page->under = core_str_from_cstr(clubd_plan_row_in(desk, above->parent)->pattern);
    if (clubd_page_is_month(address->row) || (clubd_page_is_money_of_night(address->row) && !clubd_plan_page_off(desk, "money"))) {
        page->under = core_str_from_cstr("/money");
    }
    if (above != NULL) page->back = (blockpage_way){.address = clubd_page_back(desk, above, address), .says = core_str_from_cstr(above->title)};
}

static void plan_note(clubd_plan_desk *desk, blockpage_page *page, const blockpage_note *note) {
    if (page->note_count == CLUBD_PLAN_NOTES) return;
    desk->now.notes[page->note_count] = *note;
    page->notes = desk->now.notes;
    page->note_count++;
}

static void plan_first_notes(clubd_plan_desk *desk, const clubd_plan_facts *facts, blockpage_page *page) {
    if (facts->viewer) return;
    if (facts->note.len > 0) plan_note(desk, page, &(blockpage_note){.name = core_str_from_cstr("practice"), .words = facts->note});
}

enum { PLAN_VALUE_NIGHT = 0, PLAN_VALUE_MONTH, PLAN_VALUE_THING, PLAN_VALUES };

static void plan_put_values(clubd_plan_desk *desk, const pageaddress *address, pageblocks_plan *plan) {
    plan->values[PLAN_VALUE_NIGHT] = (pageblocks_value){.name = core_str_from_cstr("night"), .value = {desk->now.night, sizeof desk->now.night}};
    plan->values[PLAN_VALUE_MONTH] = (pageblocks_value){.name = core_str_from_cstr("month"), .value = core_str_from_cstr(desk->now.month)};
    plan->value_count = PLAN_VALUE_THING;
    if (address->path_count != 1) return;
    plan->values[PLAN_VALUE_THING] = (pageblocks_value){.name = core_str_from_cstr("thing"), .value = address->path[0]};
    plan->value_count = PLAN_VALUES;
}

static core_str_t plan_person(const clubd_plan_facts *facts, const may_person *person) {
    if (facts->viewer) return core_str_from_cstr("Viewer, look only");
    return venue_people_name(clubd_page_people(facts->ports), person->person);
}

static void plan_begin(clubd_plan_desk *desk, const clubd_plan_asked *asked, const may_person *person, pageblocks_plan *plan) {
    blockpage_page *page = &plan->page;
    memset(&desk->now, 0, sizeof desk->now);
    page->wide = asked->ask->wide;
    page->person = plan_person(asked->facts, person);
    plan_first_notes(desk, asked->facts, page);
    clubd_plan_strip(desk, asked, plan);
    plan_menu(desk, asked, page);
}

static bool plan_blocks(clubd_plan_desk *desk, const clubd_plan_asked *asked, const screenfile_page *page, pageblocks_plan *plan) {
    const clubd_plan_facts *facts = asked->facts;
    const may_person *person = clubd_plan_asker(asked->ask->asking);
    const clubd_blocks_ask blocks = {.program = &desk->screens->program.program, .facts = facts, .asking = asked->ask->asking,
                                     .page = page, .marks = &desk->now.marks, .outside = plan_links(desk, facts, person, &plan->page),
                                     .choice = plan_choice_of(desk, page->address.name, &facts->tried, facts->shelf), .page_state = desk->now.page_state};
    if (!clubd_plan_blocks(&blocks, plan, &desk->now.blocks)) return false;
    if ((person->flags & MAY_IS_OWNER) == 0 || facts->viewer) return true;
    for (uint32_t index = 0; index < desk->now.blocks.note_count; index++) plan_note(desk, &plan->page, &desk->now.blocks.notes[index]);
    return true;
}

static bool plan_day(clubd_plan_desk *desk, const pageaddress *address, const pageblocks_ask *ask, int32_t *day) {
    return plan_night(desk, address, ask, day) && clubd_page_month(address, *day, desk->now.month);
}

pageblocks_found clubd_plan_page_in(clubd_plan_desk *desk, const clubd_plan_asked *asked, pageblocks_plan *plan) {
    const pageaddress *address = asked->address;
    const pageblocks_ask *ask = asked->ask;
    const may_person *person = clubd_plan_asker(ask->asking);
    const screenfile_desk reading = {.program = &desk->screens->program.program, .room = plan->room, .scratch = plan->scratch};
    int32_t day = 0;
    if (person == NULL) return PAGEBLOCKS_NO_PAGE;
    plan_begin(desk, asked, person, plan);
    if (address == NULL || clubd_plan_page_off(desk, address->row->name) || !plan_opens(ask->asking, address->row->name)) return PAGEBLOCKS_NO_PAGE;
    const clubd_choice choice = plan_choice_of(desk, address->row->name, &asked->facts->tried, asked->facts->shelf);
    const screenfile_page *page = clubd_plan_document(&reading, &choice, core_str_from_cstr(address->row->name), &desk->now.page_state);
    if (page == NULL || !clubd_plan_sees(ask->asking, &page->need) || !plan_day(desk, address, ask, &day)) return PAGEBLOCKS_NO_PAGE;
    plan_head(desk, asked, &plan->page);
    plan->page.title = plan_title(desk, page, ask, day);
    plan->page.small_title = address->row->parent == NULL && !clubd_page_is_month(address->row);
    plan_put_values(desk, address, plan);
    return plan_blocks(desk, asked, page, plan) ? PAGEBLOCKS_PAGE : PAGEBLOCKS_NO_PAGE;
}
