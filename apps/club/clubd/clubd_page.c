#include "apps/club/clubd/clubd_page.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/club_emoji.h"
#include "apps/club/clubd/club_page.h"
#include "apps/club/clubd/club_script.h"
#include "apps/club/clubd/club_style.h"
#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/plan/clubd_page_need.h"
#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/page_first.h"
#include "apps/club/clubd/page_first_narrow.h"
#include "lib/view/may/may.h"
#include "lib/view/words/words.h"
#include "rt/require.h"
#include "systems/front/system/front_needs.h"

_Static_assert((int)PAGESERVE_HOLD_COMPONENTS == (int)SCREENFRAME_ALL_COMPONENTS && (int)PAGESERVE_HOLD_VALUES == (int)SCREENFRAME_ALL_VALUES,
               "the server takes back every weight a page may have");
_Static_assert((int)PAGESERVE_HOLD_BYTES == (int)SCREENFRAME_ALL_BYTES && (int)PAGESERVE_HOLD_SETTINGS == (int)SCREENFRAME_ALL_KEPT,
               "the server takes back every weight a page may have");

enum {
    CLUB_NOTES = 2,
    CLUB_NARROW_BELOW = 360,
    CLUB_MICROS = 1000,
    CLUB_UTC_OFFSET_S = 7200
};

enum { CLUBD_PAGE_TONIGHT = 1, CLUBD_PAGE_SOURCES = 4, CLUBD_PAGE_AREAS = 5, CLUBD_PAGE_VIEWER_COLUMNS = 6, CLUBD_PAGE_WORDED_LINKS = 4 };

_Static_assert(ROOT_PAGE_LINK_BYTES <= SCREENFRAME_LINK_BYTES, "a link that the settings take fits on the page");

typedef struct clubd_page_desk {
    const root_memory *memory;
    const root_page_link *links;
    size_t link_count;
    core_str_t note;
    core_str_t name;
    pageserve_read slowest;
    const char *area_words;
    bool viewer;
    screenframe_note notes[CLUB_NOTES];
    screenframe_link shown[ROOT_PAGE_LINKS];
    pagelook_words words[CLUBD_PAGE_SOURCES];
    char title[WORDS_LONG_DAY_BYTES];
    char clock[WORDS_CLOCK_BYTES];
    pagelook look;
    _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char arena[PAGELOOK_ARENA_BYTES];
} clubd_page_desk;

typedef struct clubd_link_words {
    const char *name;
    const char *words;
    bool viewer_too;
} clubd_link_words;

typedef struct clubd_area_words {
    const char *name;
    const char *words;
} clubd_area_words;

static const clubd_link_words clubd_page_links[CLUBD_PAGE_WORDED_LINKS] = {
    {.name = "keys", .words = "Keys for posting"},
    {.name = "staff", .words = "Staff app: door and seating"},
    {.name = "shift_sheet", .words = "Open the shift sheet"},
    {.name = "site", .words = "Our website", .viewer_too = true},
};

static const clubd_area_words clubd_page_areas[CLUBD_PAGE_AREAS] = {
    {.name = "bar", .words = "The standard page of the bar. Today every area has the same one."},
    {.name = "door", .words = "The standard page of the door. Today every area has the same one."},
    {.name = "host", .words = "The standard page of the hosts. Today every area has the same one."},
    {.name = "events", .words = "The standard page of the events. Today every area has the same one."},
    {.name = "office", .words = "The standard page of the office. Today every area has the same one."},
};

static const char CLUBD_PAGE_VIEWER[] = "Viewer, look only";
static const char CLUBD_PAGE_CLOSED[] = "Not for this login: ";
static const char CLUBD_PAGE_NIGHTS[] = "nights";
static const char *const clubd_page_nights_also[] = {"id"};
static const char *const clubd_page_viewer_columns[CLUBD_PAGE_VIEWER_COLUMNS] = {"id", "title", "night_day", "start_at", "near", "from_before"};

static const pagelook_words clubd_page_sources[CLUBD_PAGE_SOURCES] = {
    {.source = "next", .name = "Your next shift", .area = "the shifts", .calm = "No shift is known for you."},
    [CLUBD_PAGE_TONIGHT] = {.source = "tonight", .name = "Tonight", .area = "the calendar", .calm = "No night is planned for tonight.",
     .one = "night", .many = "nights"},
    {.source = CLUBD_PAGE_NIGHTS, .name = "The coming nights", .area = "the calendar", .calm = "No later nights are planned yet.",
     .one = "night", .many = "nights", .also = clubd_page_nights_also, .also_count = 1},
    {.source = "shifts", .name = "Your shifts", .area = "the shifts", .calm = "New shifts stand here as soon as they are entered.",
     .one = "shift", .many = "shifts"},
};

