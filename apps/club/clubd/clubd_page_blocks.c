#include "apps/club/clubd/clubd_page_blocks_desk.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/club_later.h"
#include "apps/club/clubd/club_line.h"
#include "apps/club/clubd/club_form.h"
#include "apps/club/clubd/club_notes.h"
#include "apps/club/clubd/club_pages.h"
#include "apps/club/clubd/club_press.h"
#include "apps/club/clubd/club_script.h"
#include "apps/club/clubd/club_style_wide.h"
#include "apps/club/clubd/club_try.h"
#include "apps/club/clubd/club_typed.h"
#include "apps/club/clubd/page_keys/clubd_page_keys.h"
#include "apps/club/clubd/clubd_page_switches.h"
#include "apps/club/face/face_collect_bar.h"
#include "apps/club/face/face_collect_keys.h"
#include "apps/club/face/face_collect_knowhow.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { BLOCKS_MICROS = 1000, BLOCKS_MARK_SHIFT = 32 };

static const char BLOCKS_AREA[] = "/?area=";
_Static_assert(CALENDAR_VIEW_NAME_BYTES <= POSTING_SHEETS_TITLE_BYTES, "a night's name has room in the title");
_Static_assert((int)PAGESERVE_TEXT_BYTES >= (int)PAGEBLOCKS_LINES_BYTES, "HTTP answer buffer holds a full page response");
_Static_assert((int)PAGESERVE_TEXT_BYTES > (int)BLOCKPAGE_TEXT_BYTES + (int)PRESS_ENDS_BYTES, "HTTP answer buffer holds a full page and press ends");

static clubd_blocks_seat *blocks_seat_of(clubd_blocks_desk *desk) {
    return &desk->seats[desk->seated];
}

static const screenbook_book *blocks_book(const clubd_blocks_desk *desk) {
    return desk->facts.ports == NULL ? NULL : clubd_page_state(desk->facts.ports, screenbook_state_name, sizeof(screenbook_book));
}

static bool blocks_press_on(const void *context, clubd_press_family family) {
    const clubd_blocks_desk *desk = context;
    return clubd_switch_press_on(desk->plan, desk->press_bits, family);
}

static bool blocks_is_off(const void *context, const char *page) {
    const clubd_blocks_desk *desk = context;
    return clubd_plan_page_off(desk->plan, page);
}

static bool blocks_marked(const void *context, uint32_t person, const uint8_t *who) {
    const clubd_blocks_desk *desk = context;
    return press_ends_marked(&desk->ends, person, who);
}

static void blocks_press_told(clubd_blocks_desk *desk, const root_page_facts *facts) {
    const root_page_ports *ports = facts->ports;
    const clubd_press_facts told = {.ports = ports, .screens = desk->plan->screens,
                                    .rules = {.context = desk, .is_on = blocks_press_on, .is_marked_for = blocks_marked}};
    desk->press_bits = facts->press;
    clubd_press_desk_told(&desk->press, &told);
    desk->ends = (press_ends_desk){.press = &desk->press, .ports = ports, .scratch = &desk->scratch,
                                   .host = {.state = clubd_page_state, .rights = clubd_page_rights, .is_off = blocks_is_off,
                                            .is_on = blocks_press_on, .context = desk}};
    clubd_press_desk_ports(&desk->press, ports == NULL ? NULL : &ports->mono, ports == NULL ? NULL : &ports->random);
}

void clubd_blocks_told(void *context, const root_page_facts *facts) {
    clubd_blocks_desk *desk = context;
    clubd_page_told(desk->first, facts);
    desk->facts = (clubd_plan_facts){.ports = facts->ports, .links = facts->links, .link_count = facts->link_count, .note = facts->note};
    desk->facts.shelf = &desk->shelf;
    blocks_press_told(desk, facts);
    desk->off_bits = facts->off;
    clubd_page_live_told(&desk->live);
    clubd_plan_off_set_in(desk->plan, facts->off);
    desk->seated = 0;
    desk->system.taken_utc = 0;
    desk->system.plan = desk->plan;
    desk->bound = clubd_screens_stand_in(desk->plan->screens, &desk->shelf).len == 0 && clubd_plan_fresh_in(desk->plan, blocks_book(desk));
    for (uint32_t place = 0; place < PAGESERVE_CONNECTIONS; place++) {
        desk->seats[place].turn = CLUBD_SEAT_FREE;
        desk->bound = pageblocks_open(&desk->seats[place].look, desk->arena, sizeof desk->arena) && desk->bound;
    }
}

