#include "apps/club/clubd/clubd_page_keys.h"
#include "apps/club/clubd/clubd_page_blocks.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/club_emoji.h"
#include "apps/club/clubd/club_form.h"
#include "apps/club/clubd/club_page.h"
#include "apps/club/clubd/club_script.h"
#include "apps/club/clubd/club_style_wide.h"
#include "apps/club/clubd/clubd_page.h"
#include "apps/club/clubd/clubd_page_kept.h"
#include "apps/club/clubd/plan/clubd_page_need.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/plan/clubd_page_ways.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/press/clubd_press.h"
#include "apps/club/clubd/press_ends/press_ends_desk.h"
#include "apps/club/clubd/press_form/press_form.h"
#include "apps/club/face/face_collect_bar.h"
#include "apps/club/face/face_collect_day.h"
#include "apps/club/face/face_collect_keys.h"
#include "apps/club/face/face_collect_knowhow.h"
#include "apps/club/face/face_collect_posts.h"
#include "apps/club/screens/clubd_screens.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/pageswitch/pageswitch.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum {
    BLOCKS_MICROS = 1000,
    BLOCKS_KEPT_BYTES = PAGESERVE_AT_BYTES + PAGESERVE_HOLDS_BYTES + EDGETOKEN_EMAIL_BYTES
};

typedef enum { SEAT_FREE = 0, SEAT_BLOCKS, SEAT_WAITS, SEAT_FIRST } blocks_turn;

typedef struct blocks_seat {
    pageblocks look;
    pageserve_ask kept;
    core_str_t name;
    pageserve_read slowest;
    blocks_turn turn;
    uint32_t person;
    uint32_t homes;
    uint32_t plans;
    uint64_t changes;
    bool looked;
    bool viewer;
    press_ends_seat ends;
    clubd_page_night_fill night;
    char kept_bytes[BLOCKS_KEPT_BYTES];
} blocks_seat;

typedef struct blocks_desk {
    clubd_plan_facts facts;
    uint64_t press_bits;
    uint32_t seated;
    uint32_t reads;
    bool bound;
    face_day_scratch scratch;
    clubd_page_kept kept;
    char title[POSTING_SHEETS_TITLE_BYTES];
    blocks_seat seats[PAGESERVE_CONNECTIONS];
    _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char arena[PAGEBLOCKS_ARENA_BYTES];
} blocks_desk;

static const char BLOCKS_AREA[] = "/?area=";
static const char *const blocks_press_names[CLUBD_PRESS_COUNT] = {"knowhow", "posting", "notifications", "money", "screens"};
static const char *const blocks_press_pages[CLUBD_PRESS_COUNT] = {"knowhow", "posts", NULL, NULL, NULL};
_Static_assert(CALENDAR_VIEW_NAME_BYTES <= POSTING_SHEETS_TITLE_BYTES, "a night's name has room in the title");

static const clubd_press_rules blocks_press_rules = {.is_on = clubd_page_press_on, .is_marked_for = press_ends_marked};
static const press_ends_host blocks_ends = {.state = clubd_page_state, .rights = clubd_page_rights, .is_off = clubd_plan_page_off,
                                            .is_on = clubd_page_press_on};
static const press_form_host blocks_forms = {.state = clubd_page_state, .rights = clubd_page_rights};
static blocks_desk blocks_place;

static const pageserve_asks *blocks_first(void) {
    return &clubd_app_page.asks;
}

static blocks_seat *blocks_seat_of(blocks_desk *desk) {
    return &desk->seats[desk->seated];
}

static const screenbook_book *blocks_book(const blocks_desk *desk) {
    return desk->facts.memory == NULL ? NULL : clubd_page_state(desk->facts.memory, screenbook_state_name, sizeof(screenbook_book));
}

