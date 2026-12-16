#include "systems/front/notify/catalog/tests/full_list_kit.h"

#include <string.h>

enum {
    MICROS = 1000000,
    PLAY_HOURS = 5,
    PLAY_S = PLAY_HOURS * NOTIFY_FULL_WAIT_S,
    TICKS_MAX = 64,
    LATE_S = 300,
    TITLE_BYTES = 8,
    BOOK_MAX = 65536,
    ANSWER_OPENED = 0
};

typedef struct play {
    const full_list_raiser *raiser;
    int64_t now_s;
    int64_t last_s;
    int64_t shortest_s;
    uint32_t missed;
    uint32_t raises;
    uint32_t ticks;
    bool sound;
} play;

static evtest_rc answer_opened(const play *now, const notify_raise *raise) {
    _Alignas(8) unsigned char packed[sizeof(notify_opened) + TITLE_BYTES];
    notify_opened opened = {.kind = raise->kind, .title_bytes = TITLE_BYTES, .night = raise->night, .amount_cents = raise->amount_cents};
    memcpy(opened.subject, raise->subject, NOTIFY_SUBJECT_BYTES);
    memcpy(packed, &opened, sizeof opened);
    memcpy(packed + sizeof opened, "Opened!!", TITLE_BYTES);
    return now->raiser->step(now->raiser->opened_kind, packed, sizeof packed, now->now_s * MICROS);
}

static evtest_rc answer(const play *now, const notify_raise *raise, uint8_t reason) {
    notify_rejected rejected = {.notification = 0, .kind = raise->kind, .reason = reason};
    if (reason == ANSWER_OPENED) return answer_opened(now, raise);
    memcpy(rejected.subject, raise->subject, NOTIFY_SUBJECT_BYTES);
    return now->raiser->step(now->raiser->rejected_kind, &rejected, sizeof rejected, now->now_s * MICROS);
}

static play begin(const full_list_raiser *raiser) {
    return (play){.raiser = raiser, .now_s = raiser->from_s(), .shortest_s = PLAY_S, .sound = raiser->open()};
}

static bool tick(play *now, notify_raise *raise) {
    clock_tick event = {.missed = now->missed, .reserved = 0};
    const unsigned char *payload;
    now->ticks++;
    now->sound = now->sound && now->raiser->step(now->raiser->tick_kind, &event, sizeof event, now->now_s * MICROS) == EVTEST_OK;
    payload = now->raiser->raised();
    if (!now->sound || payload == NULL) return false;
    memcpy(raise, payload, sizeof *raise);
    if (now->raises > 0 && now->now_s - now->last_s < now->shortest_s) now->shortest_s = now->now_s - now->last_s;
    now->last_s = now->now_s;
    now->raises++;
    return true;
}

static void pass(play *now, uint32_t seconds) {
    now->sound = now->sound && seconds > 0;
    now->now_s += seconds;
    now->missed = seconds > 0 ? seconds - 1u : 0u;
}

static void play_until(play *now, int64_t end_s, uint8_t reason) {
    while (now->sound && now->now_s < end_s) {
        notify_raise raise;
        if (tick(now, &raise)) now->sound = answer(now, &raise, reason) == EVTEST_OK;
        now->sound = now->sound && now->ticks < TICKS_MAX;
        pass(now, now->raiser->wake_s());
    }
}

uint32_t full_list_at_most_hourly(const full_list_raiser *raiser) {
    play now = begin(raiser);
    int64_t end_s = now.now_s + PLAY_S;
    play_until(&now, end_s, NOTIFY_REJECT_LIST_FULL);
    if (!now.sound) return 1;
    if (now.raises != PLAY_HOURS) return 2;
    return now.shortest_s == NOTIFY_FULL_WAIT_S ? 0 : 3;
}

uint32_t full_list_raised_once_with_room(const full_list_raiser *raiser) {
    play now = begin(raiser);
    int64_t full_until_s = now.now_s + NOTIFY_FULL_WAIT_S + 1;
    int64_t end_s = now.now_s + PLAY_S;
    play_until(&now, full_until_s, NOTIFY_REJECT_LIST_FULL);
    if (now.raises != 2) return 1;
    play_until(&now, end_s, ANSWER_OPENED);
    if (!now.sound) return 2;
    if (now.raises != 3) return 3;
    return now.last_s - full_until_s < NOTIFY_FULL_WAIT_S ? 0 : 4;
}