bool clubd_blocks_owned(void *context) {
    const clubd_blocks_desk *desk = context;
    return desk->bound && clubd_page_has_owner(desk->facts.ports);
}

static uint64_t blocks_mark(const clubd_blocks_desk *desk, const screenbook_book *book, uint32_t person) {
    may_person rights;
    if (book == NULL) return 0;
    if (!clubd_page_rights(desk->facts.ports, person, &rights) || (rights.flags & MAY_IS_OWNER) == 0) return screenbook_changes(book);
    return (screenbook_changes(book) + book->last_number) << BLOCKS_MARK_SHIFT | book->store_used;
}

pageserve_person clubd_blocks_person(void *context, core_str_t email) {
    const clubd_blocks_desk *desk = context;
    const screenbook_book *book = blocks_book(desk);
    pageserve_person person = clubd_page_person_of(desk->facts.ports, email);
    person.mark = blocks_mark(desk, book, person.number);
    return person;
}

void clubd_blocks_turn_to(void *context, uint32_t place) {
    clubd_blocks_desk *desk = context;
    desk->seated = place < PAGESERVE_CONNECTIONS ? place : 0;
}

static uint64_t blocks_clock(const clubd_blocks_desk *desk) {
    const ports_clock_t *mono = &desk->facts.ports->mono;
    return mono->ops->now_ms(mono->ctx);
}

static clubd_try blocks_tried(const clubd_blocks_desk *desk, const may_person *person, core_str_t address) {
    clubd_try tried = {0};
    screenbook_asker asker = {0};
    if (person != NULL) asker = (screenbook_asker){.person = person->person, .owner = (person->flags & MAY_IS_OWNER) != 0};
    clubd_try_read(&tried, blocks_book(desk), &asker, address);
    return tried;
}

static keycard_ask blocks_keys_of(const clubd_blocks_desk *desk) {
    return clubd_page_keys_of(desk->facts.ports, desk->facts.links, desk->facts.link_count);
}

static bool blocks_documents(clubd_blocks_desk *desk, const may_person *person, core_str_t address) {
    clubd_blocks_seat *seat = blocks_seat_of(desk);
    if (!clubd_plan_fresh_in(desk->plan, blocks_book(desk))) return false;
    const clubd_try tried = blocks_tried(desk, person, address);
    clubd_plan_look_in(desk->plan, &tried);
    if (seat->looked && seat->changes == clubd_plan_changes(desk->plan)) return true;
    if (seat->plans > PAGEBLOCKS_ANEW + 1) return false;
    seat->sources = clubd_plan_sources_at_in(desk->plan, address, &tried, &desk->shelf);
    seat->changes = clubd_plan_changes(desk->plan);
    seat->looked = true;
    return true;
}

static bool blocks_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    clubd_blocks_desk *desk = context;
    const clubd_blocks_seat *seat = blocks_seat_of(desk);
    *moment = (pageblocks_moment){.now_ms = blocks_clock(desk), .now_s = ask->now_utc};
    if (!seat->viewer && !clubd_page_rights(desk->facts.ports, seat->person, &moment->person)) return false;
    if (!blocks_documents(desk, &moment->person, ask->address)) return false;
    const uint32_t watch = !seat->viewer && (moment->person.flags & MAY_IS_OWNER) != 0 ? seat->sources.outside : 0;
    uint64_t extra = (watch & CLUBD_PLAN_OUTSIDE_SYSTEM) != 0 ? clubd_page_system_mark(&desk->system, desk->facts.ports, ask->now_utc) : 0;
    if ((watch & CLUBD_PLAN_OUTSIDE_KEYS) != 0) { const keycard_ask keys = blocks_keys_of(desk); extra += clubd_page_store_mark(&keys); }
    moment->store = clubd_page_store(desk->facts.ports, seat->sources.homes) + seat->changes + extra;
    return true;
}

