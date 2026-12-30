#include "apps/club/face/keycard/src/keycard_internal.h"

enum { KEYCARD_TEST = 0, KEYCARD_CHANNEL = 1, KEYCARD_MINUTE_S = 60, KEYCARD_HOUR_S = 3600, KEYCARD_STORES = 5, KEYCARD_HELDS = 5 };

static const uint32_t keycard_order[KEYCARD_KEYS] = {1, 2, 0};
static const char *const keycard_stores[KEYCARD_STORES] = {"", "open", "locked", "away", "unclear"};
static const char *const keycard_states[KEYCARD_HELDS] = {"unseen", "there", "missing", "unusable", "refused"};

bool keycard_wants(keycard_held held) {
    return held == KEYCARD_HELD_MISSING || held == KEYCARD_HELD_UNUSABLE;
}

static bool keycard_asked(const keycard_ask *ask, uint32_t key) {
    return ask->state == KEYCARD_OPEN && (ask->show != KEYCARD_SHOW_NOW || ask->used[key]);
}

keycard_count keycard_count_of(const keycard_ask *ask) {
    keycard_count count = {0};
    for (uint32_t place = 0; place < KEYCARD_KEYS; place++) {
        uint32_t key = keycard_order[place];
        if (!keycard_asked(ask, key)) continue;
        count.there += ask->held[key] == KEYCARD_HELD_THERE ? 1u : 0u;
        count.refused += ask->held[key] == KEYCARD_HELD_REFUSED ? 1u : 0u;
        count.unseen += ask->held[key] == KEYCARD_HELD_NOT_KNOWN ? 1u : 0u;
        if (!keycard_wants(ask->held[key])) continue;
        if (count.wanting == 0) count.first = key;
        count.wanting++;
        count.unusable += ask->held[key] == KEYCARD_HELD_UNUSABLE ? 1u : 0u;
    }
    return count;
}

static bool keycard_any_used(const keycard_ask *ask) {
    for (uint32_t key = 0; key < KEYCARD_KEYS; key++) {
        if (ask->used[key]) return true;
    }
    return false;
}

static bool keycard_shown(const keycard_ask *ask, keycard_count count) {
    if (ask->state < KEYCARD_OPEN || ask->state > KEYCARD_REFUSES) return false;
    bool fine = ask->state == KEYCARD_OPEN && count.wanting == 0 && count.refused == 0;
    if (ask->show != KEYCARD_SHOW_NOW) return fine == (ask->show == KEYCARD_SHOW_FINE);
    return ask->state == KEYCARD_OPEN ? !fine : keycard_any_used(ask);
}

bool keycard_shows(const keycard_ask *ask, keycard_show show) {
    keycard_ask asked = *ask;
    asked.show = show;
    return keycard_shown(&asked, keycard_count_of(&asked));
}

bool keycard_adds(const keycard_ask *ask, uint32_t key) {
    return ask->linked && ask->state == KEYCARD_OPEN && key < KEYCARD_KEYS && keycard_wants(ask->held[key]);
}

uint32_t keycard_go(const keycard_ask *ask) {
    keycard_count count = keycard_count_of(ask);
    if (!ask->linked || !keycard_shown(ask, count)) return KEYCARD_GO_NOWHERE;
    if (ask->state == KEYCARD_LOCKED) return KEYCARD_GO_UNLOCK;
    if (ask->state != KEYCARD_OPEN) return KEYCARD_GO_NOWHERE;
    if (ask->show == KEYCARD_SHOW_FINE) return KEYCARD_GO_KEYS;
    return ask->show == KEYCARD_SHOW_NOW && count.wanting > 0 ? KEYCARD_GO_KEY + count.first : KEYCARD_GO_NOWHERE;
}

static void keycard_word(rows *builder, uint8_t key, const char *word) {
    rows_text_data(builder, key, core_str_from_cstr(word));
}