static bool tried_again_at_once(const full_list_raiser *raiser, uint8_t reason) {
    play now = begin(raiser);
    notify_raise raise;
    if (!tick(&now, &raise) || answer(&now, &raise, reason) != EVTEST_OK) return false;
    if (raiser->until_s() != 0 || raiser->wake_s() != 1) return false;
    pass(&now, 1);
    return tick(&now, &raise);
}

uint32_t full_list_other_reasons_wait_not(const full_list_raiser *raiser) {
    for (uint8_t reason = NOTIFY_REJECT_BAD_FIELD; reason < NOTIFY_REJECT_LIST_FULL; reason++) {
        if (!tried_again_at_once(raiser, reason)) return reason;
    }
    return 0;
}

static bool waiting(play *now) {
    notify_raise raise;
    int64_t end_s = now->now_s + NOTIFY_FULL_WAIT_S;
    if (!tick(now, &raise) || answer(now, &raise, NOTIFY_REJECT_LIST_FULL) != EVTEST_OK) return false;
    return now->raiser->until_s() == end_s;
}

static bool started_again(const play *now) {
    uint32_t end_s = now->raiser->until_s();
    if (evtest_kit_refold(now->raiser->kit()) != EVTEST_OK) return false;
    if (now->raiser->start(now->now_s * MICROS) != EVTEST_OK) return false;
    return now->raiser->until_s() == end_s && now->raiser->wake_s() == LATE_S;
}

uint32_t full_list_wait_survives_a_start(const full_list_raiser *raiser) {
    play now = begin(raiser);
    notify_raise raise;
    if (!waiting(&now)) return 1;
    pass(&now, NOTIFY_FULL_WAIT_S - LATE_S);
    if (!started_again(&now)) return 2;
    if (tick(&now, &raise) || !now.sound) return 3;
    pass(&now, LATE_S - 1);
    if (tick(&now, &raise) || !now.sound) return 4;
    pass(&now, 1);
    return tick(&now, &raise) ? 0 : 5;
}

uint32_t full_list_clock_set_back_ends_the_wait(const full_list_raiser *raiser) {
    play now = begin(raiser);
    notify_raise raise;
    if (!waiting(&now)) return 1;
    now.now_s -= LATE_S;
    return tick(&now, &raise) ? 0 : 2;
}

static bool book_after(const full_list_raiser *raiser, uint8_t reason, unsigned char *copy) {
    static const uint32_t none = 0;
    play now = begin(raiser);
    notify_raise raise;
    if (raiser->book_bytes > BOOK_MAX || !tick(&now, &raise) || answer(&now, &raise, reason) != EVTEST_OK) return false;
    memcpy(copy, raiser->book(), raiser->book_bytes);
    memcpy(copy + raiser->wake_offset, &none, sizeof none);
    memcpy(copy + raiser->until_offset, &none, sizeof none);
    return true;
}

uint32_t full_list_changes_only_the_wait(const full_list_raiser *raiser) {
    static unsigned char full[BOOK_MAX];
    static unsigned char other[BOOK_MAX];
    if (!book_after(raiser, NOTIFY_REJECT_LIST_FULL, full) || raiser->until_s() == 0) return 1;
    if (!book_after(raiser, NOTIFY_REJECT_BAD_FIELD, other) || raiser->until_s() != 0) return 2;
    return memcmp(full, other, raiser->book_bytes) == 0 ? 0 : 3;
}

uint32_t full_list_stray_reply_starts_no_wait(const full_list_raiser *raiser) {
    play now = begin(raiser);
    notify_raise raise;
    if (!tick(&now, &raise)) return 1;
    if (answer(&now, &raise, NOTIFY_REJECT_BAD_FIELD) != EVTEST_OK) return 2;
    if (answer(&now, &raise, NOTIFY_REJECT_LIST_FULL) != EVTEST_OK) return 3;
    return raiser->until_s() == 0 ? 0 : 4;
}
