#include "apps/club/clubd/press_ask/src/press_ask_internal.h"

#include <string.h>

#include "systems/front/system/front_press.h"

enum { PRESS_ASK_ACTION_SHIFT = 16 };

static const char PRESS_ASK_NOT_HERE[] = "This post is not here.";
static const char PRESS_ASK_UNABLE[] = "No question could be opened just now. Try again.";
static const char PRESS_ASK_FULL[] = "Too many questions are open right now. Wait a moment and try again.";

static press_ask_desk ask_desk;

uint32_t press_ask_action_of(uint16_t family, uint16_t action) {
    return ((uint32_t)family << PRESS_ASK_ACTION_SHIFT) | (uint32_t)action;
}

void press_ask_reset(void) {
    memset(&ask_desk, 0, sizeof ask_desk);
}

void press_ask_ports(const ports_clock_t *mono, const ports_random_t *random) {
    ask_desk.has_mono = mono != NULL && mono->ops != NULL && mono->ops->now_ms != NULL;
    ask_desk.has_random = random != NULL && random->ops != NULL && random->ops->fill != NULL;
    ask_desk.mono = ask_desk.has_mono ? *mono : (ports_clock_t){0};
    ask_desk.random = ask_desk.has_random ? *random : (ports_random_t){0};
}

static press_ask_tap_status press_ask_refuse(press_ask_tap_ask *ask, const char *words) {
    ask->ready->len = 0;
    ask->words = words;
    return PRESS_ASK_TAP_REFUSED;
}

static bool press_ask_build_question(const pageserve_press *press) {
    const press_ask_sheet *sheet = &ask_desk.sheet;
    ask_desk.pending = (screenasks_question){.person = press->person.number,
                                             .action = press_ask_action_of(FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_APPROVE),
                                             .part = 1, .parts = 1, .offers_yes = true};
    memcpy(ask_desk.pending.shown, sheet->question.shown, EDITORIAL_HASH_BYTES);
    return press_ask_make_args(sheet->question.post_id, sheet->question.shown, &ask_desk.pending);
}

static press_ask_tap_status press_ask_finish_open(press_ask_tap_ask *ask, const screenasks_number *number) {
    screenasks_opened opened;
    if (!press_ask_build_question(ask->press)) {
        memset(&ask_desk.pending, 0, sizeof ask_desk.pending);
        return press_ask_refuse(ask, PRESS_ASK_UNABLE);
    }
    opened = screenasks_open(&ask_desk.book, &ask_desk.pending, number, ask_desk.mono.ops->now_ms(ask_desk.mono.ctx));
    memset(&ask_desk.pending, 0, sizeof ask_desk.pending);
    if (opened == SCREENASKS_OPENED) return PRESS_ASK_TAP_OPENED;
    return press_ask_refuse(ask, opened == SCREENASKS_FULL ? PRESS_ASK_FULL : PRESS_ASK_UNABLE);
}

bool press_ask_open_one(press_ask_number *opened) {
    screenasks_number fresh = {0};
    *opened = (press_ask_number){0};
    if (!ask_desk.has_random) return false;
    if (ask_desk.random.ops->fill(ask_desk.random.ctx, fresh.bytes, sizeof fresh.bytes) != PORTS_RANDOM_OK) return false;
    if (memcmp(fresh.bytes, ask_desk.last.bytes, sizeof fresh.bytes) == 0) return false;
    ask_desk.last = fresh;
    opened->number = fresh;
    posting_view_question_hex(fresh.bytes, sizeof fresh.bytes, opened->hex);
    return true;
}

static press_ask_tap_status press_ask_put_question(press_ask_tap_ask *ask, const posting_view_facts *facts) {
    press_ask_number opened;
    press_ask_card card = {.facts = facts, .sheet = &ask_desk.sheet};
    if (!press_ask_open_one(&opened)) return press_ask_refuse(ask, PRESS_ASK_UNABLE);
    card.number = (core_str_t){.ptr = opened.hex, .len = sizeof opened.hex};
    const char *words = press_ask_write_ask(ask->ready, &card);
    if (words != NULL) return press_ask_refuse(ask, words);
    return press_ask_finish_open(ask, &opened.number);
}

press_ask_tap_status press_ask_tap(press_ask_tap_ask *ask) {
    posting_view_facts facts;
    const char *words;
    if (ask == NULL || ask->press == NULL || ask->ready == NULL) return PRESS_ASK_TAP_REFUSED;
    if (!ask_desk.has_mono || !ask_desk.has_random) return press_ask_refuse(ask, PRESS_ASK_UNABLE);
    if (!press_ask_load_facts(ask->host, ask->press->now_utc, &facts) || !press_ask_visible(ask->host, ask->press->person.number)) {
        return press_ask_refuse(ask, PRESS_ASK_NOT_HERE);
    }
    ask_desk.sheet.room = &ask_desk.view_room;
    words = press_ask_read_sheet(&facts, ask->press, &ask_desk.sheet);
    if (words != NULL) return press_ask_refuse(ask, words);
    return press_ask_put_question(ask, &facts);
}

static screenasks_press press_ask_press_of(const pageserve_press *press) {
    screenasks_press item = {.person = press->person.number, .now = ask_desk.mono.ops->now_ms(ask_desk.mono.ctx)};
    memcpy(item.number.bytes, press->number, sizeof item.number.bytes);
    return item;
}

screenasks_answer press_ask_yes(const pageserve_press *press, press_ask_yes_out *out) {
    screenasks_press item;
    if (out == NULL) return SCREENASKS_GONE;
    out->held = (screenasks_question){0};
    if (press == NULL || !ask_desk.has_mono) return SCREENASKS_GONE;
    item = press_ask_press_of(press);
    return screenasks_yes(&ask_desk.book, &item, &out->held);
}

screenasks_answer press_ask_no(const pageserve_press *press) {
    screenasks_press item;
    screenasks_question held;
    if (press == NULL || !ask_desk.has_mono) return SCREENASKS_GONE;
    item = press_ask_press_of(press);
    return screenasks_no(&ask_desk.book, &item, &held);
}
