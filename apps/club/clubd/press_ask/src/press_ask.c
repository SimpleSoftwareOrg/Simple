#include "apps/club/clubd/press_ask/src/press_ask_internal.h"

#include <string.h>

#include "systems/front/system/front_press.h"

enum { PRESS_ASK_ACTION_SHIFT = 16 };

static const char PRESS_ASK_NOT_HERE[] = "This post is not here.";
static const char PRESS_ASK_UNABLE[] = "No question could be opened just now. Try again.";
static const char PRESS_ASK_FULL[] = "Too many questions are open right now. Wait a moment and try again.";

uint32_t press_ask_action_of(uint16_t family, uint16_t action) {
    return ((uint32_t)family << PRESS_ASK_ACTION_SHIFT) | (uint32_t)action;
}

void press_ask_desk_clear(press_ask_desk *desk) {
    memset(desk, 0, sizeof *desk);
}

void press_ask_desk_ports(press_ask_desk *desk, const ports_clock_t *mono, const ports_random_t *random) {
    desk->has_mono = mono != NULL && mono->ops != NULL && mono->ops->now_ms != NULL;
    desk->has_random = random != NULL && random->ops != NULL && random->ops->fill != NULL;
    desk->mono = desk->has_mono ? *mono : (ports_clock_t){0};
    desk->random = desk->has_random ? *random : (ports_random_t){0};
}

static press_ask_tap_status press_ask_refuse(press_ask_tap_ask *ask, const char *words) {
    ask->ready->len = 0;
    ask->words = words;
    return PRESS_ASK_TAP_REFUSED;
}

static bool press_ask_build_question(press_ask_desk *desk, const pageserve_press *press) {
    const press_ask_sheet *sheet = &desk->sheet;
    desk->pending = (screenasks_question){.person = press->person.number,
                                             .action = press_ask_action_of(FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_APPROVE),
                                             .part = 1, .parts = 1, .offers_yes = true};
    memcpy(desk->pending.shown, sheet->question.shown, EDITORIAL_HASH_BYTES);
    return press_ask_make_args(sheet->question.post_id, sheet->question.shown, &desk->pending);
}

static press_ask_tap_status press_ask_finish_open(press_ask_desk *desk, press_ask_tap_ask *ask, const screenasks_number *number) {
    screenasks_opened opened;
    if (!press_ask_build_question(desk, ask->press)) {
        memset(&desk->pending, 0, sizeof desk->pending);
        return press_ask_refuse(ask, PRESS_ASK_UNABLE);
    }
    opened = screenasks_open(&desk->book, &desk->pending, number, desk->mono.ops->now_ms(desk->mono.ctx));
    memset(&desk->pending, 0, sizeof desk->pending);
    if (opened == SCREENASKS_OPENED) return PRESS_ASK_TAP_OPENED;
    return press_ask_refuse(ask, opened == SCREENASKS_FULL ? PRESS_ASK_FULL : PRESS_ASK_UNABLE);
}

bool press_ask_desk_open_one(press_ask_desk *desk, press_ask_number *opened) {
    screenasks_number fresh = {0};
    *opened = (press_ask_number){0};
    if (!desk->has_random) return false;
    if (desk->random.ops->fill(desk->random.ctx, fresh.bytes, sizeof fresh.bytes) != PORTS_RANDOM_OK) return false;
    if (memcmp(fresh.bytes, desk->last.bytes, sizeof fresh.bytes) == 0) return false;
    desk->last = fresh;
    opened->number = fresh;
    posting_view_question_hex(fresh.bytes, sizeof fresh.bytes, opened->hex);
    return true;
}

static press_ask_tap_status press_ask_put_question(press_ask_desk *desk, press_ask_tap_ask *ask, const posting_view_facts *facts) {
    press_ask_number opened;
    press_ask_card card = {.facts = facts, .sheet = &desk->sheet};
    if (!press_ask_desk_open_one(desk, &opened)) return press_ask_refuse(ask, PRESS_ASK_UNABLE);
    card.number = (core_str_t){.ptr = opened.hex, .len = sizeof opened.hex};
    const char *words = press_ask_write_ask(ask->ready, &card);
    if (words != NULL) return press_ask_refuse(ask, words);
    return press_ask_finish_open(desk, ask, &opened.number);
}

press_ask_tap_status press_ask_desk_tap(press_ask_desk *desk, press_ask_tap_ask *ask) {
    posting_view_facts facts;
    const char *words;
    if (ask == NULL || ask->press == NULL || ask->ready == NULL) return PRESS_ASK_TAP_REFUSED;
    if (!desk->has_mono || !desk->has_random) return press_ask_refuse(ask, PRESS_ASK_UNABLE);
    if (!press_ask_load_facts(ask->ports, ask->press->now_utc, &facts) || !press_ask_visible(ask->ports, ask->press->person.number)) {
        return press_ask_refuse(ask, PRESS_ASK_NOT_HERE);
    }
    desk->sheet.room = &desk->view_room;
    words = press_ask_read_sheet(&facts, ask->press, &desk->sheet);
    if (words != NULL) return press_ask_refuse(ask, words);
    return press_ask_put_question(desk, ask, &facts);
}

static screenasks_press press_ask_press_of(const press_ask_desk *desk, const pageserve_press *press) {
    screenasks_press item = {.person = press->person.number, .now = desk->mono.ops->now_ms(desk->mono.ctx)};
    memcpy(item.number.bytes, press->number, sizeof item.number.bytes);
    return item;
}

screenasks_answer press_ask_desk_yes(press_ask_desk *desk, const pageserve_press *press, press_ask_yes_out *out) {
    screenasks_press item;
    if (out == NULL) return SCREENASKS_GONE;
    out->held = (screenasks_question){0};
    if (press == NULL || !desk->has_mono) return SCREENASKS_GONE;
    item = press_ask_press_of(desk, press);
    return screenasks_yes(&desk->book, &item, &out->held);
}

screenasks_answer press_ask_desk_no(press_ask_desk *desk, const pageserve_press *press) {
    screenasks_press item;
    screenasks_question held;
    if (press == NULL || !desk->has_mono) return SCREENASKS_GONE;
    item = press_ask_press_of(desk, press);
    return screenasks_no(&desk->book, &item, &held);
}
