#include "apps/club/clubd/clubd_page_blocks.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/club_page.h"
#include "apps/club/clubd/club_script.h"
#include "apps/club/clubd/club_style_wide.h"
#include "apps/club/clubd/clubd_page.h"
#include "apps/club/clubd/clubd_page_need.h"
#include "apps/club/clubd/clubd_page_plan.h"
#include "apps/club/clubd/clubd_page_reads.h"
#include "apps/club/face/face_collect_day.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/view/words/words.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum {
    BLOCKS_MICROS = 1000,
    BLOCKS_KEPT_BYTES = PAGESERVE_AT_BYTES + PAGESERVE_HOLDS_BYTES + EDGETOKEN_EMAIL_BYTES,
    BLOCKS_PUBLIC_LAST = 3,
    BLOCKS_ELLIPSIS_BYTES = 3,
    BLOCKS_UTF8_CONT_MASK = 0xC0,
    BLOCKS_UTF8_CONT = 0x80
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
    char kept_bytes[BLOCKS_KEPT_BYTES];
} blocks_seat;

typedef struct blocks_desk {
    clubd_plan_facts facts;
    uint32_t seated;
    uint32_t reads;
    bool bound;
    face_day_scratch scratch;
    char title_bytes[BLOCKPAGE_TITLE_BYTES];
    blocks_seat seats[PAGESERVE_CONNECTIONS];
    _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char arena[PAGEBLOCKS_ARENA_BYTES];
} blocks_desk;

static blocks_desk blocks_place;

static const pageserve_asks *blocks_first(void) {
    return &clubd_app_page.asks;
}

static blocks_seat *blocks_seat_of(blocks_desk *desk) {
    return &desk->seats[desk->seated];
}

