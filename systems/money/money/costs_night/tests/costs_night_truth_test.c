#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/money/costs_night/tests/costs_night_kit.h"

enum { STORIES = 1500, EVENTS = 6, SAIDS = 24, FIRST = KIT_DAY - 5, DAYS = 11, LINES = 6 };

typedef struct truth_event {
    int32_t day;
    int32_t frozen;
    bool known;
    bool cancelled;
    bool is_frozen;
} truth_event;

typedef struct truth_said {
    kit_said said;
    bool billed;
} truth_said;

typedef struct expected {
    int64_t cents;
    uint32_t places;
    bool gone;
    bool out;
} expected;

static truth_event event[EVENTS + 1];
static truth_said told[SAIDS];
static uint32_t n_told;
static uint64_t seed;

static uint32_t draw(uint32_t below) {
    seed ^= seed << 13;
    seed ^= seed >> 7;
    seed ^= seed << 17;
    return ((seed >> 11) % below) & UINT32_MAX;
}

static int32_t draw_day(void) {
    uint32_t offset = draw(5);
    return KIT_DAY - 2 + (offset & INT32_MAX);
}

static void freeze(uint8_t number) {
    uint8_t identity[MONEY_COSTS_ID_BYTES];
    truth_event *mine = &event[number];
    kit_id(identity, number);
    for (uint32_t index = 0; index < kit_venue.roster.n_events; index++) {
        money_venue_held *held = &kit_venue.roster.event[index];
        if (memcmp(held->identity, identity, sizeof identity) != 0) continue;
        held->state = MONEY_VENUE_ENTRY_FROZEN;
        held->start_utc = eutime_night_start_utc(mine->day, MONEY_VENUE_UTC_OFFSET_S);
        held->start_utc += draw(86399);
        held->end_utc = held->start_utc + 3600;
        mine->is_frozen = true;
        mine->frozen = mine->day;
    }
}

static void leave(uint8_t number) {
    event[number].known = false;
    kit_drop(number);
    if (draw(2) == 0) memset(&kit_venue.calendar.events[number - 1], 0, sizeof kit_venue.calendar.events[0]);
}

static void make_event(uint8_t number) {
    truth_event *mine = &event[number];
    uint8_t series = draw(3) & UINT8_MAX;
    *mine = (truth_event){.day = draw_day(), .known = true};
    kit_event(number, mine->day, series);
    if (draw(2) == 0) {
        uint8_t position = (1 + draw(3)) & UINT8_MAX;
        kit_shift(number, position, draw(4), 100);
    }
    if (draw(3) == 0) freeze(number);
    if (draw(3) == 0) {
        mine->day = draw_day();
        kit_move(number, mine->day);
    }
    if (draw(4) == 0) {
        mine->cancelled = true;
        kit_cancel(number);
    }
    if (draw(4) == 0) leave(number);
}

static bool same_place(const kit_said *left, const kit_said *right) {
    if (left->line != right->line || left->part != right->part || left->event != right->event) return false;
    return left->event != 0 || left->day == right->day;
}

static void draw_said(truth_said *next) {
    next->billed = draw(3) == 0;
    next->said.line = 1 + draw(LINES);
    next->said.day = draw_day();
    next->said.part = (draw(3) == 0 ? 250 + draw(6) : draw(3)) & UINT8_MAX;
    next->said.state = draw(3) == 0 && !next->billed ? MONEY_COSTS_ENTRY_ESTIMATED : MONEY_COSTS_ENTRY_REAL;
    next->said.cents = draw(9000);
    next->said.cents -= 1000;
    next->said.event = 0;
    if (kit_book.line[next->said.line - 1].how == MONEY_COSTS_PER_PERSON_EVENT) next->said.event = (1 + draw(EVENTS)) & UINT8_MAX;
}

static void make_said(void) {
    truth_said next;
    draw_said(&next);
    for (uint32_t index = 0; index < n_told; index++)
        if (same_place(&told[index].said, &next.said)) return;
    told[n_told] = next;
    n_told++;
    if (next.billed) (void)kit_bill(next.said);
    else (void)kit_entry(next.said);
}

static int32_t newest_day(const kit_said *one) {
    int32_t day = one->day;
    for (uint32_t index = 0; index < n_told; index++)
        if (told[index].said.line == one->line && told[index].said.event == one->event) day = told[index].said.day;
    return day;
}

static int32_t night_of(const kit_said *one) {
    const truth_event *mine = &event[one->event];
    if (one->event == 0) return one->day;
    if (mine->known) return mine->day;
    return mine->is_frozen ? mine->frozen : newest_day(one);
}

static bool live_on(int32_t day) {
    for (uint32_t number = 1; number <= EVENTS; number++) {
        const truth_event *mine = &event[number];
        if (mine->known && mine->day == day && !mine->cancelled) return true;
        if (!mine->known && mine->is_frozen && mine->frozen == day) return true;
    }
    return false;
}

static bool gone_of(const kit_said *one) {
    const truth_event *mine = &event[one->event];
    if (one->event == 0) return !live_on(one->day);
    return mine->known ? mine->cancelled : !mine->is_frozen;
}

static expected expect(uint32_t line, int32_t day) {
    expected all = {.cents = 0};
    for (uint32_t index = 0; index < n_told; index++) {
        const kit_said *one = &told[index].said;
        bool gone;
        if (one->line != line || night_of(one) != day) continue;
        if (kit_book.line[line - 1].how == MONEY_COSTS_PER_MONTH) continue;
        gone = gone_of(one);
        all.places++;
        if (gone) all.gone = true;
        if (gone && one->state == MONEY_COSTS_ENTRY_ESTIMATED) all.out = true;
        else all.cents += one->cents;
    }
    return all;
}

static bool row_is_true(int32_t day, uint32_t line, const costs_night_row *row) {
    expected all = expect(line, day);
    if (row->places != all.places || row->cents != all.cents) return false;
    if (all.places == 0) return true;
    if (!row->known || ((row->flags & COSTS_FLAG_GONE) != 0) != all.gone) return false;
    return ((row->flags & COSTS_NIGHT_FLAG_LEFT_OUT) != 0) == all.out;
}

static uint32_t one_story(uint32_t story) {
    uint32_t wrong = 0;
    costs_night_kit_reset();
    n_told = 0;
    seed = 0x9E3779B97F4A7C15u * (story + 1);
    for (uint32_t line = 0; line < LINES; line++) {
        uint8_t how = (line == 0 ? 2 : 1 + draw(6)) & UINT8_MAX;
        (void)costs_night_kit_line(how, (1 + draw(4)) & UINT8_MAX);
    }
    for (uint8_t number = 1; number <= EVENTS; number++) make_event(number);
    for (uint32_t index = 0; index < SAIDS; index++) make_said();
    for (int32_t day = FIRST; day < FIRST + DAYS; day++) {
        const costs_night *night = kit_reckon(day);
        for (uint32_t line = 1; line <= LINES; line++)
            if (!row_is_true(day, line, costs_night_kit_row(night, line))) wrong++;
    }
    return wrong;
}

static void t_each_said_cost_stands_on_one_night(ctest_t *test) {
    uint32_t wrong = 0;
    for (uint32_t story = 0; story < STORIES; story++) wrong += one_story(story);
    CHECK_EQ_U64(test, wrong, 0);
}

CTEST_SUITE("costs_night_truth", {"each_said_cost_stands_on_one_night", t_each_said_cost_stands_on_one_night})
