#include "apps/club/clubd/press_ask/src/press_ask_internal.h"

#include <limits.h>
#include <string.h>

#include "systems/front/system/front_press.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/posting_fields/posting_fields.h"
#include "systems/posting/editorial/posts_book/posts_book.h"

enum { PRESS_ASK_MICROS = 1000000, PRESS_ASK_ACTION_SHIFT = 16 };

static const char PRESS_ASK_NOT_HERE[] = "This post is not here.";
static const char PRESS_ASK_NOT_WAITING[] = "This post is not waiting for a yes.";
static const char PRESS_ASK_OLDER[] = "This page was drawn from an older text. Load it again.";
static const char PRESS_ASK_TOO_LONG[] = "This post is longer than the page shows whole.";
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

static bool press_ask_check_hash(const posting_ask_outlook *after, core_str_t seen,
                                 uint8_t shown[EDITORIAL_HASH_BYTES], const char **words) {
    uint8_t seen_hash[EDITORIAL_HASH_BYTES];
    if (after->post.will.kind == APPROVAL_WORDS_NOT_ASKED || after->post.will.kind == APPROVAL_WORDS_CANNOT) {
        *words = PRESS_ASK_NOT_WAITING;
        return false;
    }
    if (!approval_words_sheet_hash(&after->post, &ask_desk.judge_room.gate.approval, shown)) {
        *words = PRESS_ASK_NOT_WAITING;
        return false;
    }
    if (!posting_fields_parse_hex(seen, seen_hash, sizeof seen_hash) || !press_ask_same_bytes(seen_hash, shown, EDITORIAL_HASH_BYTES)) {
        *words = PRESS_ASK_OLDER;
        return false;
    }
    return true;
}

static bool press_ask_build_question(const pageserve_press *press, const posts_entry *entry,
                                     const uint8_t shown[EDITORIAL_HASH_BYTES]) {
    ask_desk.pending = (screenasks_question){.person = press->person.number,
                                             .action = press_ask_action_of(FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_APPROVE),
                                             .part = 1, .parts = 1, .offers_yes = true};
    memcpy(ask_desk.pending.shown, shown, EDITORIAL_HASH_BYTES);
    return press_ask_make_args(entry->post_id, shown, &ask_desk.pending);
}

static press_ask_tap_status press_ask_finish_open(press_ask_tap_ask *ask, const posts_entry *entry,
                                                  const uint8_t shown[EDITORIAL_HASH_BYTES], const screenasks_number *number) {
    screenasks_opened opened;
    if (!press_ask_build_question(ask->press, entry, shown)) {
        memset(&ask_desk.pending, 0, sizeof ask_desk.pending);
        return press_ask_refuse(ask, PRESS_ASK_UNABLE);
    }
    opened = screenasks_open(&ask_desk.book, &ask_desk.pending, number, ask_desk.mono.ops->now_ms(ask_desk.mono.ctx));
    memset(&ask_desk.pending, 0, sizeof ask_desk.pending);
    if (opened == SCREENASKS_OPENED) return PRESS_ASK_TAP_OPENED;
    return press_ask_refuse(ask, opened == SCREENASKS_FULL ? PRESS_ASK_FULL : PRESS_ASK_UNABLE);
}

static press_ask_tap_status press_ask_open_one(press_ask_tap_ask *ask, const posting_ask_facts *facts,
                                               const posts_entry *entry, const uint8_t shown[EDITORIAL_HASH_BYTES]) {
    screenasks_number number = {0};
    press_ask_card card = {0};
    if (ask_desk.random.ops->fill(ask_desk.random.ctx, number.bytes, sizeof number.bytes) != PORTS_RANDOM_OK) {
        return press_ask_refuse(ask, PRESS_ASK_UNABLE);
    }
    posting_fields_format_hex(number.bytes, sizeof number.bytes, ask_desk.rooms.number_hex);
    card.number = (core_str_t){.ptr = ask_desk.rooms.number_hex, .len = sizeof ask_desk.rooms.number_hex};
    press_ask_fill_card(facts, entry, &ask_desk.rooms, &card);
    if (!press_ask_write_ask(ask->ready, &card)) return press_ask_refuse(ask, PRESS_ASK_TOO_LONG);
    return press_ask_finish_open(ask, entry, shown, &number);
}

static bool press_ask_now_us(int64_t now_utc, int64_t *now_us) {
    if (now_utc < INT64_MIN / PRESS_ASK_MICROS || now_utc > INT64_MAX / PRESS_ASK_MICROS) return false;
    *now_us = now_utc * PRESS_ASK_MICROS;
    return true;
}

static const posts_entry *press_ask_find_post(evhost *host, const pageserve_press *press, posting_ask_facts *facts) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    if (!press_ask_load_facts(host, facts) || !press_ask_visible(host, facts, press->person.number)) return NULL;
    if (!posting_fields_parse_hex(press->thing, post_id, sizeof post_id)) return NULL;
    return posts_find(facts->posts, post_id);
}

static press_ask_tap_status press_ask_check_post(press_ask_tap_ask *ask, const posting_ask_facts *facts,
                                                 const posts_entry *entry, uint8_t shown[EDITORIAL_HASH_BYTES]) {
    int64_t now_us = 0;
    const posting_ask_outlook *after;
    const char *words = PRESS_ASK_NOT_WAITING;
    if (!press_ask_now_us(ask->press->now_utc, &now_us)) return press_ask_refuse(ask, PRESS_ASK_NOT_WAITING);
    after = posting_ask_after_approve(facts, &ask_desk.judge_room, entry, now_us);
    if (!press_ask_check_hash(after, ask->press->seen, shown, &words)) return press_ask_refuse(ask, words);
    if (entry->text_bytes > POSTING_COLUMNS_TEXT_MAX_BYTES || posts_text_of(facts->posts, entry->post_id).len > POSTING_COLUMNS_TEXT_MAX_BYTES) {
        return press_ask_refuse(ask, PRESS_ASK_TOO_LONG);
    }
    return PRESS_ASK_TAP_OPENED;
}

press_ask_tap_status press_ask_tap(press_ask_tap_ask *ask) {
    posting_ask_facts facts;
    const posts_entry *entry;
    uint8_t shown[EDITORIAL_HASH_BYTES];
    if (ask == NULL || ask->press == NULL || ask->ready == NULL) return PRESS_ASK_TAP_REFUSED;
    if (!ask_desk.has_mono || !ask_desk.has_random) return press_ask_refuse(ask, PRESS_ASK_UNABLE);
    entry = press_ask_find_post(ask->host, ask->press, &facts);
    if (entry == NULL) return press_ask_refuse(ask, PRESS_ASK_NOT_HERE);
    if (press_ask_check_post(ask, &facts, entry, shown) != PRESS_ASK_TAP_OPENED) return PRESS_ASK_TAP_REFUSED;
    return press_ask_open_one(ask, &facts, entry, shown);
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