static void keycard_put_counts(rows *builder, keycard_count count) {
    rows_unsigned(builder, KEYCARD_KEY_WANTING, count.wanting);
    rows_unsigned(builder, KEYCARD_KEY_MISSING, count.wanting - count.unusable);
    rows_unsigned(builder, KEYCARD_KEY_UNUSABLE, count.unusable);
    rows_unsigned(builder, KEYCARD_KEY_REFUSED, count.refused);
    rows_unsigned(builder, KEYCARD_KEY_THERE, count.there);
    rows_unsigned(builder, KEYCARD_KEY_UNSEEN, count.unseen);
}

static const char *keycard_waits(bool test, bool channel) {
    if (test && channel) return "both";
    if (channel) return "channel";
    return test ? "test" : "none";
}

static const char *keycard_off(uint8_t first, uint8_t second) {
    if (first != second) return "some";
    if (first == KEYCARD_OFF_ALL) return "all";
    return first == KEYCARD_OFF_NONE ? "none" : "some";
}

static void keycard_put_late(rows *builder, uint32_t limit_s) {
    const bool hours = limit_s % KEYCARD_HOUR_S == 0;
    rows_unsigned(builder, KEYCARD_KEY_LATE, limit_s / (hours ? KEYCARD_HOUR_S : KEYCARD_MINUTE_S));
    keycard_word(builder, KEYCARD_KEY_LATE_UNIT, hours ? "hours" : "minutes");
}

static void keycard_put_waiting(rows *builder, const keycard_ask *ask, bool test, bool channel) {
    const uint8_t first = ask->off[channel ? KEYCARD_CHANNEL : KEYCARD_TEST];
    const uint8_t second = ask->off[test ? KEYCARD_TEST : KEYCARD_CHANNEL];
    keycard_word(builder, KEYCARD_KEY_WAITING, "posts");
    keycard_word(builder, KEYCARD_KEY_OFF, keycard_off(first, second));
    if (first != KEYCARD_OFF_ALL || second != KEYCARD_OFF_ALL) keycard_put_late(builder, ask->late_limit_s);
}

static void keycard_put_posts(rows *builder, const keycard_ask *ask, bool wanting) {
    const bool test = keycard_asked(ask, KEYCARD_TEST) && keycard_wants(ask->held[KEYCARD_TEST]);
    const bool channel = keycard_asked(ask, KEYCARD_CHANNEL) && keycard_wants(ask->held[KEYCARD_CHANNEL]);
    keycard_word(builder, KEYCARD_KEY_POSTS_WAIT, keycard_waits(test, channel));
    if (test || channel) keycard_put_waiting(builder, ask, test, channel);
    else keycard_word(builder, KEYCARD_KEY_WAITING, wanting ? "staff" : "any");
}

static void keycard_put_keys(rows *builder, const keycard_ask *ask, keycard_count count) {
    keycard_put_counts(builder, count);
    keycard_put_posts(builder, ask, count.wanting > 0);
    if (count.wanting > 0) keycard_word(builder, KEYCARD_KEY_FIRST, keycard_states[ask->held[count.first] % KEYCARD_HELDS]);
    for (uint32_t key = 0; key < KEYCARD_KEYS; key++) {
        if (keycard_asked(ask, key)) keycard_word(builder, (KEYCARD_KEY_STATE + key) & UINT8_MAX, keycard_states[ask->held[key] % KEYCARD_HELDS]);
    }
}

void keycard_fill(rows *builder, const keycard_ask *ask) {
    if (builder == NULL || ask == NULL) return;
    keycard_count count = keycard_count_of(ask);
    if (!keycard_shown(ask, count)) return;
    rows_begin(builder, KEYCARD_SHAPE_CARD);
    keycard_word(builder, KEYCARD_KEY_ID, "keys");
    keycard_word(builder, KEYCARD_KEY_STORE, keycard_stores[ask->state]);
    rows_unsigned(builder, KEYCARD_KEY_LINKED, ask->linked ? 1u : 0u);
    if (ask->state == KEYCARD_OPEN) keycard_put_keys(builder, ask, count);
    else keycard_word(builder, KEYCARD_KEY_WAITING, "any");
}