static void blocks_told(void *context, const root_page_facts *facts) {
    blocks_desk *desk = context;
    const root_world *world = facts->memory == NULL ? NULL : facts->memory->crew.world;
    clubd_page_told(blocks_first()->context, facts);
    desk->facts = (clubd_plan_facts){.memory = facts->memory, .links = facts->links, .link_count = facts->link_count, .note = facts->note};
    desk->press_bits = facts->press;
    clubd_press_told(facts->host, &blocks_press_rules);
    press_ends_told(&blocks_ends, facts->memory, &desk->scratch);
    press_form_told(&blocks_forms, facts->memory);
    clubd_press_ports(world == NULL ? NULL : &world->mono, world == NULL ? NULL : &world->random);
    clubd_plan_off_set(facts->off);
    desk->seated = 0;
    desk->bound = clubd_screens_unfit(SIZE_MAX).len == 0 && clubd_plan_fresh(blocks_book(desk));
    for (uint32_t place = 0; place < PAGESERVE_CONNECTIONS; place++) {
        desk->seats[place].turn = SEAT_FREE;
        desk->bound = pageblocks_open(&desk->seats[place].look, desk->arena, sizeof desk->arena) && desk->bound;
    }
}

bool clubd_blocks_check(size_t room, char *problem, uint32_t capacity) {
    core_str_t name = clubd_screens_unfit(room);
    core_buf_t line;
    if (name.len == 0) return true;
    if (!core_buf_init(&line, problem, capacity)) return false;
    core_buf_put_str(&line, core_str_from_cstr("the page's block "));
    core_buf_put_str(&line, name);
    core_buf_put_str(&line, core_str_from_cstr(" does not fit what it reads"));
    return false;
}

static bool blocks_owned(void *context) {
    const blocks_desk *desk = context;
    return desk->bound && clubd_page_has_owner(desk->facts.memory);
}

static pageserve_person blocks_person(void *context, core_str_t email) {
    const blocks_desk *desk = context;
    return clubd_page_person_of(desk->facts.memory, email);
}

static void blocks_turn_to(void *context, uint32_t place) {
    blocks_desk *desk = context;
    desk->seated = place < PAGESERVE_CONNECTIONS ? place : 0;
}

static uint64_t blocks_clock(const blocks_desk *desk) {
    const ports_clock_t *mono = &desk->facts.memory->crew.world->mono;
    return mono->ops->now_ms(mono->ctx);
}

static clubd_try blocks_tried(const blocks_desk *desk, const pageblocks_ask *ask) {
    const may_person *person = ask->asking->person;
    clubd_try tried = {0};
    screenbook_asker asker = {0};
    if (person != NULL) asker = (screenbook_asker){.person = person->person, .owner = (person->flags & MAY_IS_OWNER) != 0};
    clubd_try_read(&tried, blocks_book(desk), &asker, ask->address);
    return tried;
}

static bool blocks_documents(blocks_desk *desk, const pageblocks_ask *ask) {
    blocks_seat *seat = blocks_seat_of(desk);
    if (!clubd_plan_fresh(blocks_book(desk))) return false;
    if (seat->looked && seat->changes == clubd_plan_changes()) return true;
    if (seat->plans > PAGEBLOCKS_ANEW + 1) return false;
    const clubd_try tried = blocks_tried(desk, ask);
    seat->homes = clubd_plan_homes_at(ask->address, &tried);
    seat->changes = clubd_plan_changes();
    seat->looked = true;
    return true;
}

static bool blocks_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    blocks_desk *desk = context;
    const blocks_seat *seat = blocks_seat_of(desk);
    if (!blocks_documents(desk, ask)) return false;
    *moment = (pageblocks_moment){.store = clubd_page_store(desk->facts.memory, seat->homes) + seat->changes, .now_ms = blocks_clock(desk),
                                  .now_s = ask->now_utc};
    return seat->viewer || clubd_page_rights(desk->facts.memory, seat->person, &moment->person);
}

static const void *blocks_state(void *context, const char *name, size_t bytes) {
    const blocks_desk *desk = context;
    return clubd_page_counted(desk->facts.memory, desk->seats[desk->seated].homes, name, bytes);
}

static bool blocks_works_tonight(blocks_desk *desk, const pageblocks_ask *ask) {
    const face_day_from from = {.context = desk, .state = blocks_state, .scratch = &desk->scratch};
    const may_person *person = ask->asking->person;
    if (person == NULL || !clubd_plan_shows_tonight(ask->address)) return false;
    return face_day_works_tonight(&from, &(face_day_ask){.now_utc = ask->now_utc, .person = person->person});
}