static const void *blocks_state(void *context, const char *name, size_t bytes) {
    const clubd_blocks_desk *desk = context;
    return clubd_page_counted(desk->facts.ports, desk->seats[desk->seated].sources.homes, name, bytes);
}

static bool blocks_works_tonight(clubd_blocks_desk *desk, const pageblocks_ask *ask) {
    const face_day_from from = {.context = desk, .state = blocks_state, .scratch = &desk->scratch};
    const may_person *person = ask->asking->person;
    if (person == NULL || !clubd_plan_shows_tonight(desk->plan, ask->address)) return false;
    return face_day_works_tonight(&from, &(face_day_ask){.now_utc = ask->now_utc, .person = person->person});
}

static face_day_ask blocks_asker(const clubd_blocks_desk *desk, const pageblocks_ask *ask) {
    const may_person *person = clubd_plan_asker(ask->asking);
    if (person == NULL) return (face_day_ask){0};
    return (face_day_ask){.person = person->person, .owner = (person->flags & MAY_IS_OWNER) != 0, .viewer = ask->asking->caller == MAY_CALLER_VIEWER,
                          .lead = clubd_page_leads_money(desk->plan, ask->asking, ask->address), .costs = clubd_page_costs(desk->plan, desk->facts.ports),
                          .costs_page = core_str_eq(clubd_plan_name(desk->plan, ask->address), core_str_from_cstr("money_night"))};
}

static bool blocks_reads_posts(clubd_blocks_desk *desk, const pageblocks_ask *ask) {
    const face_day_from from = {.context = desk, .state = blocks_state, .scratch = &desk->scratch};
    const face_day_ask asker = blocks_asker(desk, ask);
    return face_reads_posts(&from, &asker);
}

static bool blocks_name_is(const pageaddress *address, const char *name) {
    return core_str_eq(core_str_from_cstr(address->row->name), core_str_from_cstr(name));
}

static core_str_t blocks_thing_title(clubd_blocks_desk *desk, const pageaddress *address, const pageblocks_ask *ask) {
    const face_day_from from = {.context = desk, .state = blocks_state, .scratch = &desk->scratch};
    face_day_ask asker = blocks_asker(desk, ask);
    asker.after = address->path[0];
    if (blocks_name_is(address, "article")) return face_knowhow_title(&from, &asker);
    if (blocks_name_is(address, "group")) return face_bar_title(&from, &asker, true);
    if (blocks_name_is(address, "product")) return face_bar_title(&from, &asker, false);
    if (clubd_plan_shows_posts(desk->plan, ask->address)) return face_posts_title(&from, &asker, desk->title);
    return (core_str_t){0};
}

static bool blocks_keys(const clubd_blocks_desk *desk, const pageblocks_ask *ask, keycard_ask *keys) {
    *keys = blocks_keys_of(desk);
    keys->show = keycard_shows(keys, KEYCARD_SHOW_WRONG) ? KEYCARD_SHOW_WRONG : KEYCARD_SHOW_FINE;
    if (clubd_plan_shows_tonight(desk->plan, ask->address)) keys->show = KEYCARD_SHOW_NOW;
    face_day_ask asker = blocks_asker(desk, ask);
    asker.keys = keys;
    return face_shows_keys(&asker) && keycard_shows(keys, keys->show);
}

static void blocks_name_thing(clubd_blocks_desk *desk, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    if (address->path_count != 1) return;
    core_str_t title = blocks_thing_title(desk, address, ask);
    if (title.len != 0) plan->page.title = title;
}

