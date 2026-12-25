#include "apps/club/clubd/clubd_page.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/club/clubd/club_page.h"
#include "apps/club/clubd/club_script.h"
#include "apps/club/clubd/club_style.h"
#include "apps/club/clubd/clubd_page_reads.h"
#include "apps/club/clubd/page_first.h"
#include "apps/club/clubd/page_first_narrow.h"
#include "lib/view/words/words.h"

enum {
    CLUB_NOTES = 2,
    CLUB_NARROW_BELOW = 360,
    CLUB_MICROS = 1000,
    CLUB_UTC_OFFSET_S = 7200
};

enum { CLUBD_PAGE_TONIGHT = 1, CLUBD_PAGE_SOURCES = 4 };

_Static_assert(ROOT_PAGE_LINK_BYTES <= SCREENFRAME_LINK_BYTES, "a link that the settings take fits on the page");

typedef struct clubd_page_desk {
    const root_memory *memory;
    const root_page_link *links;
    size_t link_count;
    core_str_t note;
    core_str_t name;
    pageserve_read slowest;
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
    bool owners_only;
} clubd_link_words;

static const clubd_link_words clubd_page_links[ROOT_PAGE_LINKS] = {
    {.name = "keys", .words = "Keys for posting", .owners_only = true},
    {.name = "staff", .words = "Staff app: door and seating"},
    {.name = "shift_sheet", .words = "Open the shift sheet"},
    {.name = "site", .words = "Our website"},
};

static const char CLUBD_PAGE_NIGHTS[] = "nights";
static const char *const clubd_page_nights_also[] = {"id"};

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

static void clubd_page_told(void *context, const root_page_facts *facts) {
    clubd_page_desk *desk = context;
    pagelook_drop(&desk->look);
    desk->memory = facts->memory;
    desk->links = facts->links;
    desk->link_count = facts->link_count;
    desk->note = facts->note;
    (void)pagelook_open(&desk->look, desk->arena, sizeof desk->arena);
}

static bool clubd_page_owned(void *context) {
    const clubd_page_desk *desk = context;
    const people_owners *owners = clubd_page_owners(desk->memory);
    return owners != NULL && owners->count > 0;
}

static pageserve_person clubd_page_person(void *context, core_str_t email) {
    const clubd_page_desk *desk = context;
    const venue_people_people *people = clubd_page_people(desk->memory);
    uint32_t number = venue_people_by_email(people, email);
    if (number != 0 && venue_people_active(people, number)) return (pageserve_person){.number = number, .standing = PAGESERVE_KNOWN};
    return (pageserve_person){.standing = PAGESERVE_NOBODY};
}

static const char *clubd_page_link_words(core_str_t name, bool owner) {
    for (size_t index = 0; index < ROOT_PAGE_LINKS; index++) {
        const clubd_link_words *known = &clubd_page_links[index];
        if (core_str_eq(name, core_str_from_cstr(known->name))) return known->owners_only && !owner ? NULL : known->words;
    }
    return NULL;
}

static uint32_t clubd_page_put_links(clubd_page_desk *desk, uint32_t person) {
    bool owner = clubd_page_is_owner(desk->memory, person);
    uint32_t count = 0;
    for (size_t index = 0; index < desk->link_count && index < ROOT_PAGE_LINKS; index++) {
        const char *words = clubd_page_link_words(desk->links[index].name, owner);
        if (words == NULL) continue;
        desk->shown[count] = (screenframe_link){.words = core_str_from_cstr(words), .address = desk->links[index].address};
        count++;
    }
    return count;
}

static screenframe_note clubd_page_words_note(uint8_t standing) {
    if (standing == PAGESERVE_KNOWN) {
        return (screenframe_note){.name = core_str_from_cstr("no_page"), .words = core_str_from_cstr("There is no such page for you."),
                                  .button = core_str_from_cstr("To Tonight"), .action = core_str_from_cstr("_go./")};
    }
    return (screenframe_note){.name = core_str_from_cstr("unknown"),
                              .words = core_str_from_cstr("This sign-in is not known here. Ask an owner of the club.")};
}