static face_day_ask blocks_asker(const blocks_desk *desk, const pageblocks_ask *ask) {
    const may_person *person = clubd_plan_asker(ask->asking);
    if (person == NULL) return (face_day_ask){0};
    return (face_day_ask){.person = person->person, .owner = (person->flags & MAY_IS_OWNER) != 0, .viewer = ask->asking->caller == MAY_CALLER_VIEWER,
                          .lead = clubd_page_leads_money(ask->asking, ask->address), .costs = clubd_page_costs(desk->facts.memory),
                          .costs_page = core_str_eq(clubd_plan_name(ask->address), core_str_from_cstr("money_night"))};
}

static bool blocks_reads_posts(blocks_desk *desk, const pageblocks_ask *ask) {
    const face_day_from from = {.context = desk, .state = blocks_state, .scratch = &desk->scratch};
    const face_day_ask asker = blocks_asker(desk, ask);
    return face_reads_posts(&from, &asker);
}

static bool blocks_name_is(const pageaddress *address, const char *name) {
    return core_str_eq(core_str_from_cstr(address->row->name), core_str_from_cstr(name));
}

static core_str_t blocks_thing_title(blocks_desk *desk, const pageaddress *address, const pageblocks_ask *ask) {
    const face_day_from from = {.context = desk, .state = blocks_state, .scratch = &desk->scratch};
    face_day_ask asker = blocks_asker(desk, ask);
    asker.after = address->path[0];
    if (blocks_name_is(address, "article")) return face_knowhow_title(&from, &asker);
    if (blocks_name_is(address, "group")) return face_bar_title(&from, &asker, true);
    if (blocks_name_is(address, "product")) return face_bar_title(&from, &asker, false);
    if (clubd_plan_shows_posts(ask->address)) return face_posts_title(&from, &asker, desk->title);
    return (core_str_t){0};
}

static const keystore *blocks_store(const blocks_desk *desk) {
    return desk->facts.memory == NULL ? NULL : &desk->facts.memory->vault.store;
}

static bool blocks_keys(const blocks_desk *desk, const pageblocks_ask *ask, keycard_ask *keys) {
    *keys = clubd_page_keys_of(blocks_store(desk), desk->facts.links, desk->facts.link_count);
    keys->show = keycard_shows(keys, KEYCARD_SHOW_WRONG) ? KEYCARD_SHOW_WRONG : KEYCARD_SHOW_FINE;
    if (clubd_plan_shows_tonight(ask->address)) keys->show = KEYCARD_SHOW_NOW;
    face_day_ask asker = blocks_asker(desk, ask);
    asker.keys = keys;
    return face_shows_keys(&asker) && keycard_shows(keys, keys->show);
}

static void blocks_plan_keys(const keycard_ask *keys, pageblocks_plan *plan) {
    bool says[KEYCARD_SHOWS] = {false};
    if (keys != NULL) says[keys->show] = true;
    clubd_plan_keys(plan, says);
}

static void blocks_name_thing(blocks_desk *desk, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    if (address->path_count != 1) return;
    core_str_t title = blocks_thing_title(desk, address, ask);
    if (title.len != 0) plan->page.title = title;
}

static void blocks_night_page(blocks_desk *desk, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    if (!core_str_eq(core_str_from_cstr(address->row->name), core_str_from_cstr("night")) || address->path_count != 1) return;
    const venue_calendar_calendar *calendar = blocks_state(desk, "venue.calendar", sizeof(venue_calendar_calendar));
    clubd_page_night_ask asked = {.calendar = calendar, .scratch = &desk->scratch.calendar,
                                  .night_text = address->path[0], .now_utc = ask->now_utc};
    clubd_page_night_around(&asked, plan, &blocks_seat_of(desk)->night);
}

static pageblocks_found blocks_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    blocks_desk *desk = context;
    desk->facts.viewer = ask->asking->caller == MAY_CALLER_VIEWER;
    desk->facts.works_tonight = blocks_works_tonight(desk, ask);
    desk->facts.costs = clubd_page_costs(desk->facts.memory);
    desk->facts.knowhow_pressed = clubd_page_press_on(CLUBD_PRESS_KNOWHOW);
    desk->facts.tried = blocks_tried(desk, ask);
    blocks_seat_of(desk)->plans++;
    keycard_ask keys;
    desk->facts.keys = blocks_keys(desk, ask, &keys) ? &keys : NULL;
    pageblocks_found found = clubd_plan_page(&desk->facts, address, ask, plan);
    const keycard_ask *shown = desk->facts.keys;
    desk->facts.keys = NULL;
    if (found != PAGEBLOCKS_PAGE) return found;
    blocks_plan_keys(shown, plan);
    if (clubd_plan_shows_posts(ask->address)) clubd_plan_posts(plan, blocks_reads_posts(desk, ask));
    blocks_name_thing(desk, address, ask, plan);
    blocks_night_page(desk, address, ask, plan);
    return found;
}