static void blocks_night_page(clubd_blocks_desk *desk, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    if (!core_str_eq(core_str_from_cstr(address->row->name), core_str_from_cstr("night")) || address->path_count != 1) return;
    const venue_calendar_calendar *calendar = blocks_state(desk, "venue.calendar", sizeof(venue_calendar_calendar));
    clubd_page_night_ask asked = {.calendar = calendar, .scratch = &desk->scratch.calendar,
                                  .night_text = address->path[0], .now_utc = ask->now_utc};
    clubd_page_night_around(&asked, plan, &blocks_seat_of(desk)->night);
}

static void blocks_next_pages(clubd_blocks_desk *desk, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    const clubd_page_night_ask night = {.calendar = blocks_state(desk, "venue.calendar", sizeof(venue_calendar_calendar)),
                                        .scratch = &desk->scratch.calendar, .now_utc = ask->now_utc};
    const clubd_page_next_ask asked = {.desk = desk->plan, .ports = desk->facts.ports, .asking = ask->asking, .address = address, .night = night};
    clubd_page_next(&asked, plan, &blocks_seat_of(desk)->next);
}

static void blocks_plan_facts(clubd_blocks_desk *desk, const pageblocks_ask *ask) {
    desk->facts.viewer = ask->asking->caller == MAY_CALLER_VIEWER;
    desk->facts.works_tonight = blocks_works_tonight(desk, ask);
    desk->facts.costs = clubd_page_costs(desk->plan, desk->facts.ports);
    desk->facts.knowhow_pressed = blocks_press_on(desk, CLUBD_PRESS_KNOWHOW);
    desk->facts.posts_closed = !blocks_reads_posts(desk, ask);
    desk->facts.tried = blocks_tried(desk, ask->asking->person, ask->address);
}

static pageblocks_found blocks_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    clubd_blocks_desk *desk = context;
    blocks_plan_facts(desk, ask);
    blocks_seat_of(desk)->plans++;
    keycard_ask keys;
    desk->facts.keys = blocks_keys(desk, ask, &keys) ? &keys : NULL;
    pageblocks_found found = clubd_plan_page_in(desk->plan, &(clubd_plan_asked){.facts = &desk->facts, .address = address, .ask = ask}, plan);
    const keycard_ask *shown = desk->facts.keys;
    desk->facts.keys = NULL;
    if (found != PAGEBLOCKS_PAGE) return found;
    clubd_plan_keys(plan, shown);
    if (clubd_plan_shows_posts(desk->plan, ask->address)) clubd_plan_posts(plan, !desk->facts.posts_closed);
    blocks_name_thing(desk, address, ask, plan);
    blocks_night_page(desk, address, ask, plan);
    blocks_next_pages(desk, address, ask, plan);
    return found;
}

static bool blocks_leads(void *context, const pageblocks_ask *ask, const pageaddress_row *page) {
    const clubd_blocks_desk *desk = context;
    return desk != NULL && clubd_plan_leads_in(desk->plan, ask->asking, page);
}

static void blocks_timed(clubd_blocks_desk *desk, const char *read, uint64_t since) {
    clubd_blocks_seat *seat = blocks_seat_of(desk);
    uint64_t micros = (blocks_clock(desk) - since) * BLOCKS_MICROS;
    desk->reads++;
    if (seat->slowest.name.len > 0 && micros <= seat->slowest.micros) return;
    seat->slowest.name = core_str_from_cstr(read);
    seat->slowest.micros = micros < UINT32_MAX ? micros & UINT32_MAX : UINT32_MAX;
}

static bool blocks_posts_closed(const clubd_blocks_desk *desk, const pageblocks_source *source) {
    return strcmp(source->look->read, "posting.waiting_count") == 0 && clubd_plan_page_off(desk->plan, "posts");
}

static face_day_ask blocks_day_of(const clubd_blocks_desk *desk, const pageblocks_ask *ask, const pageblocks_source *source) {
    face_day_ask day = blocks_asker(desk, ask);
    day.look = source->look;
    day.arguments = source->arguments;
    day.after = source->after;
    day.now_utc = ask->now_utc;
    day.rows = source->rows;
    day.tonight_drawn = clubd_plan_shows_tonight(desk->plan, ask->address);
    day.may_press = blocks_press_on(desk, CLUBD_PRESS_KNOWHOW) && !day.viewer;
    return day;
}