static clubd_page_desk clubd_page_place;

void clubd_page_told(void *context, const root_page_facts *facts) {
    clubd_page_desk *desk = context;
    pagelook_drop(&desk->look);
    desk->memory = facts->memory;
    desk->links = facts->links;
    desk->link_count = facts->link_count;
    desk->note = facts->note;
    rigor_require(pagelook_open(&desk->look, desk->arena, sizeof desk->arena));
}

static bool clubd_page_owned(void *context) {
    const clubd_page_desk *desk = context;
    return clubd_page_has_owner(desk->memory);
}

static pageserve_person clubd_page_person(void *context, core_str_t email) {
    const clubd_page_desk *desk = context;
    return clubd_page_person_of(desk->memory, email);
}

static const char *clubd_page_link_words(const clubd_page_desk *desk, const root_page_link *link, bool owner) {
    if (!clubd_page_link_met(link, owner)) return NULL;
    for (size_t index = 0; index < CLUBD_PAGE_WORDED_LINKS; index++) {
        const clubd_link_words *known = &clubd_page_links[index];
        if (core_str_eq(link->name, core_str_from_cstr(known->name))) return known->viewer_too || !desk->viewer ? known->words : NULL;
    }
    return NULL;
}

static uint32_t clubd_page_put_links(clubd_page_desk *desk, uint32_t person) {
    bool owner = clubd_page_is_owner(desk->memory, person);
    uint32_t count = 0;
    for (size_t index = 0; index < desk->link_count && index < ROOT_PAGE_LINKS; index++) {
        const char *words = clubd_page_link_words(desk, &desk->links[index], owner);
        if (words == NULL) continue;
        desk->shown[count] = (screenframe_link){.words = core_str_from_cstr(words), .address = desk->links[index].address};
        count++;
    }
    return count;
}

static bool clubd_page_let_in(uint8_t standing) {
    return standing == PAGESERVE_KNOWN || standing == PAGESERVE_VIEWER;
}

static screenframe_note clubd_page_words_note(uint8_t standing) {
    if (clubd_page_let_in(standing)) {
        return (screenframe_note){.name = core_str_from_cstr("no_page"), .words = core_str_from_cstr("There is no such page for you."),
                                  .button = core_str_from_cstr("To Tonight"), .action = core_str_from_cstr("_go./")};
    }
    return (screenframe_note){.name = core_str_from_cstr("unknown"),
                              .words = core_str_from_cstr("This sign-in is not known here. Ask an owner of the club.")};
}

static uint32_t clubd_page_put_note(clubd_page_desk *desk, uint8_t standing) {
    if (desk->area_words != NULL) {
        desk->notes[0] = (screenframe_note){.name = core_str_from_cstr("area"), .words = core_str_from_cstr(desk->area_words)};
        return 1;
    }
    if (standing != PAGESERVE_KNOWN || desk->note.len == 0) return 0;
    desk->notes[0] = (screenframe_note){.name = core_str_from_cstr("practice"), .words = desk->note};
    return 1;
}

static core_str_t clubd_page_document(uint32_t wide) {
    if (wide < CLUB_NARROW_BELOW) return (core_str_t){(const char *)clubd_page_first_narrow, clubd_page_first_narrow_len};
    return (core_str_t){(const char *)clubd_page_first, clubd_page_first_len};
}

static const pagelook_words *clubd_page_put_words(clubd_page_desk *desk, int64_t now_utc) {
    bool over = clubd_page_evening_over(desk->memory, now_utc);
    for (size_t index = 0; index < CLUBD_PAGE_SOURCES; index++) {
        desk->words[index] = clubd_page_sources[index];
        if (!desk->viewer) continue;
        desk->words[index].only = clubd_page_viewer_columns;
        desk->words[index].only_count = CLUBD_PAGE_VIEWER_COLUMNS;
    }
    if (over) desk->words[CLUBD_PAGE_TONIGHT].calm = "Nothing more is planned for tonight.";
    return desk->words;
}