static uint32_t clubd_page_put_note(clubd_page_desk *desk, uint8_t standing) {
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
    for (size_t index = 0; index < CLUBD_PAGE_SOURCES; index++) desk->words[index] = clubd_page_sources[index];
    if (over) desk->words[CLUBD_PAGE_TONIGHT].calm = "Nothing more is planned for tonight.";
    return desk->words;
}

static pagelook_page clubd_page_of(clubd_page_desk *desk, const pageserve_ask *ask, bool first) {
    pagelook_page page = {.screen = core_str_from_cstr("first"), .notes = desk->notes, .links = desk->shown,
                          .note_count = clubd_page_put_note(desk, ask->person.standing)};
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

static pagelook_ask clubd_page_ask(clubd_page_desk *desk, const pageserve_ask *ask) {
    core_str_t name = venue_people_name(clubd_page_people(desk->memory), ask->person.number);
    size_t clock_len = words_clock_text(ask->now_utc, CLUB_UTC_OFFSET_S, desk->clock, sizeof desk->clock);
    bool named = ask->person.standing == PAGESERVE_KNOWN && name.len > 0;
    return (pagelook_ask){.route = ask->address, .title = clubd_page_title(desk, ask), .read_at = {desk->clock, clock_len},
                          .person = named ? name : ask->email, .now_utc = ask->now_utc, .number = ask->person.number,
                          .held = ask->holds.len > 0};
}

static uint64_t clubd_page_now(const clubd_page_desk *desk) {
    const ports_clock_t *mono = &desk->memory->crew.world->mono;
    return mono->ops->now_ms(mono->ctx);
}

static pagelook_state clubd_page_asked(void *context, const pagelook_ask *ask, const pagelook_source *source, pagelook_answer *answer) {
    clubd_page_desk *desk = context;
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

static bool clubd_page_begin(void *context, const pageserve_ask *ask) {
    clubd_page_desk *desk = context;
    const pagelook_asks asks = {.context = desk, .read = clubd_page_asked};
    core_str_t path = ask->address;
    core_str_t names = {0};
    core_str_t after = {0};
    bool more = core_str_split_once(ask->address, core_str_from_cstr("?"), &path, &names);
    bool first = ask->person.standing == PAGESERVE_KNOWN && core_str_eq(path, core_str_from_cstr("/"));
    if (first && more && !clubd_page_after(names, &after)) return false;
    pagelook_page page = clubd_page_of(desk, ask, first);
    pagelook_ask asked = clubd_page_ask(desk, ask);
    asked.after = after;
    asked.after_source = core_str_from_cstr(after.len > 0 ? CLUBD_PAGE_NIGHTS : "");
    desk->name = core_str_from_cstr(first ? "tonight" : "other");
    desk->slowest = (pageserve_read){0};
    return pagelook_begin(&desk->look, &page, &asked, &asks);
}

static pageserve_step clubd_page_step(void *context, core_buf_t *lines) {
    clubd_page_desk *desk = context;
    pagelook_turn turn = pagelook_step(&desk->look, lines);
    if (turn == PAGELOOK_MORE) return PAGESERVE_MORE;
    return turn == PAGELOOK_DONE ? PAGESERVE_DONE : PAGESERVE_FAILED;
}

static void clubd_page_drop(void *context) {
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
};

const root_club_page clubd_app_page = {
    .asks = {.context = &clubd_page_place, .person = clubd_page_person, .begin = clubd_page_begin, .step = clubd_page_step,
             .drop = clubd_page_drop, .page_name = clubd_page_name, .slowest_read = clubd_page_slowest},
    .told = clubd_page_told,
    .owned = clubd_page_owned,
    .shell = {.bytes = clubd_club_page, .len = CLUBD_CLUB_SHELL_BYTES},
    .files = clubd_page_files,
    .file_count = sizeof clubd_page_files / sizeof clubd_page_files[0],
    .files_mark = "000000000000",
    .base_offset_s = CLUB_UTC_OFFSET_S,
};
