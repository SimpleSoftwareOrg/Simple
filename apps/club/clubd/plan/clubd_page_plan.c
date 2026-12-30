#include "apps/club/clubd/plan/clubd_page_plan.h"

#include <string.h>

#include "apps/club/clubd/plan/clubd_page_blocks_plan.h"
#include "apps/club/clubd/plan/clubd_page_need.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/plan/clubd_page_store.h"
#include "apps/club/clubd/plan/clubd_page_ways.h"
#include "apps/club/face/pages.h"
#include "apps/club/face/reach/face_states.h"
#include "apps/club/screens/clubd_pages.h"
#include "apps/club/screens/clubd_screens.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/words/words.h"
#include "systems/front/shared/watchbook/watchbook.h"
#include "systems/front/system/front_needs.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { PLAN_NARROW_BELOW = 360, PLAN_NOTES = 2 + CLUBD_BLOCKS_NOTES, PLAN_OFF_PAGES = 9 };

typedef struct plan_room {
    clubd_blocks_room blocks;
    clubd_try_note tried;
    blockpage_entry entries[BLOCKPAGE_ENTRIES];
    blockpage_link links[ROOT_PAGE_LINKS + CLUBD_STORE_LINKS];
    clubd_store_room store;
    blockpage_note notes[PLAN_NOTES];
    char title[CLUBD_PAGE_TITLE_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    char night[WORDS_DATE_BYTES];
    char month[WORDS_MONTH_BYTES + 1];
    char owners[BLOCKPAGE_OWNERS_BYTES];
    uint8_t page_state;
} plan_room;

pageblocks_rules clubd_plan_rules = {.documents = &club_documents, .needs = &front_needs,
                                           .classes = club_class_needs, .class_words = club_class_words,
                                           .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S,
                                           .viewer_classes = 1U << ROWS_CLASS_OPEN | 1U << ROWS_CLASS_MONEY};

static const may_person plan_viewer = {.flags = MAY_IS_ACTIVE | MAY_IS_OWNER};
static const char *const plan_viewer_pages[] = {"tonight", "nights", "night", "shifts", "bar", "group",
                                                "product", "knowhow", "article", "posts", "post", "menu"};
const char *const clubd_plan_off_names[CLUBD_PLAN_OFF_NAMES] = {"/nights", "/shifts", "/bar", "/knowhow", "/posts", "/night/{night}/money",
                                                             "/money/{month}", "costs"};

typedef struct plan_off_page {
    const char *page;
    uint32_t bit;
} plan_off_page;

static const plan_off_page plan_off_pages[PLAN_OFF_PAGES] = {{"nights", 0}, {"shifts", 1}, {"bar", 2}, {"knowhow", 3}, {"posts", 4},
                                                             {"money_night", 5}, {"sold_night", 5}, {"money", 6}, {"money_month", 6}};

static const clubd_pages *plan_pages;
static const screenbook_book *plan_book;
static const char *plan_closed[PLAN_OFF_PAGES];
static plan_room plan_now;
static bool plan_off_costs;

static bool plan_named(const char *name, const char *wanted) {
    return strcmp(name, wanted) == 0;
}

bool clubd_plan_fresh(const screenbook_book *book) {
    plan_book = book;
    plan_pages = clubd_pages_live(book);
    clubd_plan_rules.addresses = plan_pages == NULL ? NULL : plan_pages->rows;
    clubd_plan_rules.address_count = plan_pages == NULL ? 0 : plan_pages->count;
    return plan_pages != NULL;
}

uint64_t clubd_plan_changes(void) {
    return plan_pages == NULL ? 0 : plan_pages->changes;
}

static const clubd_pages *plan_table(void) {
    static const clubd_pages none;
    if (plan_pages != NULL && plan_pages->made) return plan_pages;
    return clubd_plan_fresh(plan_book) ? plan_pages : &none;
}

const pageaddress_row *clubd_plan_row(const char *page) {
    return clubd_pages_row(plan_table(), page);
}

void clubd_plan_off_set(uint64_t off_bits) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < PLAN_OFF_PAGES; index++) {
        if ((off_bits >> plan_off_pages[index].bit & 1) == 0) continue;
        plan_closed[count] = plan_off_pages[index].page;
        count++;
    }
    clubd_pages_live_close(plan_closed, count);
    plan_off_costs = (off_bits >> (CLUBD_PLAN_OFF_NAMES - 1) & 1) != 0;
}