static pagelook_page clubd_page_of(clubd_page_desk *desk, const pageserve_ask *ask, bool first) {
    pagelook_page page = {.screen = core_str_from_cstr("first"), .notes = desk->notes, .links = desk->shown,
                          .note_count = clubd_page_put_note(desk, ask->person.standing),
                          .closed = core_str_from_cstr(desk->viewer ? CLUBD_PAGE_CLOSED : "")};
    if (!first) {
        desk->notes[page.note_count] = clubd_page_words_note(ask->person.standing);
        page.note_count++;
        return page;
    }
    page.document = clubd_page_document(ask->wide);
    page.rules = &clubd_page_rules;
    page.words = clubd_page_put_words(desk, ask->now_utc);
    page.next_answered = true;
    page.word_count = CLUBD_PAGE_SOURCES;
    page.link_count = clubd_page_put_links(desk, ask->person.number);
    return page;
}

static core_str_t clubd_page_title(clubd_page_desk *desk, const pageserve_ask *ask) {
    int32_t day = words_shown_day(ask->now_utc, CLUB_UTC_OFFSET_S);
    size_t len = ask->wide < CLUB_NARROW_BELOW ? words_day_text(day, desk->title, sizeof desk->title)
                                               : words_long_day_text(day, desk->title, sizeof desk->title);
    return (core_str_t){desk->title, len};
}

static core_str_t clubd_page_asker(const clubd_page_desk *desk, const pageserve_ask *ask) {
    core_str_t name = venue_people_name(clubd_page_people(desk->memory), ask->person.number);
    if (desk->viewer) return core_str_from_cstr(CLUBD_PAGE_VIEWER);
    return ask->person.standing == PAGESERVE_KNOWN && name.len > 0 ? name : ask->email;
}

static pagelook_ask clubd_page_ask(clubd_page_desk *desk, const pageserve_ask *ask) {
    size_t clock_len = words_clock_text(ask->now_utc, CLUB_UTC_OFFSET_S, desk->clock, sizeof desk->clock);
    return (pagelook_ask){.route = ask->address, .title = clubd_page_title(desk, ask), .read_at = {desk->clock, clock_len},
                          .person = clubd_page_asker(desk, ask), .now_utc = ask->now_utc, .number = ask->person.number,
                          .base_offset_s = CLUB_UTC_OFFSET_S, .held = ask->holds.len > 0};
}

static uint64_t clubd_page_now(const clubd_page_desk *desk) {
    const ports_clock_t *mono = &desk->memory->crew.world->mono;
    return mono->ops->now_ms(mono->ctx);
}

static bool clubd_page_open(const clubd_page_desk *desk, const pagelook_ask *ask, const pagelook_source *source) {
    const may_asking asking = {.now_s = ask->now_utc, .caller = MAY_CALLER_VIEWER, .door = MAY_DOOR_PAGE};
    core_str_t read = core_str_from_cstr(source->read->name);
    if (!desk->viewer) return true;
    return core_str_eq(read, core_str_from_cstr("calendar.upcoming")) && may_decide(&front_needs, &asking, read).allowed;
}

static pagelook_state clubd_page_asked(void *context, const pagelook_ask *ask, const pagelook_source *source, pagelook_answer *answer) {
    clubd_page_desk *desk = context;
    if (!clubd_page_open(desk, ask, source)) return PAGELOOK_DENIED;
    uint64_t start = clubd_page_now(desk);
    pagelook_state state = clubd_page_read(desk->memory, ask, source, answer);
    uint64_t micros = (clubd_page_now(desk) - start) * CLUB_MICROS;
    if (desk->slowest.name.len == 0 || micros > desk->slowest.micros) {
        desk->slowest.name = core_str_from_cstr(source->read->name);
        desk->slowest.micros = micros < UINT32_MAX ? micros & UINT32_MAX : UINT32_MAX;
    }
    return state;
}

static bool clubd_page_after(core_str_t names, core_str_t *after) {
    core_str_t name = {0};
    core_str_t value = {0};
    core_str_t source = {0};
    if (!core_str_split_once(names, core_str_from_cstr("="), &name, &value)) return false;
    if (!core_str_split_once(value, core_str_from_cstr("."), &source, after)) return false;
    if (!core_str_eq(name, core_str_from_cstr("after")) || !core_str_eq(source, core_str_from_cstr(CLUBD_PAGE_NIGHTS))) return false;
    return after->len == WORDS_UUID_BYTES;
}