static bool blocks_tried_page(void *context, const pageblocks_ask *ask, const pageblocks_plan *plan, pageaddress *address) {
    blocks_desk *desk = context;
    desk->facts.tried = blocks_tried(desk, ask);
    return clubd_plan_tried(&desk->facts, ask, plan, address);
}

static uint64_t blocks_mark(void *context) {
    const screenbook_book *book = blocks_book(context);
    return book == NULL ? 0 : screenbook_changes(book);
}

static bool blocks_leads(void *context, const pageblocks_ask *ask, const pageaddress_row *page) {
    return context != NULL && clubd_plan_leads(ask->asking, page);
}

static void blocks_timed(blocks_desk *desk, const char *read, uint64_t since) {
    blocks_seat *seat = blocks_seat_of(desk);
    uint64_t micros = (blocks_clock(desk) - since) * BLOCKS_MICROS;
    desk->reads++;
    if (seat->slowest.name.len > 0 && micros <= seat->slowest.micros) return;
    seat->slowest.name = core_str_from_cstr(read);
    seat->slowest.micros = micros < UINT32_MAX ? micros & UINT32_MAX : UINT32_MAX;
}

static bool blocks_posts_closed(const pageblocks_source *source) {
    return strcmp(source->look->read, "posting.waiting_count") == 0 && clubd_plan_page_off("posts");
}

static face_day_ask blocks_day_of(const blocks_desk *desk, const pageblocks_ask *ask, const pageblocks_source *source) {
    face_day_ask day = blocks_asker(desk, ask);
    day.look = source->look;
    day.arguments = source->arguments;
    day.after = source->after;
    day.now_utc = ask->now_utc;
    day.rows = source->rows;
    day.tonight_drawn = clubd_plan_shows_tonight(ask->address);
    day.may_press = clubd_page_press_on(CLUBD_PRESS_KNOWHOW) && !day.viewer;
    return day;
}

static pageblocks_state blocks_read_open(blocks_desk *desk, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    face_day_from from = {.context = desk, .state = blocks_state, .scratch = &desk->scratch};
    face_day_ask day = blocks_day_of(desk, ask, source);
    face_day_answer read = {.place = answer->place, .capacity = answer->capacity};
    uint64_t since = blocks_clock(desk);
    const keycard_ask keys = clubd_page_keys_of(blocks_store(desk), desk->facts.links, desk->facts.link_count);
    day.keys = &keys;
    const uint32_t homes = blocks_seat_of(desk)->homes;
    const clubd_page_kept_read kept = {.from = &from, .ask = &day, .homes = homes, .events = clubd_page_store(desk->facts.memory, homes)};
    bool whole = source->only.len == 0 && clubd_page_kept_collect(&desk->kept, &kept, &read);
    blocks_timed(desk, source->look->read, since);
    answer->bytes = read.bytes;
    answer->before = read.before;
    answer->gone = read.gone;
    return whole ? PAGEBLOCKS_READ : PAGEBLOCKS_FAILED;
}

static pageblocks_state blocks_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    if (blocks_posts_closed(source)) {
        answer->bytes = 0;
        answer->before = 0;
        answer->gone = false;
        return PAGEBLOCKS_READ;
    }
    return blocks_read_open(context, ask, source, answer);
}

static core_str_t blocks_keep(core_buf_t *kept, core_str_t text) {
    size_t from = core_buf_len(kept);
    core_buf_put_str(kept, text);
    core_str_t all = core_buf_str(kept);
    return (core_str_t){.ptr = all.ptr + from, .len = all.len - from};
}

static bool blocks_wait_for_first(blocks_seat *seat, const pageserve_ask *ask) {
    core_buf_t kept;
    if (!core_buf_init(&kept, seat->kept_bytes, sizeof seat->kept_bytes)) return false;
    seat->kept = *ask;
    seat->kept.address = blocks_keep(&kept, ask->address);
    seat->kept.holds = blocks_keep(&kept, ask->holds);
    seat->kept.email = blocks_keep(&kept, ask->email);
    seat->kept.from = (core_str_t){0};
    seat->kept.was = (core_str_t){0};
    seat->turn = SEAT_WAITS;
    return !core_buf_overflow(&kept);
}