static pageblocks_state blocks_read_open(clubd_blocks_desk *desk, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    face_day_from from = {.context = desk, .state = blocks_state, .scratch = &desk->scratch};
    face_day_ask day = blocks_day_of(desk, ask, source);
    face_day_answer read = {.place = answer->place, .capacity = answer->capacity};
    uint64_t since = blocks_clock(desk);
    const keycard_ask keys = blocks_keys_of(desk);
    day.keys = &keys;
    clubd_page_system_told(&desk->system, desk->facts.ports, &day);
    const uint32_t homes = blocks_seat_of(desk)->sources.homes;
    const clubd_page_kept_read kept = {.from = &from, .ask = &day, .homes = homes, .events = clubd_page_store(desk->facts.ports, homes)};
    bool whole = source->only.len == 0 && clubd_page_kept_collect(&desk->kept, &kept, &read);
    blocks_timed(desk, source->look->read, since);
    answer->bytes = read.bytes;
    answer->before = read.before;
    answer->gone = read.gone;
    return whole ? PAGEBLOCKS_READ : PAGEBLOCKS_FAILED;
}

static pageblocks_state blocks_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    if (blocks_posts_closed(context, source)) {
        answer->bytes = 0;
        answer->before = 0;
        answer->gone = false;
        return PAGEBLOCKS_READ;
    }
    return blocks_read_open(context, ask, source, answer);
}

static press_ends_kept *blocks_kept(clubd_blocks_desk *desk) {
    return &desk->asks.places[desk->seated];
}

static bool blocks_wait_for_first(clubd_blocks_desk *desk, const pageserve_ask *ask) {
    pageserve_ask plain = *ask;
    plain.from = (core_str_t){0};
    plain.was = (core_str_t){0};
    blocks_seat_of(desk)->turn = CLUBD_SEAT_WAITS;
    return press_ends_keep(blocks_kept(desk), &plain);
}

bool clubd_blocks_none(const clubd_blocks_desk *desk, clubd_blocks_turn turn) {
    for (uint32_t place = 0; place < PAGESERVE_CONNECTIONS; place++) {
        if (desk->seats[place].turn == turn) return false;
    }
    return true;
}

void clubd_blocks_drop(void *context) {
    clubd_blocks_desk *desk = context;
    clubd_blocks_seat *seat = blocks_seat_of(desk);
    if (seat->turn == CLUBD_SEAT_FIRST) clubd_page_drop(desk->first);
    if (seat->turn == CLUBD_SEAT_BLOCKS) pageblocks_drop(&seat->look);
    press_ends_let_go(blocks_kept(desk));
    seat->turn = CLUBD_SEAT_FREE;
}

static clubd_page_live_from blocks_live_from(const clubd_blocks_desk *desk) {
    return (clubd_page_live_from){.plan = desk->plan, .ports = desk->facts.ports, .links = desk->facts.links, .link_count = desk->facts.link_count,
                                  .off_bits = desk->off_bits, .press_bits = desk->press_bits};
}

static uint64_t blocks_line_mark(void *context, const root_page_ports *ports) {
    clubd_blocks_desk *desk = context;
    const clubd_page_live_from from = blocks_live_from(desk);
    return from.ports == ports ? clubd_page_live_mark(&desk->live, &from) : 0;
}

static pageline_state blocks_line_state(void *context, const root_line_ask *ask) {
    clubd_blocks_desk *desk = context;
    const clubd_page_live_from from = blocks_live_from(desk);
    return from.ports == ask->ports ? clubd_page_live_state(&desk->live, &from, ask) : PAGELINE_PAGE_CHANGED;
}

static bool blocks_line_me(void *context, const root_page_ports *ports, uint32_t person, core_buf_t *signs) {
    const clubd_blocks_desk *desk = context;
    return desk->facts.ports == ports && press_ends_me(&desk->ends, person, signs);
}