static bool clubd_page_area(clubd_page_desk *desk, core_str_t *names) {
    static const char asked[] = "area=";
    core_str_t name = {0};
    core_str_t rest = {0};
    if (!desk->viewer || !core_str_starts_with(*names, core_str_from_cstr(asked))) return true;
    name = (core_str_t){.ptr = names->ptr + sizeof asked - 1u, .len = names->len - (sizeof asked - 1u)};
    if (core_str_split_once(name, core_str_from_cstr(","), &name, &rest) && rest.len == 0) return false;
    for (size_t index = 0; index < CLUBD_PAGE_AREAS; index++) {
        if (core_str_eq(name, core_str_from_cstr(clubd_page_areas[index].name))) desk->area_words = clubd_page_areas[index].words;
    }
    *names = rest;
    return desk->area_words != NULL;
}

static bool clubd_page_names(clubd_page_desk *desk, core_str_t names, core_str_t *after) {
    if (!clubd_page_area(desk, &names)) return false;
    if (names.len == 0 && desk->area_words != NULL) return true;
    return clubd_page_after(names, after);
}

static bool clubd_page_begin(void *context, const pageserve_ask *ask) {
    clubd_page_desk *desk = context;
    const pagelook_asks asks = {.context = desk, .read = clubd_page_asked};
    core_str_t path = ask->address;
    core_str_t names = {0};
    core_str_t after = {0};
    bool more = core_str_split_once(ask->address, core_str_from_cstr("?"), &path, &names);
    bool first = clubd_page_let_in(ask->person.standing) && core_str_eq(path, core_str_from_cstr("/"));
    desk->viewer = ask->person.standing == PAGESERVE_VIEWER;
    desk->area_words = NULL;
    if (first && more && !clubd_page_names(desk, names, &after)) return false;
    pagelook_page page = clubd_page_of(desk, ask, first);
    pagelook_ask asked = clubd_page_ask(desk, ask);
    asked.after = after;
    asked.after_source = core_str_from_cstr(after.len > 0 ? CLUBD_PAGE_NIGHTS : "");
    desk->name = core_str_from_cstr(first ? "tonight" : "other");
    desk->slowest = (pageserve_read){0};
    return pagelook_begin(&desk->look, &page, &asked, &asks);
}

pageserve_step clubd_page_step(void *context, core_buf_t *lines) {
    clubd_page_desk *desk = context;
    pagelook_turn turn = pagelook_step(&desk->look, lines);
    if (turn == PAGELOOK_MORE) return PAGESERVE_MORE;
    return turn == PAGELOOK_DONE ? PAGESERVE_DONE : PAGESERVE_FAILED;
}

void clubd_page_drop(void *context) {
    clubd_page_desk *desk = context;
    pagelook_drop(&desk->look);
}

static core_str_t clubd_page_name(void *context) {
    const clubd_page_desk *desk = context;
    return desk->name;
}

static pageserve_read clubd_page_slowest(void *context) {
    const clubd_page_desk *desk = context;
    return desk->slowest;
}

static const pageserve_file clubd_page_files[] = {
    {.name = "club.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_script, .len = CLUBD_CLUB_SCRIPT_BYTES},
    {.name = "club.css", .type = "text/css; charset=utf-8", .bytes = clubd_club_style, .len = CLUBD_CLUB_STYLE_BYTES},
    {.name = "emoji.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_emoji, .len = CLUBD_CLUB_EMOJI_BYTES},
};

const root_club_page clubd_app_page = {
    .asks = {.context = &clubd_page_place, .person = clubd_page_person, .begin = clubd_page_begin, .step = clubd_page_step,
             .drop = clubd_page_drop, .page_name = clubd_page_name, .slowest_read = clubd_page_slowest},
    .told = clubd_page_told,
    .owned = clubd_page_owned,
    .need_of = clubd_page_need_of,
    .switched = &clubd_blocks_page,
    .shell = {.bytes = clubd_club_page, .len = CLUBD_CLUB_SHELL_BYTES},
    .files = clubd_page_files,
    .file_count = sizeof clubd_page_files / sizeof clubd_page_files[0],
    .files_mark = "000000000000",
    .base_offset_s = CLUB_UTC_OFFSET_S,
    .viewers = true,
};