static bool blocks_first_free(const blocks_desk *desk) {
    for (uint32_t place = 0; place < PAGESERVE_CONNECTIONS; place++) {
        if (desk->seats[place].turn == SEAT_FIRST) return false;
    }
    return true;
}

static void blocks_drop(void *context) {
    blocks_desk *desk = context;
    blocks_seat *seat = blocks_seat_of(desk);
    if (seat->turn == SEAT_FIRST) clubd_page_drop(blocks_first()->context);
    if (seat->turn == SEAT_BLOCKS) pageblocks_drop(&seat->look);
    seat->turn = SEAT_FREE;
}

static bool blocks_begin_own(blocks_desk *desk, const pageserve_ask *ask) {
    const pageblocks_asks asks = {.context = desk, .rules = &clubd_plan_rules, .now = blocks_now, .plan = blocks_plan, .read = blocks_read,
                                  .tried = blocks_tried_page, .leads = blocks_leads};
    blocks_seat *seat = blocks_seat_of(desk);
    may_person person;
    bool viewer = ask->person.standing == PAGESERVE_VIEWER;
    may_asking asking = {.person = viewer ? NULL : &person, .now_s = ask->now_utc, .caller = viewer ? MAY_CALLER_VIEWER : CALL_CALLER_PERSON,
                         .door = MAY_DOOR_PAGE};
    pageblocks_ask own = {.asking = &asking, .address = ask->address, .from = ask->from, .holds = ask->holds, .now_utc = ask->now_utc,
                          .wide = ask->wide < CLUBD_BLOCKS_WIDEST ? ask->wide : CLUBD_BLOCKS_WIDEST};
    if (!viewer && !clubd_page_rights(desk->facts.memory, ask->person.number, &person)) return false;
    seat->person = viewer ? 0 : ask->person.number;
    seat->viewer = viewer;
    seat->looked = false;
    seat->plans = 0;
    seat->name = clubd_plan_name(ask->address);
    seat->turn = SEAT_BLOCKS;
    return pageblocks_begin(&seat->look, &own, &asks);
}

static bool blocks_draws(const pageserve_ask *ask) {
    if (ask->person.standing == PAGESERVE_KNOWN) return true;
    return ask->person.standing == PAGESERVE_VIEWER && !core_str_starts_with(ask->address, core_str_from_cstr(BLOCKS_AREA));
}

static bool blocks_begin(void *context, const pageserve_ask *ask) {
    blocks_desk *desk = context;
    blocks_seat *seat = blocks_seat_of(desk);
    blocks_drop(desk);
    seat->slowest = (pageserve_read){0};
    seat->name = core_str_from_cstr("other");
    press_ends_begin(&seat->ends, ask);
    if (blocks_draws(ask) ? blocks_begin_own(desk, ask) : blocks_wait_for_first(seat, ask)) return true;
    blocks_drop(desk);
    return false;
}

static pageserve_step blocks_step_first(blocks_seat *seat, core_buf_t *lines) {
    const pageserve_asks *first = blocks_first();
    pageserve_step step = clubd_page_step(first->context, lines);
    seat->slowest = first->slowest_read(first->context);
    if (step != PAGESERVE_MORE) seat->turn = SEAT_FREE;
    return step;
}

static pageserve_step blocks_step_waiting(const blocks_desk *desk, blocks_seat *seat) {
    const pageserve_asks *first = blocks_first();
    if (!blocks_first_free(desk)) return PAGESERVE_WAITS;
    seat->turn = SEAT_FREE;
    if (!first->begin(first->context, &seat->kept)) return PAGESERVE_FAILED;
    seat->name = first->page_name(first->context);
    seat->turn = SEAT_FIRST;
    return PAGESERVE_MORE;
}

static pageserve_step blocks_step_own(blocks_seat *seat, core_buf_t *lines) {
    switch (pageblocks_step(&seat->look, lines)) {
        case PAGEBLOCKS_MORE:
            return PAGESERVE_MORE;
        case PAGEBLOCKS_WAITS:
            return PAGESERVE_WAITS;
        case PAGEBLOCKS_DONE:
            seat->turn = SEAT_FREE;
            return PAGESERVE_DONE;
        default:
            seat->turn = SEAT_FREE;
            return PAGESERVE_FAILED;
    }
}