const root_line clubd_blocks_line = {.mark = blocks_line_mark, .state = blocks_line_state, .signs = blocks_line_me};

__attribute__((noinline)) static uint64_t blocks_live(clubd_blocks_desk *desk, core_str_t address) {
    const root_page_ports *ports = desk->facts.ports;
    if (ports->has_line == NULL || !ports->has_line(ports->context) || clubd_pagewatch_has_try(address)) return 0;
    return blocks_line_mark(desk, ports);
}

static const pageblocks_asks_ops blocks_asks_ops = {.now = blocks_now, .plan = blocks_plan, .read = blocks_read, .leads = blocks_leads};

static bool blocks_begin_own(clubd_blocks_desk *desk, const pageserve_ask *ask) {
    const pageblocks_asks asks = {.context = desk, .ops = &blocks_asks_ops, .rules = desk->plan->rules};
    clubd_blocks_seat *seat = blocks_seat_of(desk);
    may_person person;
    bool viewer = ask->person.standing == PAGESERVE_VIEWER;
    may_asking asking = {.person = viewer ? NULL : &person, .now_s = ask->now_utc, .caller = viewer ? MAY_CALLER_VIEWER : CALL_CALLER_PERSON,
                         .door = MAY_DOOR_PAGE};
    pageblocks_ask own = {.asking = &asking, .address = ask->address, .from = ask->from, .holds = ask->holds, .now_utc = ask->now_utc, .charts = ask->charts,
                          .wide = ask->wide < CLUBD_BLOCKS_WIDEST ? ask->wide : CLUBD_BLOCKS_WIDEST, .live = blocks_live(desk, ask->address)};
    own.late = own.live != 0 && clubd_pagewatch_tells_late(&desk->live.watch, ask->address);
    if (!viewer && !clubd_page_rights(desk->facts.ports, ask->person.number, &person)) return false;
    if (clubd_blocks_none(desk, CLUBD_SEAT_BLOCKS)) screenshelf_make_room(&desk->shelf);
    seat->person = viewer ? 0 : ask->person.number;
    seat->viewer = viewer;
    seat->looked = false;
    seat->plans = 0;
    seat->name = clubd_plan_name(desk->plan, ask->address);
    seat->turn = CLUBD_SEAT_BLOCKS;
    return pageblocks_begin(&seat->look, &own, &asks);
}

static bool blocks_draws(const pageserve_ask *ask) {
    if (ask->person.standing == PAGESERVE_KNOWN) return true;
    return ask->person.standing == PAGESERVE_VIEWER && !core_str_starts_with(ask->address, core_str_from_cstr(BLOCKS_AREA));
}

static bool blocks_begin_now(clubd_blocks_desk *desk, const pageserve_ask *ask) {
    clubd_blocks_seat *seat = blocks_seat_of(desk);
    press_ends_begin(&desk->ends, &seat->ends, ask);
    if (blocks_draws(ask) ? blocks_begin_own(desk, ask) : blocks_wait_for_first(desk, ask)) return true;
    clubd_blocks_drop(desk);
    return false;
}

bool clubd_blocks_begin(void *context, const pageserve_ask *ask) {
    clubd_blocks_desk *desk = context;
    clubd_blocks_seat *seat = blocks_seat_of(desk);
    pageserve_ask own = *ask;
    clubd_blocks_drop(desk);
    seat->slowest = (pageserve_read){0};
    seat->name = core_str_from_cstr("other");
    const bool waits = press_ends_goes_with(&own.from) && press_ends_wait(&desk->asks, desk->seated, &desk->ends, &own);
    if (waits) seat->turn = CLUBD_SEAT_PRESS;
    return waits || blocks_begin_now(desk, &own);
}

static pageserve_step blocks_step_first(const clubd_blocks_desk *desk, clubd_blocks_seat *seat, core_buf_t *lines) {
    pageserve_step step = clubd_page_step(desk->first, lines);
    seat->slowest = clubd_page_slowest(desk->first);
    if (step != PAGESERVE_MORE) seat->turn = CLUBD_SEAT_FREE;
    return step;
}