static void blocks_told(void *context, const root_page_facts *facts) {
    blocks_desk *desk = context;
    clubd_page_told(blocks_first()->context, facts);
    desk->facts = (clubd_plan_facts){.memory = facts->memory, .links = facts->links, .link_count = facts->link_count, .note = facts->note};
    desk->seated = 0;
    desk->bound = clubd_plan_bind(desk->arena, sizeof desk->arena);
    for (uint32_t place = 0; place < PAGESERVE_CONNECTIONS; place++) {
        desk->seats[place].turn = SEAT_FREE;
        desk->bound = pageblocks_open(&desk->seats[place].look, desk->arena, sizeof desk->arena) && desk->bound;
    }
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

static bool blocks_now(void *context, const pageblocks_ask *ask, pageblocks_moment *moment) {
    const blocks_desk *desk = context;
    const blocks_seat *seat = &desk->seats[desk->seated];
    *moment = (pageblocks_moment){.store = clubd_page_store(desk->facts.memory, seat->homes), .now_ms = blocks_clock(desk), .now_s = ask->now_utc};
    return clubd_page_rights(desk->facts.memory, seat->person, &moment->person);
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

static bool blocks_lead_match(const venue_calendar_entry *entry, int32_t today, int64_t now_utc, bool want_running) {
    int32_t night = words_shown_day(entry->core.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    if (entry->core.end_utc <= now_utc) return false;
    if (want_running) return entry->core.status == VENUE_CALENDAR_STATUS_PUBLISHED && night < today && entry->core.start_utc <= now_utc;
    return night == today && entry->core.status >= VENUE_CALENDAR_STATUS_PUBLISHED && entry->core.status <= BLOCKS_PUBLIC_LAST;
}

static const venue_calendar_entry *blocks_lead_pick(const venue_calendar_entry *const *events, size_t count, int32_t today, int64_t now_utc) {
    for (size_t index = 0; index < count; index++) {
        if (blocks_lead_match(events[index], today, now_utc, true)) return events[index];
    }
    for (size_t index = 0; index < count; index++) {
        if (blocks_lead_match(events[index], today, now_utc, false)) return events[index];
    }
    for (size_t index = 0; index < count; index++) {
        int32_t night = words_shown_day(events[index]->core.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
        if (night == today && events[index]->core.end_utc > now_utc) return events[index];
    }
    return NULL;
}

static size_t blocks_word_cut(const char *bytes, size_t len, size_t limit) {
    size_t cut = len < limit - BLOCKS_ELLIPSIS_BYTES ? len : limit - BLOCKS_ELLIPSIS_BYTES;
    for (size_t back = cut; back > 0; back--) {
        if ((unsigned char)bytes[back] == ' ') return back;
    }
    while (cut > 0 && (((unsigned char)bytes[cut]) & BLOCKS_UTF8_CONT_MASK) == BLOCKS_UTF8_CONT) cut--;
    return cut;
}

static bool blocks_put_clean_byte(char out[BLOCKPAGE_TITLE_BYTES], size_t *used, bool *space, unsigned char byte) {
    if (byte <= ' ' || byte == 0x7F) {
        *space = *used > 0;
        return true;
    }
    if (*used + (*space ? 2u : 1u) > BLOCKPAGE_TITLE_BYTES) return false;
    if (*space) {
        out[*used] = ' ';
        *used += 1;
    }
    out[*used] = (char)byte;
    *used += 1;
    *space = false;
    return true;
}

static bool blocks_copy_clean(char out[BLOCKPAGE_TITLE_BYTES], core_str_t name, size_t *used_out) {
    size_t used = 0;
    bool space = false;
    for (size_t index = 0; index < name.len; index++) {
        if (!blocks_put_clean_byte(out, &used, &space, (unsigned char)name.ptr[index])) {
            *used_out = used;
            return true;
        }
    }
    *used_out = used;
    return false;
}

static core_str_t blocks_clean_title(char out[BLOCKPAGE_TITLE_BYTES], core_str_t name) {
    size_t used = 0;
    if (blocks_copy_clean(out, name, &used)) {
        used = blocks_word_cut(out, used, BLOCKPAGE_TITLE_BYTES);
        memcpy(out + used, "\xE2\x80\xA6", BLOCKS_ELLIPSIS_BYTES);
        used += BLOCKS_ELLIPSIS_BYTES;
    }
    return (core_str_t){out, used};
}

static core_str_t blocks_tonight_title(blocks_desk *desk, const pageblocks_ask *ask) {
    const venue_calendar_calendar *calendar = blocks_state(desk, "venue.calendar", sizeof(venue_calendar_calendar));
    venue_calendar_span everything = {.from_utc = INT64_MIN, .to_utc = INT64_MAX};
    int32_t today = words_shown_day(ask->now_utc, VENUE_CALENDAR_UTC_OFFSET_S);
    const venue_calendar_entry *lead = NULL;
    calendar_view_title raw;
    if (calendar == NULL || !clubd_plan_shows_tonight(ask->address)) return (core_str_t){0};
    size_t count = venue_calendar_events_between(calendar, &everything, desk->scratch.calendar.events, CALENDAR_VIEW_EVENTS_CAP);
    lead = blocks_lead_pick(desk->scratch.calendar.events, count, today, ask->now_utc);
    if (lead == NULL) return (core_str_t){0};
    raw = calendar_view_name(lead);
    return blocks_clean_title(desk->title_bytes, (core_str_t){raw.bytes, raw.len});
}

static pageblocks_found blocks_plan(void *context, const pageaddress *address, const pageblocks_ask *ask, pageblocks_plan *plan) {
    blocks_desk *desk = context;
    desk->facts.works_tonight = blocks_works_tonight(desk, ask);
    desk->facts.lead_title = blocks_tonight_title(desk, ask);
    return clubd_plan_page(&desk->facts, address, ask, plan);
}

static bool blocks_leads(void *context, const pageblocks_ask *ask, const pageaddress_row *page) {
    return context != NULL && clubd_plan_leads(ask->asking->person, page);
}

static void blocks_timed(blocks_desk *desk, const char *read, uint64_t since) {
    blocks_seat *seat = blocks_seat_of(desk);
    uint64_t micros = (blocks_clock(desk) - since) * BLOCKS_MICROS;
    desk->reads++;
    if (seat->slowest.name.len > 0 && micros <= seat->slowest.micros) return;
    seat->slowest.name = core_str_from_cstr(read);
    seat->slowest.micros = micros < UINT32_MAX ? micros & UINT32_MAX : UINT32_MAX;
}

static pageblocks_state blocks_read(void *context, const pageblocks_ask *ask, const pageblocks_source *source, pageblocks_answer *answer) {
    blocks_desk *desk = context;
    face_day_from from = {.context = desk, .state = blocks_state, .scratch = &desk->scratch};
    face_day_ask day = {.look = source->look, .arguments = source->arguments, .after = source->after, .now_utc = ask->now_utc,
                        .person = ask->asking->person->person, .rows = source->rows, .tonight_drawn = clubd_plan_shows_tonight(ask->address),
                        .owner = (ask->asking->person->flags & MAY_IS_OWNER) != 0};
    face_day_answer read = {.place = answer->place, .capacity = answer->capacity};
    uint64_t since = blocks_clock(desk);
    bool whole = source->only.len == 0 && face_collect_day(&from, &day, &read);
    blocks_timed(desk, source->look->read, since);
    answer->bytes = read.bytes;
    answer->before = read.before;
    answer->gone = read.gone;
    return whole ? PAGEBLOCKS_READ : PAGEBLOCKS_FAILED;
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
                                  .leads = blocks_leads};
    blocks_seat *seat = blocks_seat_of(desk);
    may_person person;
    may_asking asking = {.person = &person, .now_s = ask->now_utc, .caller = CALL_CALLER_PERSON, .door = MAY_DOOR_PAGE};
    pageblocks_ask own = {.asking = &asking, .address = ask->address, .from = ask->from, .holds = ask->holds, .now_utc = ask->now_utc,
                          .wide = ask->wide < CLUBD_BLOCKS_WIDEST ? ask->wide : CLUBD_BLOCKS_WIDEST};
    if (!clubd_page_rights(desk->facts.memory, ask->person.number, &person)) return false;
    seat->person = ask->person.number;
    seat->homes = clubd_plan_homes_at(ask->address);
    seat->name = clubd_plan_name(ask->address);
    seat->turn = SEAT_BLOCKS;
    return pageblocks_begin(&seat->look, &own, &asks);
}

static bool blocks_begin(void *context, const pageserve_ask *ask) {
    blocks_desk *desk = context;
    blocks_seat *seat = blocks_seat_of(desk);
    blocks_drop(desk);
    seat->slowest = (pageserve_read){0};
    seat->name = core_str_from_cstr("other");
    if (ask->person.standing == PAGESERVE_KNOWN ? blocks_begin_own(desk, ask) : blocks_wait_for_first(seat, ask)) return true;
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

static pageserve_step blocks_step(void *context, core_buf_t *lines) {
    blocks_desk *desk = context;
    blocks_seat *seat = blocks_seat_of(desk);
    if (seat->turn == SEAT_BLOCKS) return blocks_step_own(seat, lines);
    if (seat->turn == SEAT_FIRST) return blocks_step_first(seat, lines);
    return seat->turn == SEAT_WAITS ? blocks_step_waiting(desk, seat) : PAGESERVE_FAILED;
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

static const pageserve_file blocks_files[] = {
    {.name = "club.js", .type = "text/javascript; charset=utf-8", .bytes = clubd_club_script, .len = CLUBD_CLUB_SCRIPT_BYTES},
    {.name = "club.css", .type = "text/css; charset=utf-8", .bytes = clubd_club_style_wide, .len = CLUBD_CLUB_WIDE_BYTES},
};

const root_club_page clubd_blocks_page = {
    .asks = {.context = &blocks_place, .person = blocks_person, .begin = blocks_begin, .step = blocks_step, .drop = blocks_drop,
             .page_name = blocks_name, .slowest_read = blocks_slowest, .turn_to = blocks_turn_to, .places = PAGESERVE_CONNECTIONS},
    .told = blocks_told,
    .owned = blocks_owned,
    .need_of = clubd_page_need_of,
    .shell = {.bytes = clubd_club_page, .len = CLUBD_CLUB_SHELL_BYTES},
    .files = blocks_files,
    .file_count = sizeof blocks_files / sizeof blocks_files[0],
    .files_mark = "000000000000",
    .base_offset_s = VENUE_CALENDAR_UTC_OFFSET_S,
    .viewers = true,
};