static pageserve_step blocks_step_any(void *context, core_buf_t *lines) {
    blocks_desk *desk = context;
    blocks_seat *seat = blocks_seat_of(desk);
    if (seat->turn == SEAT_BLOCKS) return blocks_step_own(seat, lines);
    if (seat->turn == SEAT_FIRST) return blocks_step_first(seat, lines);
    return seat->turn == SEAT_WAITS ? blocks_step_waiting(desk, seat) : PAGESERVE_FAILED;
}

static pageserve_step blocks_step(void *context, core_buf_t *lines) {
    blocks_seat *seat = blocks_seat_of(context);
    return press_ends_finish(&seat->ends, blocks_step_any(context, lines), lines);
}

static core_str_t blocks_name(void *context) {
    return blocks_seat_of(context)->name;
}

static pageserve_read blocks_slowest(void *context) {
    return blocks_seat_of(context)->slowest;
}

uint32_t clubd_blocks_reads(void) {
    return blocks_place.reads;
}

bool clubd_blocks_free(void) {
    for (uint32_t place = 0; place < PAGESERVE_CONNECTIONS; place++) {
        if (blocks_place.seats[place].turn != SEAT_FREE) return false;
    }
    return true;
}

static bool blocks_switch_said(const pageswitch_result *result, uint64_t *bits, char *bad) {
    *bits = result->bits;
    if (result->understood) return true;
    memcpy(bad, result->bad, result->bad_len);
    bad[result->bad_len] = '\0';
    return false;
}

static bool blocks_read_off(core_str_t line, uint64_t *bits, char *bad, size_t bad_cap) {
    pageswitch_result result;
    if (bad == NULL || bad_cap <= PAGESWITCH_BAD_BYTES) return false;
    (void)pageswitch_read_known(line, clubd_plan_off_names, CLUBD_PLAN_OFF_NAMES, &result);
    return blocks_switch_said(&result, bits, bad);
}

static bool blocks_read_press(core_str_t line, uint64_t *bits, char *bad, size_t bad_cap) {
    pageswitch_result result;
    if (bad == NULL || bad_cap <= PAGESWITCH_BAD_BYTES) return false;
    (void)pageswitch_read(line, blocks_press_names, CLUBD_PRESS_COUNT, &result);
    return blocks_switch_said(&result, bits, bad);
}

bool clubd_page_press_on(clubd_press_family family) {
    uint32_t bit = (uint32_t)family;
    if (bit >= CLUBD_PRESS_COUNT || clubd_plan_page_off(blocks_press_pages[bit])) return false;
    return (blocks_place.press_bits & (UINT64_C(1) << bit)) != 0;
}

static const pageserve_file blocks_files[] = {
    {.name = "club.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_script, .len = CLUBD_CLUB_SCRIPT_BYTES},
    {.name = "club.css", .type = "text/css; charset=utf-8", .bytes = clubd_club_style_wide, .len = CLUBD_CLUB_WIDE_BYTES},
    {.name = "emoji.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_emoji, .len = CLUBD_CLUB_EMOJI_BYTES},
    {.name = "form.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_form, .len = CLUBD_CLUB_FORM_BYTES},
};

const root_club_page clubd_blocks_page = {
    .asks = {.context = &blocks_place, .person = blocks_person, .begin = blocks_begin, .step = blocks_step, .drop = blocks_drop,
             .page_name = blocks_name, .slowest_read = blocks_slowest, .turn_to = blocks_turn_to,
             .mark = blocks_mark, .places = PAGESERVE_CONNECTIONS},
    .told = blocks_told,
    .owned = blocks_owned,
    .need_of = clubd_page_need_of,
    .read_off = blocks_read_off,
    .read_press = blocks_read_press,
    .presses = {.context = NULL, .begin = clubd_press_begin, .step = clubd_press_step, .drop = clubd_press_drop},
    .shell = {.bytes = clubd_club_page, .len = CLUBD_CLUB_SHELL_BYTES},
    .files = blocks_files,
    .file_count = sizeof blocks_files / sizeof blocks_files[0],
    .files_mark = "000000000000",
    .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S,
    .viewers = true,
};