static pageserve_step blocks_step_waiting(clubd_blocks_desk *desk, clubd_blocks_seat *seat) {
    if (!clubd_blocks_none(desk, CLUBD_SEAT_FIRST)) return PAGESERVE_WAITS;
    seat->turn = CLUBD_SEAT_FREE;
    if (!clubd_page_begin(desk->first, &blocks_kept(desk)->ask)) return PAGESERVE_FAILED;
    seat->name = clubd_page_name(desk->first);
    seat->turn = CLUBD_SEAT_FIRST;
    return PAGESERVE_MORE;
}

static pageserve_step blocks_step_press(clubd_blocks_desk *desk, clubd_blocks_seat *seat) {
    if (press_ends_still_waits(blocks_kept(desk), &desk->ends)) return PAGESERVE_WAITS;
    const pageserve_ask kept = blocks_kept(desk)->ask;
    seat->turn = CLUBD_SEAT_FREE;
    return blocks_begin_now(desk, &kept) ? PAGESERVE_MORE : PAGESERVE_FAILED;
}

static pageserve_step blocks_step_own(clubd_blocks_desk *desk, core_buf_t *lines) {
    clubd_blocks_seat *seat = blocks_seat_of(desk);
    const pageblocks_turn turn = pageblocks_step(&seat->look, lines);
    clubd_plan_looked_in(desk->plan);
    switch (turn) {
        case PAGEBLOCKS_MORE:
            return PAGESERVE_MORE;
        case PAGEBLOCKS_WAITS:
            return PAGESERVE_WAITS;
        case PAGEBLOCKS_DONE:
            seat->turn = CLUBD_SEAT_FREE;
            return PAGESERVE_DONE;
        default:
            seat->turn = CLUBD_SEAT_FREE;
            return PAGESERVE_FAILED;
    }
}

static pageserve_step blocks_step_any(void *context, core_buf_t *lines) {
    clubd_blocks_desk *desk = context;
    clubd_blocks_seat *seat = blocks_seat_of(desk);
    if (seat->turn == CLUBD_SEAT_BLOCKS) return blocks_step_own(desk, lines);
    if (seat->turn == CLUBD_SEAT_FIRST) return blocks_step_first(desk, seat, lines);
    if (seat->turn == CLUBD_SEAT_PRESS) return blocks_step_press(desk, seat);
    return seat->turn == CLUBD_SEAT_WAITS ? blocks_step_waiting(desk, seat) : PAGESERVE_FAILED;
}

pageserve_step clubd_blocks_step(void *context, core_buf_t *lines) {
    clubd_blocks_seat *seat = blocks_seat_of(context);
    return press_ends_finish(&seat->ends, blocks_step_any(context, lines), lines);
}

core_str_t clubd_blocks_name(void *context) {
    return blocks_seat_of(context)->name;
}

pageserve_read clubd_blocks_slowest(void *context) {
    return blocks_seat_of(context)->slowest;
}

const pageserve_file clubd_blocks_files[CLUBD_BLOCKS_FILES] = {
    {.name = "club.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_script, .len = CLUBD_CLUB_SCRIPT_BYTES},
    {.name = "club.css", .type = "text/css; charset=utf-8", .bytes = clubd_club_style_wide, .len = CLUBD_CLUB_WIDE_BYTES},
    {.name = "later.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_later, .len = CLUBD_CLUB_LATER_BYTES},
    {.name = "form.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_form, .len = CLUBD_CLUB_FORM_BYTES},
    {.name = "try.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_try, .len = CLUBD_CLUB_TRY_BYTES},
    {.name = "press.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_press, .len = CLUBD_CLUB_PRESS_BYTES},
    {.name = "notes.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_notes, .len = CLUBD_CLUB_NOTES_BYTES},
    {.name = "pages.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_pages, .len = CLUBD_CLUB_PAGES_BYTES},
    {.name = "line.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_line, .len = CLUBD_CLUB_LINE_BYTES},
    {.name = "typed.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_typed, .len = CLUBD_CLUB_TYPED_BYTES},
};
