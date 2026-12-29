#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_ways.h"

#include <string.h>

#include "apps/club/clubd/plan/clubd_page_need.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/plan/clubd_page_store.h"
#include "apps/club/face/addresses.h"
#include "apps/club/face/face_bar_words.h"
#include "apps/club/face/reach/face_blocks_at.h"
#include "apps/club/face/reach/face_costs.h"
#include "apps/club/face/face_day_words.h"
#include "apps/club/face/face_knowhow_words.h"
#include "apps/club/face/face_money_words.h"
#include "apps/club/face/face_posts_words.h"
#include "apps/club/face/reach/face_states.h"
#include "apps/club/face/pages.h"
#include "apps/club/face/screens/screens_blocks.h"
#include "lib/fmt/eutime/eutime.h"
#include "lib/view/screenmerge/screenmerge.h"
#include "lib/view/words/words.h"
#include "systems/front/system/front_needs.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { PLAN_SHEET_BYTES = 1024, PLAN_KEY_BYTES = 8, PLAN_CALM_BYTES = 64, PLAN_NARROW_BELOW = 360 };

typedef struct plan_bound {
    pageblocks_part part;
    pageblocks_bound bound;
} plan_bound;

typedef struct plan_room {
    screenmerge_room merge;
    screenmerge_page laid;
    blockpage_entry entries[CLUB_AREAS];
    blockpage_link links[ROOT_PAGE_LINKS + CLUBD_STORE_LINKS];
    clubd_store_room store;
    blockpage_note note;
    pageblocks_words calm[BLOCKPAGE_BLOCKS];
    char calm_text[BLOCKPAGE_BLOCKS][PLAN_CALM_BYTES];
    char keys[BLOCKPAGE_BLOCKS][PLAN_KEY_BYTES];
    char title[CLUBD_PAGE_TITLE_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    char night[WORDS_DATE_BYTES];
    char month[WORDS_MONTH_BYTES + 1];
    char owners[BLOCKPAGE_OWNERS_BYTES];
    const char *alone;
    const char *page;
    bool narrow;
    uint8_t reserved[7];
} plan_room;

const pageblocks_rules clubd_plan_rules = {.addresses = club_addresses, .documents = &club_documents, .needs = &front_needs,
                                           .classes = club_class_needs, .class_words = club_class_words,
                                           .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S, .address_count = CLUB_ADDRESSES,
                                           .viewer_classes = 1U << ROWS_CLASS_OPEN | 1U << ROWS_CLASS_MONEY};

static const may_person plan_viewer = {.flags = MAY_IS_ACTIVE | MAY_IS_OWNER};
static const char *const plan_viewer_pages[] = {"tonight", "nights", "night", "shifts", "bar", "group",
                                                "product", "knowhow", "article", "posts", "post", "menu"};
const char *const clubd_plan_off_names[CLUBD_PLAN_OFF_NAMES] = {"/nights", "/shifts", "/bar", "/knowhow", "/posts", "/night/{night}/money",
                                                             "/money/{month}", "costs"};

static plan_bound plan_blocks[FACE_BLOCKS_ALL];
static plan_bound plan_narrow[FACE_BLOCKS_ALL];
static screenblock_drawn plan_narrow_drawn[FACE_BLOCKS_ALL];
static screenblock_drawn plan_pressed_drawn[FACE_BLOCKS_ALL];
static plan_room plan_now;
static uint64_t plan_off_pages;
static bool plan_off_costs;

static bool plan_named(const char *name, const char *wanted) {
    return strcmp(name, wanted) == 0;
}

static uint64_t plan_off_seed(uint64_t off_bits) {
    uint64_t closed = 0;
    for (uint32_t bit = 0; bit < CLUBD_PLAN_OFF_NAMES; bit++) {
        if ((off_bits & (UINT64_C(1) << bit)) == 0) continue;
        for (uint32_t index = 0; index < CLUB_ADDRESSES; index++) {
            if (clubd_page_closes(clubd_plan_off_names[bit], &club_addresses[index])) closed |= UINT64_C(1) << index;
        }
    }
    return closed;
}

static bool plan_parent_closed(const pageaddress_row *row, uint64_t closed) {
    if (row->parent == NULL) return false;
    for (uint32_t index = 0; index < CLUB_ADDRESSES; index++) {
        if (plan_named(club_addresses[index].name, row->parent)) return (closed & (UINT64_C(1) << index)) != 0;
    }
    return false;
}

void clubd_plan_off_set(uint64_t off_bits) {
    uint64_t closed = plan_off_seed(off_bits);
    uint64_t before = 0;
    for (uint32_t pass = 0; pass < CLUB_ADDRESSES && closed != before; pass++) {
        before = closed;
        for (uint32_t index = 0; index < CLUB_ADDRESSES; index++) {
            if (plan_parent_closed(&club_addresses[index], before)) closed |= UINT64_C(1) << index;
        }
    }
    plan_off_pages = closed;
    plan_off_costs = (off_bits >> (CLUBD_PLAN_OFF_NAMES - 1) & 1) != 0;
}

bool clubd_plan_costs_off(void) {
    return plan_off_costs;
}

bool clubd_plan_page_off(const char *page) {
    if (page == NULL || plan_off_pages == 0) return false;
    for (uint32_t index = 0; index < CLUB_ADDRESSES; index++) {
        if (plan_named(club_addresses[index].name, page)) return (plan_off_pages & (UINT64_C(1) << index)) != 0;
    }
    return false;
}

static const pageblocks_words *plan_know_words_of(const char *block) {
    if (plan_named(block, "articles")) return face_words_articles;
    if (plan_named(block, "must_read")) return face_words_must_read;
    if (plan_named(block, "waits")) return face_words_waits;
    if (plan_named(block, "next_shift")) return face_words_my_shifts;
    if (plan_named(block, "earlier_nights")) return face_words_earlier;
    if (face_money_words_of(block) != NULL) return face_money_words_of(block);
    return plan_named(block, "article") ? face_words_article : face_posts_words_of(block, false);
}

static const pageblocks_words *plan_words_of(const char *block) {
    const pageblocks_words *know = plan_know_words_of(block);
    if (know != NULL || plan_named(block, "links")) return know;
    if (plan_named(block, "categories")) return face_words_categories;
    if (plan_named(block, "products")) return face_words_products;
    if (plan_named(block, "product")) return face_words_product;
    if (plan_named(block, "till_changes")) return face_words_till_changes;
    if (plan_named(block, "coming")) return face_words_coming;
    if (plan_named(block, "next_nights")) return face_words_coming_later;
    return plan_named(block, "my_shifts") ? face_words_my_shifts : face_words_night;
}

static const screenblock_row *plan_row_of(const char *block) {
    for (size_t index = 0; index < screens_blocks.row_count; index++) {
        if (plan_named(screens_blocks.rows[index].name, block)) return &screens_blocks.rows[index];
    }
    return NULL;
}

static const screenblock_drawn *plan_drawn_of(uint32_t index, bool knowhow_pressed) {
    const screenblock_drawn *drawn = face_block_at(index);
    if (!knowhow_pressed || drawn->pressed == NULL) return drawn;
    plan_pressed_drawn[index] = *drawn;
    plan_pressed_drawn[index].document = drawn->pressed;
    return &plan_pressed_drawn[index];
}

static bool plan_bind_one(uint32_t index, const screenblock_drawn *drawn, core_arena_t *arena) {
    const screenblock_row *row = plan_row_of(drawn->name);
    if (row == NULL) return false;
    plan_blocks[index].part = (pageblocks_part){.drawn = drawn, .words = plan_words_of(drawn->name), .settings = row->settings,
                                                .setting_count = row->setting_count};
    return pageblocks_bind(&plan_blocks[index].bound, &plan_blocks[index].part, &club_documents, arena);
}

static bool plan_bind_narrow(uint32_t index, core_arena_t *arena) {
    const screenblock_drawn *drawn = face_block_at(index);
    if (drawn->narrow == NULL) return true;
    plan_narrow_drawn[index] = *drawn;
    plan_narrow_drawn[index].document = drawn->narrow;
    plan_narrow[index].part = plan_blocks[index].part;
    plan_narrow[index].part.drawn = &plan_narrow_drawn[index];
    return pageblocks_bind(&plan_narrow[index].bound, &plan_narrow[index].part, &club_documents, arena);
}

const char *clubd_plan_unbound(unsigned char *bytes, size_t capacity, bool knowhow_pressed) {
    const char *name = NULL;
    for (uint32_t index = 0; index < FACE_BLOCKS_ALL; index++) {
        core_arena_t arena;
        bool whole = core_arena_init(&arena, bytes, capacity) && plan_bind_one(index, plan_drawn_of(index, knowhow_pressed), &arena);
        whole = core_arena_init(&arena, bytes, capacity) && plan_bind_narrow(index, &arena) && whole;
        if (!whole && name == NULL) name = face_block_at(index)->name;
    }
    return name;
}

static const pageblocks_bound *plan_bound_of(const char *block, bool narrow) {
    for (uint32_t index = 0; index < FACE_BLOCKS_ALL; index++) {
        const screenblock_drawn *drawn = face_block_at(index);
        if (!plan_named(drawn->name, block)) continue;
        return narrow && drawn->narrow != NULL ? &plan_narrow[index].bound : &plan_blocks[index].bound;
    }
    return NULL;
}

static const pageaddress_row *plan_address_of(const char *page) {
    for (uint32_t index = 0; index < CLUB_ADDRESSES; index++) {
        if (plan_named(club_addresses[index].name, page)) return &club_addresses[index];
    }
    return NULL;
}

static const screenblock_page *plan_page_of(const char *page) {
    for (size_t index = 0; index < screens_blocks.page_count; index++) {
        if (plan_named(screens_blocks.pages[index].name, clubd_page_screen(page))) return &screens_blocks.pages[index];
    }
    return NULL;
}

core_str_t clubd_plan_name(core_str_t address) {
    pageaddress found;
    if (!pageaddress_read(club_addresses, CLUB_ADDRESSES, address, &found) || clubd_plan_page_off(found.row->name)) {
        return core_str_from_cstr("other");
    }
    return core_str_from_cstr(found.row->name);
}

static bool plan_sees(const void *person, const screenblock_need *need) {
    const may_person *asker = person;
    if (asker == NULL || (asker->flags & MAY_IS_ACTIVE) == 0) return false;
    return need->kind == SCREENBLOCK_BASIC || need->kind == SCREENBLOCK_OWN || (need->kind == SCREENBLOCK_OWNER && (asker->flags & MAY_IS_OWNER) != 0);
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
    const screenblock_page *found = plan_page_of(page->name);
    return found != NULL && !clubd_plan_page_off(page->name) && plan_opens(asking, page->name) && plan_sees(clubd_plan_asker(asking), &found->need);
}

static bool plan_everybody(const void *person, const screenblock_need *need) {
    (void)person;
    return need != NULL;
}

static bool plan_lay(screenmerge_asker asker, const char *page) {
    screenmerge_input input = {.table = &screens_blocks, .page = plan_page_of(page), .club_sheet = {"", 0}, .sheet_max = PLAN_SHEET_BYTES, .asker = asker};
    return input.page != NULL && screenmerge_lay(&plan_now.laid, &input, &plan_now.merge);
}

static uint32_t plan_homes_read(const face_look *look) {
    const char *const *names;
    uint32_t count = face_states_of(look, &names);
    uint32_t homes = 0;
    for (uint32_t index = 0; index < count; index++) homes |= clubd_page_home(names[index]);
    return homes;
}

static uint32_t plan_homes_of(const char *block) {
    uint32_t homes = 0;
    for (uint32_t index = 0; index < FACE_BLOCKS_ALL; index++) {
        const screenblock_drawn *drawn = face_block_at(index);
        if (!plan_named(drawn->name, block)) continue;
        for (uint32_t place = 0; place < drawn->source_count; place++) homes |= plan_homes_read(drawn->sources[place].look);
    }
    return homes;
}

uint32_t clubd_plan_homes(const char *page) {
    uint32_t homes = clubd_page_home("venue.people");
    if (!plan_lay((screenmerge_asker){.sees = plan_everybody}, page)) return homes;
    for (uint32_t index = 0; index < plan_now.laid.count; index++) homes |= plan_homes_of(plan_now.laid.blocks[index].row->name);
    return homes;
}

uint32_t clubd_plan_homes_at(core_str_t address) {
    pageaddress found;
    if (!pageaddress_read(club_addresses, CLUB_ADDRESSES, address, &found) || clubd_plan_page_off(found.row->name)) {
        return clubd_plan_homes("");
    }
    return clubd_plan_homes(found.row->name);
}

static bool plan_night(const pageaddress *address, const pageblocks_ask *ask, int32_t *day) {
    bool given = clubd_page_is_night(address->row) && address->path_count == 1;
    *day = words_shown_day(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (given && (!eutime_day_from_text(address->path[0], day) || *day <= 0 || *day > WORDS_LAST_DAY)) return false;
    return words_date_text(*day, plan_now.night, sizeof plan_now.night) == sizeof plan_now.night;
}

static core_str_t plan_title(const pageaddress *address, const pageblocks_ask *ask, int32_t day) {
    if (clubd_page_is_month(address->row)) return clubd_page_month_title(plan_now.month, plan_now.title, sizeof plan_now.title);
    if (clubd_plan_shows_tonight(ask->address)) return core_str_from_cstr("Tonight");
    if (plan_named(address->row->name, "menu") && plan_now.narrow) return core_str_from_cstr("More");
    if (!clubd_page_is_night(address->row)) return core_str_from_cstr(address->row->title);
    char year[WORDS_YEAR_BYTES];
    int32_t today = words_shown_day(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    core_buf_t title;
    if (!core_buf_init(&title, plan_now.title, sizeof plan_now.title)) return core_str_from_cstr(address->row->title);
    core_str_t words = clubd_page_day_title(address->row, day, ask->wide < PLAN_NARROW_BELOW, &title);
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

static void plan_menu(const may_asking *asking, blockpage_page *page) {
    bool money = plan_address_of("money") != NULL && clubd_plan_leads(asking, plan_address_of("money"));
    page->entries = plan_now.entries;
    for (uint32_t step = 0; step < CLUB_AREAS; step++) {
        const club_area *area = clubd_page_area(step, money);
        const pageaddress_row *row = plan_address_of(area->page);
        if (row == NULL || !clubd_plan_leads(asking, row)) continue;
        plan_now.entries[page->entry_count] = (blockpage_entry){.address = core_str_from_cstr(row->pattern), .title = core_str_from_cstr(row->title),
                                                                .icon = core_str_from_cstr(area->icon),
                                                                .says = row->says == NULL ? (core_str_t){0} : core_str_from_cstr(row->says)};
        page->entry_count++;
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
    const pageaddress_row *above = address->row->parent == NULL ? NULL : plan_address_of(address->row->parent);
    size_t clock = words_clock_text(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S, plan_now.clock, sizeof plan_now.clock);
    page->as_of = (core_str_t){plan_now.clock, clock};
    page->owners = plan_owners(facts);
    page->empty = core_str_from_cstr("No other pages are set here yet.");
    page->next_answered = true;
    page->lists_pages = plan_named(address->row->name, "menu");
    if (above != NULL && above->parent != NULL) page->under = core_str_from_cstr(plan_address_of(above->parent)->pattern);
    if (clubd_page_is_month(address->row) || (clubd_page_is_money_of_night(address->row) && !clubd_plan_page_off("money"))) {
        page->under = core_str_from_cstr("/money");
    }
    if (above != NULL) page->back = (blockpage_way){.address = clubd_page_back(above, address), .says = core_str_from_cstr(above->title)};
}

static void plan_note(const clubd_plan_facts *facts, blockpage_page *page) {
    if (facts->viewer || facts->note.len == 0) return;
    plan_now.note = (blockpage_note){.name = core_str_from_cstr("practice"), .words = facts->note};
    page->notes = &plan_now.note;
    page->note_count = 1;
}

static bool plan_value_is(const pageblocks_block *block, const char *name, const char *value) {
    for (uint32_t index = 0; index < block->value_count; index++) {
        const pageblocks_value *held = &block->values[index];
        if (core_str_eq(held->name, core_str_from_cstr(name))) return core_str_eq(held->value, core_str_from_cstr(value));
    }
    return false;
}

static uint32_t plan_days(const pageblocks_block *block) {
    uint32_t days = 0;
    for (uint32_t index = 0; index < block->value_count; index++) {
        const pageblocks_value *held = &block->values[index];
        if (!core_str_eq(held->name, core_str_from_cstr("days"))) continue;
        for (size_t place = 0; place < held->value.len; place++) days = days * 10 + ((unsigned char)held->value.ptr[place] - '0');
    }
    return days;
}

static bool plan_viewer_words(pageblocks_block *block, const char *name) {
    if (plan_named(name, "my_shifts")) block->words = face_words_viewer_shifts;
    if (plan_named(name, "must_read")) block->words = face_words_viewer_must_read;
    return !plan_named(name, "coming");
}

static void plan_block_words(pageblocks_block *block, const char *name, uint32_t place, const clubd_plan_facts *facts) {
    core_buf_t calm;
    if (facts->viewer && plan_viewer_words(block, name)) return;
    if (plan_named(name, "coming") && plan_value_is(block, "later", "1")) block->words = face_words_coming_later;
    if (!plan_named(name, "my_shifts") || !core_buf_init(&calm, plan_now.calm_text[place], PLAN_CALM_BYTES)) return;
    if (!face_day_no_shift(plan_days(block), facts->works_tonight, &calm)) return;
    plan_now.calm[place] = face_words_my_shifts[0];
    plan_now.calm[place].calm = core_buf_cstr(&calm);
    block->words = &plan_now.calm[place];
}

static core_str_t plan_key(uint32_t place, uint16_t number) {
    core_buf_t key;
    if (!core_buf_init(&key, plan_now.keys[place], PLAN_KEY_BYTES)) return (core_str_t){0};
    core_buf_put_char(&key, 'b');
    core_buf_put_u64(&key, number);
    return core_buf_str(&key);
}

static const char *plan_alone(const char *page, bool costs) {
    if (plan_named(page, "money_night")) return costs ? "" : "night_money";
    if (plan_named(page, "nights")) return "coming";
    return plan_named(page, "shifts") ? "my_shifts" : "";
}

static const char *const plan_counted[] = {"posts_not_sent", "must_read"};

static bool clubd_plan_has_count(const char *name) {
    for (size_t index = 0; index < sizeof plan_counted / sizeof plan_counted[0]; index++) {
        if (plan_named(name, plan_counted[index])) return true;
    }
    return false;
}

static void plan_put_block(pageblocks_plan *plan, const screenmerge_block *laid, const clubd_plan_facts *facts, bool narrow) {
    uint32_t place = plan->block_count;
    pageblocks_block *block = &plan->blocks[place];
    *block = (pageblocks_block){.bound = plan_bound_of(laid->row->name, narrow), .card = laid->row->card,
                                .beside = laid->row->beside, .aside = laid->row->aside, .broad = laid->row->broad};
    block->key = plan_key(place, laid->row->number);
    block->title = core_str_from_cstr(face_costs_title(plan_now.page, laid->row->name, laid->row->title, facts->costs));
    if (laid->row->leads[0] != NULL) block->leads[0] = core_str_from_cstr(laid->row->leads[0]);
    if (laid->row->leads[1] != NULL) block->leads[1] = core_str_from_cstr(laid->row->leads[1]);
    block->self_titled = laid->row->self_titled || plan_named(laid->row->name, plan_now.alone);
    block->counts = clubd_plan_has_count(laid->row->name);
    if (laid->row->quiet) block->quiet = BLOCKPAGE_QUIET_UNNAMED;
    for (uint32_t index = 0; index < laid->value_count && index < PAGEBLOCKS_SETTINGS; index++) {
        block->values[index] = (pageblocks_value){.name = core_str_from_cstr(laid->values[index].setting->key), .value = laid->values[index].text};
        block->value_count++;
    }
    plan_block_words(block, laid->row->name, place, facts);
    plan->block_count++;
}

static void plan_put_blocks(const clubd_plan_facts *facts, const may_person *person, pageblocks_plan *plan) {
    bool outside = plan_links(facts, person, &plan->page);
    clubd_plan_column_counts counts = clubd_plan_count_columns(facts, plan_now.page, outside, &plan_now.laid);
    plan->page.pair = plan->page.wide >= BLOCKPAGE_PAIR_FROM && counts.side > 0 && counts.side < counts.kept;
    plan->page.thirds = plan->page.pair && counts.beside == 0;
    plan->page.broad = counts.broad > 0;
    for (uint32_t index = 0; index < plan_now.laid.count; index++) {
        const screenmerge_block *laid = &plan_now.laid.blocks[index];
        if (!clubd_plan_kept(facts, plan_now.page, outside, laid)) continue;
        bool side = laid->row->beside || laid->row->aside;
        bool narrow = plan->page.pair ? blockpage_room_column(&plan->page, side) < BLOCKPAGE_NARROW_BELOW : plan_now.narrow;
        plan_put_block(plan, laid, facts, narrow);
    }
}

static void plan_put_values(const pageaddress *address, pageblocks_plan *plan) {
    plan->values[0] = (pageblocks_value){.name = core_str_from_cstr("night"), .value = {plan_now.night, sizeof plan_now.night}};
    plan->values[1] = (pageblocks_value){.name = core_str_from_cstr("month"), .value = core_str_from_cstr(plan_now.month)};
    plan->value_count = 2;
    if (address->path_count != 1) return;
    plan->values[2] = (pageblocks_value){.name = core_str_from_cstr("thing"), .value = address->path[0]};
    plan->value_count = 3;
}

static core_str_t plan_person(const clubd_plan_facts *facts, const may_person *person) {
    if (facts->viewer) return core_str_from_cstr("Viewer, look only");
    return venue_people_name(clubd_page_people(facts->memory), person->person);
}

static void plan_begin(const clubd_plan_facts *facts, const may_person *person, const pageblocks_ask *ask, blockpage_page *page) {
    memset(&plan_now, 0, sizeof plan_now);
    plan_now.narrow = ask->wide < BLOCKPAGE_NARROW_BELOW;
    page->wide = ask->wide;
    page->person = plan_person(facts, person);
    plan_note(facts, page);
    plan_menu(ask->asking, page);
}

static void plan_take_page(const clubd_plan_facts *facts, const pageaddress *address) {
    plan_now.page = clubd_page_screen(address->row->name);
    plan_now.alone = plan_alone(plan_now.page, facts->costs);
}

pageblocks_found clubd_plan_page(const clubd_plan_facts *facts, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    const may_person *person = clubd_plan_asker(ask->asking);
    int32_t day = 0;
    if (person == NULL) return PAGEBLOCKS_NO_PAGE;
    plan_begin(facts, person, ask, &plan->page);
    if (address == NULL || clubd_plan_page_off(address->row->name) || !plan_opens(ask->asking, address->row->name)) return PAGEBLOCKS_NO_PAGE;
    if (!plan_night(address, ask, &day)) return PAGEBLOCKS_NO_PAGE;
    if (!clubd_page_month(address, day, plan_now.month)) return PAGEBLOCKS_NO_PAGE;
    if (!plan_lay((screenmerge_asker){.person = person, .sees = plan_sees}, clubd_page_screen(address->row->name))) return PAGEBLOCKS_NO_PAGE;
    plan_head(facts, address, ask, &plan->page);
    plan->page.title = plan_title(address, ask, day);
    plan->page.small_title = address->row->parent == NULL && !clubd_page_is_month(address->row);
    plan_take_page(facts, address);
    plan_put_blocks(facts, person, plan);
    plan_put_values(address, plan);
    return PAGEBLOCKS_PAGE;
}