bool clubd_plan_costs_off(void) {
    return plan_off_costs;
}

bool clubd_plan_page_off(const char *page) {
    const clubd_page_about *about = clubd_pages_about(plan_table(), page);
    return about != NULL && about->closed;
}

static bool plan_read_address(core_str_t address, pageaddress *found) {
    const clubd_pages *pages = plan_table();
    return pageaddress_read(pages->rows, pages->count, address, found) && !clubd_plan_page_off(found->row->name);
}

core_str_t clubd_plan_name(core_str_t address) {
    pageaddress found;
    if (!plan_read_address(address, &found) || !clubd_pages_about(plan_table(), found.row->name)->built_in) return core_str_from_cstr("other");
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

bool clubd_plan_leads(const may_asking *asking, const pageaddress_row *page) {
    const clubd_page_about *about = clubd_pages_about(plan_table(), page->name);
    return about != NULL && !about->closed && plan_opens(asking, page->name) && clubd_plan_sees(asking, &about->need);
}

static uint32_t plan_homes_read(const face_look *look) {
    const char *const *names;
    uint32_t count = face_states_of(look, &names);
    uint32_t homes = 0;
    for (uint32_t index = 0; index < count; index++) homes |= clubd_page_home(names[index]);
    return homes;
}

static uint32_t plan_homes_text(const screenfile_desk *desk, screenshelf *shelf, core_str_t name, core_str_t text) {
    screenfile_glance glance;
    uint32_t homes = 0;
    const screenfile_ask ask = clubd_plan_ask(name, text);
    if (!screenshelf_glance(shelf, desk, &ask, &glance)) return 0;
    for (uint32_t index = 0; index < glance.look_count; index++) homes |= plan_homes_read(glance.looks[index]);
    return homes;
}

static uint32_t plan_homes_block(const screenfile_desk *desk, const clubd_choice *choice, core_str_t name) {
    core_str_t texts[CLUBD_PLAN_TEXTS] = {0};
    uint32_t count = clubd_plan_texts(choice, SCREENBOOK_BLOCK, name, texts);
    uint32_t homes = 0;
    for (uint32_t index = 0; index < count; index++) homes |= plan_homes_text(desk, choice->shelf, name, texts[index]);
    return homes;
}

static uint32_t plan_homes_listed(const screenfile_desk *desk, const clubd_choice *choice, const screenfile_ask *ask) {
    size_t mark = core_arena_mark(desk->room);
    const screenfile_page *page = screenshelf_page(choice->shelf, desk, ask);
    uint32_t homes = 0;
    for (uint32_t index = 0; page != NULL && index < page->entry_count; index++) {
        homes |= plan_homes_block(desk, choice, core_str_from_cstr(page->entries[index].block));
    }
    return core_arena_reset_to(desk->room, mark) ? homes : 0;
}

static clubd_choice plan_choice_of(const char *page, const clubd_try *tried, screenshelf *shelf) {
    const clubd_page_about *about = clubd_pages_about(plan_table(), page);
    return (clubd_choice){.book = plan_book, .tried = tried, .shelf = shelf, .page_kept = about != NULL && about->kept};
}

static uint32_t plan_homes_page(const char *page, const clubd_try *tried, screenshelf *shelf) {
    uint32_t homes = clubd_page_home("venue.people");
    core_arena_t room;
    core_arena_t scratch;
    screenfile_desk desk;
    core_str_t texts[CLUBD_PLAN_TEXTS] = {0};
    const clubd_choice choice = plan_choice_of(page, tried, shelf);
    uint32_t count = clubd_plan_texts(&choice, SCREENBOOK_PAGE, core_str_from_cstr(page), texts);
    clubd_screens_desk(&desk, &room, &scratch);
    if (tried->given && tried->kind == SCREENBOOK_BLOCK) homes |= plan_homes_block(&desk, &choice, tried->found.name);
    for (uint32_t index = 0; index < count; index++) {
        homes |= plan_homes_listed(&desk, &choice, &(screenfile_ask){.name = core_str_from_cstr(page), .text = texts[index]});
    }
    return homes;
}

uint32_t clubd_plan_homes(const char *page) {
    return plan_homes_page(page, &(clubd_try){0}, NULL);
}

uint32_t clubd_plan_homes_at(core_str_t address, const clubd_try *tried, screenshelf *shelf) {
    pageaddress found;
    char name[SCREENFILE_NAME_BYTES + 1];
    core_buf_t out;
    if (plan_read_address(address, &found)) return plan_homes_page(found.row->name, tried, shelf);
    if (!tried->given || tried->kind != SCREENBOOK_PAGE || !core_buf_init(&out, name, sizeof name)) return plan_homes_page("", &(clubd_try){0}, shelf);
    core_buf_put_str(&out, tried->found.name);
    return plan_homes_page(core_buf_cstr(&out), tried, shelf);
}

bool clubd_plan_tried(const clubd_plan_facts *facts, const pageblocks_ask *ask, pageblocks_plan *plan) {
    const screenfile_desk desk = {.program = clubd_program(), .room = plan->room, .scratch = plan->scratch};
    if (!facts->tried.given || facts->tried.kind != SCREENBOOK_PAGE) return false;
    const screenfile_page *page = screenshelf_page(facts->shelf, &desk, &(screenfile_ask){.name = facts->tried.found.name, .text = facts->tried.found.text});
    if (page == NULL || clubd_plan_row(page->address.name) != NULL) return false;
    return pageaddress_read(&page->address, 1, ask->address, &plan->address);
}

static bool plan_night(const pageaddress *address, const pageblocks_ask *ask, int32_t *day) {
    bool given = clubd_page_is_night(address->row) && address->path_count == 1;
    *day = words_shown_day(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (given && (!eutime_day_from_text(address->path[0], day) || *day <= 0 || *day > WORDS_LAST_DAY)) return false;
    return words_date_text(*day, plan_now.night, sizeof plan_now.night) == sizeof plan_now.night;
}

static core_str_t plan_title(const screenfile_page *page, const pageblocks_ask *ask, int32_t day) {
    core_str_t plain = core_str_from_cstr(page->address.title);
    if (page->short_title[0] != '\0' && ask->wide < BLOCKPAGE_NARROW_BELOW) return core_str_from_cstr(page->short_title);
    if (clubd_page_is_month(&page->address)) return clubd_page_month_title(plan_now.month, plan_now.title, sizeof plan_now.title);
    if (!clubd_page_is_night(&page->address)) return plain;
    char year[WORDS_YEAR_BYTES];
    int32_t today = words_shown_day(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    core_buf_t title;
    if (!core_buf_init(&title, plan_now.title, sizeof plan_now.title)) return plain;
    core_str_t words = clubd_page_day_title(&page->address, day, ask->wide < PLAN_NARROW_BELOW, &title);
    if (words.ptr != plan_now.title) return words;
    core_buf_put_str(&title, (core_str_t){year, words_other_year(day, today, year, sizeof year)});
    return core_buf_overflow(&title) ? words : core_buf_str(&title);
}

static core_str_t plan_owners(const clubd_plan_facts *facts) {
    const venue_people_people *people = clubd_page_people(facts->memory);
    core_buf_t names;
    if (!core_buf_init(&names, plan_now.owners, sizeof plan_now.owners)) return (core_str_t){0};
    for (uint32_t place = 0; place < PEOPLE_OWNERS_MAX; place++) {
        core_str_t name = venue_people_name(people, clubd_page_owner(facts->memory, place));
        if (name.len == 0) continue;
        core_buf_put_str(&names, core_str_from_cstr(core_buf_len(&names) > 0 ? ", " : ""));
        core_buf_put_str(&names, name);
    }
    return core_buf_overflow(&names) ? (core_str_t){0} : core_buf_str(&names);
}

static uint32_t plan_menu_place(const may_asking *asking, const clubd_pages *pages, uint32_t index) {
    const clubd_page_about *about = &pages->about[index];
    const pageaddress_row *with = about->menu_with_place == 0 ? NULL : clubd_pages_row(pages, about->menu_with);
    return with != NULL && clubd_plan_leads(asking, with) ? about->menu_with_place : about->menu_place;
}

static uint32_t plan_menu_rank(const may_asking *asking, const clubd_pages *pages, uint32_t index) {
    return plan_menu_place(asking, pages, index) * (uint32_t)PAGEADDRESS_ROWS_MAX + index;
}

static uint32_t plan_menu_next(const may_asking *asking, const clubd_pages *pages, uint32_t after) {
    uint32_t best = pages->count;
    for (uint32_t index = 0; index < pages->count; index++) {
        if (pages->about[index].menu_place == 0 || plan_menu_rank(asking, pages, index) <= after) continue;
        if (best == pages->count || plan_menu_rank(asking, pages, index) < plan_menu_rank(asking, pages, best)) best = index;
    }
    return best;
}

static uint32_t plan_alarms(const clubd_plan_facts *facts, const char *page) {
    if (!plan_named(page, "system")) return 0;
    const watchbook_state *book = clubd_page_state(facts->memory, "notify.watch", sizeof(watchbook_state));
    return book == NULL ? 0 : book->open_count;
}

static void plan_menu(const clubd_plan_facts *facts, const may_asking *asking, blockpage_page *page) {
    const clubd_pages *pages = plan_table();
    page->entries = plan_now.entries;
    uint32_t index = plan_menu_next(asking, pages, 0);
    while (index < pages->count && page->entry_count < BLOCKPAGE_ENTRIES) {
        const pageaddress_row *row = &pages->rows[index];
        const clubd_page_about *about = &pages->about[index];
        if (clubd_plan_leads(asking, row)) {
            plan_now.entries[page->entry_count] = (blockpage_entry){.address = core_str_from_cstr(row->pattern),
                                                                    .title = core_str_from_cstr(row->title),
                                                                    .icon = core_str_from_cstr(about->icon),
                                                                    .says = row->says == NULL ? (core_str_t){0} : core_str_from_cstr(row->says),
                                                                    .badge = plan_alarms(facts, row->name)};
            plan_now.entries[page->entry_count].counts = plan_now.entries[page->entry_count].badge > 0;
            page->entry_count++;
        }
        index = plan_menu_next(asking, pages, plan_menu_rank(asking, pages, index));
    }
}

static bool plan_link_opens(const clubd_plan_facts *facts, const may_person *person, const root_page_link *link) {
    if (facts->viewer) return core_str_eq(link->name, core_str_from_cstr("site")) && clubd_page_link_met(link, false);
    return clubd_page_link_met(link, (person->flags & MAY_IS_OWNER) != 0);
}

static bool plan_links(const clubd_plan_facts *facts, const may_person *person, blockpage_page *page) {
    bool outside = false;
    page->links = plan_now.links;
    for (size_t index = 0; index < facts->link_count && index < ROOT_PAGE_LINKS; index++) {
        const root_page_link *link = &facts->links[index];
        if (!plan_link_opens(facts, person, link)) continue;
        const bool is_store = core_str_eq(link->name, core_str_from_cstr("store"));
        if (is_store) page->link_count += clubd_page_store_links(link->address, facts->keys, &plan_now.store, &plan_now.links[page->link_count]) & UINT32_MAX;
        if (is_store) continue;
        plan_now.links[page->link_count] = (blockpage_link){.name = link->name, .address = link->address};
        page->link_count++;
        outside = outside || !core_str_eq(link->name, core_str_from_cstr("shift_sheet"));
    }
    return outside;
}

static void plan_head(const clubd_plan_facts *facts, const pageaddress *address, const pageblocks_ask *ask, blockpage_page *page) {
    const pageaddress_row *above = address->row->parent == NULL ? NULL : clubd_plan_row(address->row->parent);
    size_t clock = words_clock_text(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S, plan_now.clock, sizeof plan_now.clock);
    page->as_of = (core_str_t){plan_now.clock, clock};
    page->owners = plan_owners(facts);
    page->next_answered = true;
    page->lists_pages = plan_named(address->row->name, "menu");
    page->empty = core_str_from_cstr(page->lists_pages ? "No other pages are set here yet." : "There is nothing here to show you now.");
    if (above != NULL && above->parent != NULL) page->under = core_str_from_cstr(clubd_plan_row(above->parent)->pattern);
    if (clubd_page_is_month(address->row) || (clubd_page_is_money_of_night(address->row) && !clubd_plan_page_off("money"))) {
        page->under = core_str_from_cstr("/money");
    }
    if (above != NULL) page->back = (blockpage_way){.address = clubd_page_back(above, address), .says = core_str_from_cstr(above->title)};
}

static void plan_note(blockpage_page *page, const blockpage_note *note) {
    if (page->note_count == PLAN_NOTES) return;
    plan_now.notes[page->note_count] = *note;
    page->notes = plan_now.notes;
    page->note_count++;
}

static void plan_first_notes(const clubd_plan_facts *facts, blockpage_page *page) {
    blockpage_note tried;
    if (facts->viewer) return;
    if (clubd_try_note_of(&facts->tried, &plan_now.tried, &tried)) plan_note(page, &tried);
    if (facts->note.len > 0) plan_note(page, &(blockpage_note){.name = core_str_from_cstr("practice"), .words = facts->note});
}

enum { PLAN_VALUE_NIGHT = 0, PLAN_VALUE_MONTH, PLAN_VALUE_THING, PLAN_VALUES };

static void plan_put_values(const pageaddress *address, pageblocks_plan *plan) {
    plan->values[PLAN_VALUE_NIGHT] = (pageblocks_value){.name = core_str_from_cstr("night"), .value = {plan_now.night, sizeof plan_now.night}};
    plan->values[PLAN_VALUE_MONTH] = (pageblocks_value){.name = core_str_from_cstr("month"), .value = core_str_from_cstr(plan_now.month)};
    plan->value_count = PLAN_VALUE_THING;
    if (address->path_count != 1) return;
    plan->values[PLAN_VALUE_THING] = (pageblocks_value){.name = core_str_from_cstr("thing"), .value = address->path[0]};
    plan->value_count = PLAN_VALUES;
}

static core_str_t plan_person(const clubd_plan_facts *facts, const may_person *person) {
    if (facts->viewer) return core_str_from_cstr("Viewer, look only");
    return venue_people_name(clubd_page_people(facts->memory), person->person);
}

static void plan_begin(const clubd_plan_facts *facts, const may_person *person, const pageblocks_ask *ask, blockpage_page *page) {
    memset(&plan_now, 0, sizeof plan_now);
    page->wide = ask->wide;
    page->person = plan_person(facts, person);
    plan_first_notes(facts, page);
    plan_menu(facts, ask->asking, page);
}

static bool plan_blocks(const clubd_plan_facts *facts, const screenfile_page *page, const pageblocks_ask *ask, pageblocks_plan *plan) {
    const may_person *person = clubd_plan_asker(ask->asking);
    const clubd_blocks_ask asked = {.facts = facts, .asking = ask->asking, .page = page, .outside = plan_links(facts, person, &plan->page),
                                    .choice = plan_choice_of(page->address.name, &facts->tried, facts->shelf), .page_state = plan_now.page_state};
    if (!clubd_plan_blocks(&asked, plan, &plan_now.blocks)) return false;
    if ((person->flags & MAY_IS_OWNER) == 0 || facts->viewer) return true;
    for (uint32_t index = 0; index < plan_now.blocks.note_count; index++) plan_note(&plan->page, &plan_now.blocks.notes[index]);
    return true;
}

static bool plan_day(const pageaddress *address, const pageblocks_ask *ask, int32_t *day) {
    return plan_night(address, ask, day) && clubd_page_month(address, *day, plan_now.month);
}

pageblocks_found clubd_plan_page(const clubd_plan_facts *facts, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    const may_person *person = clubd_plan_asker(ask->asking);
    const screenfile_desk desk = {.program = clubd_program(), .room = plan->room, .scratch = plan->scratch};
    int32_t day = 0;
    if (person == NULL) return PAGEBLOCKS_NO_PAGE;
    plan_begin(facts, person, ask, &plan->page);
    if (address == NULL || clubd_plan_page_off(address->row->name) || !plan_opens(ask->asking, address->row->name)) return PAGEBLOCKS_NO_PAGE;
    const clubd_choice choice = plan_choice_of(address->row->name, &facts->tried, facts->shelf);
    const screenfile_page *page = clubd_plan_document(&desk, &choice, core_str_from_cstr(address->row->name), &plan_now.page_state);
    if (page == NULL || !clubd_plan_sees(ask->asking, &page->need) || !plan_day(address, ask, &day)) return PAGEBLOCKS_NO_PAGE;
    plan_head(facts, address, ask, &plan->page);
    plan->page.title = plan_title(page, ask, day);
    plan->page.small_title = address->row->parent == NULL && !clubd_page_is_month(address->row);
    plan_put_values(address, plan);
    return plan_blocks(facts, page, ask, plan) ? PAGEBLOCKS_PAGE : PAGEBLOCKS_NO_PAGE;
}
