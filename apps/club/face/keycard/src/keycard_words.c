#include "apps/club/face/keycard/src/keycard_internal.h"

enum { KEYCARD_STAFF = 2, KEYCARD_HOUR_S = 3600, KEYCARD_MINUTE_S = 60 };

const keycard_name keycard_names[KEYCARD_KEYS] = {
    {.row = "Telegram, test", .sentence = "the Telegram test channel"},
    {.row = "Telegram", .sentence = "Telegram"},
    {.row = "Telegram, staff group", .sentence = "the Telegram staff group"},
};

const uint32_t keycard_order[KEYCARD_KEYS] = {1, 2, 0};

bool keycard_wants(keycard_held held) {
    return held == KEYCARD_HELD_MISSING || held == KEYCARD_HELD_UNUSABLE;
}

keycard_count keycard_count_of(const keycard_ask *ask) {
    keycard_count count = {0};
    if (ask->state != KEYCARD_OPEN) return count;
    for (uint32_t place = 0; place < KEYCARD_KEYS; place++) {
        uint32_t key = keycard_order[place];
        if (ask->show == KEYCARD_SHOW_NOW && !ask->used[key]) continue;
        count.there += ask->held[key] == KEYCARD_HELD_THERE ? 1u : 0u;
        count.refused += ask->held[key] == KEYCARD_HELD_REFUSED ? 1u : 0u;
        if (!keycard_wants(ask->held[key])) continue;
        if (count.wanting == 0) count.first = key;
        count.wanting++;
        count.unusable += ask->held[key] == KEYCARD_HELD_UNUSABLE ? 1u : 0u;
    }
    return count;
}

static void keycard_put(core_buf_t *out, const char *words) {
    core_buf_put_str(out, core_str_from_cstr(words));
}

static const char *keycard_count_words(keycard_count count) {
    if (count.unusable == 0) return count.wanting == 1 ? " key is missing" : " keys are missing";
    if (count.unusable == count.wanting) return count.wanting == 1 ? " key must be entered again" : " keys must be entered again";
    return " keys need you";
}

void keycard_title(const keycard_ask *ask, keycard_count count, core_buf_t *out) {
    if (ask->state == KEYCARD_LOCKED) keycard_put(out, "The keys are locked");
    if (ask->state == KEYCARD_AWAY) keycard_put(out, "The keys cannot be reached");
    if (ask->state == KEYCARD_REFUSES) keycard_put(out, "The keys need a look");
    if (ask->state != KEYCARD_OPEN) return;
    if (count.wanting == 0) {
        keycard_put(out, count.refused == 0 ? "Keys for posting" : "The keys need a look");
        return;
    }
    core_buf_put_u64(out, count.wanting);
    keycard_put(out, keycard_count_words(count));
}

static bool keycard_asks(const keycard_ask *ask, uint32_t key) {
    return keycard_wants(ask->held[key]) && (ask->show != KEYCARD_SHOW_NOW || ask->used[key]);
}

static void keycard_names_put(const keycard_ask *ask, uint32_t names, core_buf_t *out) {
    uint32_t put = 0;
    for (uint32_t place = 0; place < KEYCARD_KEYS; place++) {
        uint32_t key = keycard_order[place];
        if (key == KEYCARD_STAFF || !keycard_asks(ask, key)) continue;
        if (put > 0) keycard_put(out, put + 1 == names ? " and " : ", ");
        keycard_put(out, keycard_names[key].sentence);
        put++;
    }
}

static void keycard_sentence_calm(keycard_count count, core_buf_t *out) {
    if (count.refused > 0) {
        keycard_put(out, "Posts that need a key wait. Ask whoever set it up.");
    } else if (count.there < KEYCARD_KEYS) {
        keycard_put(out, "Not every key has been looked at yet.");
    } else {
        core_buf_put_u64(out, count.there);
        keycard_put(out, " keys there");
    }
}

static void keycard_late_put(uint32_t limit_s, core_buf_t *out) {
    const bool is_hours = limit_s % KEYCARD_HOUR_S == 0;
    const uint32_t count = limit_s / (is_hours ? KEYCARD_HOUR_S : KEYCARD_MINUTE_S);
    if (count == 0) return;
    keycard_put(out, " Posts up to ");
    core_buf_put_u64(out, count);
    keycard_put(out, is_hours ? " hour" : " minute");
    keycard_put(out, count == 1 ? " late then go out at once." : "s late then go out at once.");
}

static void keycard_after_put(const keycard_ask *ask, uint32_t names, core_buf_t *out) {
    uint32_t counts[KEYCARD_OFF_ALL + 1] = {0};
    for (uint32_t key = 0; key < KEYCARD_STAFF; key++) {
        if (keycard_asks(ask, key)) counts[ask->off[key]]++;
    }
    if (counts[KEYCARD_OFF_ALL] < names) keycard_late_put(ask->late_limit_s, out);
    if (counts[KEYCARD_OFF_NONE] == names) return;
    if (counts[KEYCARD_OFF_ALL] < names) keycard_put(out, " A channel that is off");
    else keycard_put(out, names == 1 ? " The channel" : " Each channel");
    keycard_put(out, " stays off until a person switches it on.");
}

static void keycard_sentence_open(const keycard_ask *ask, keycard_count count, core_buf_t *out) {
    if (count.wanting == 0) {
        keycard_sentence_calm(count, out);
        return;
    }
    const char *until = count.wanting > 1 ? " until then." : (count.unusable == 0 ? " until it is added." : " until it is entered again.");
    const bool is_staff_too = keycard_asks(ask, KEYCARD_STAFF);
    const uint32_t names = count.wanting - (is_staff_too ? 1u : 0u);
    if (names > 0) {
        keycard_put(out, "Posts to ");
        keycard_names_put(ask, names, out);
        keycard_put(out, " wait");
        keycard_put(out, until);
        keycard_after_put(ask, names, out);
        if (is_staff_too) keycard_put(out, " ");
    }
    if (!is_staff_too) return;
    keycard_put(out, "No messages to the Telegram staff group");
    keycard_put(out, until);
}

const char *keycard_shut_words(const keycard_ask *ask) {
    if (ask->state == KEYCARD_LOCKED) return "Everything else works.";
    if (ask->state == KEYCARD_AWAY) return "Everything else works. Load the page again in a few minutes.";
    return ask->state == KEYCARD_REFUSES ? "Ask whoever set it up." : "";
}

void keycard_sentence(const keycard_ask *ask, keycard_count count, core_buf_t *out) {
    if (ask->state == KEYCARD_OPEN) {
        keycard_sentence_open(ask, count, out);
        return;
    }
    keycard_put(out, "Posts that need a key wait.");
    if (ask->show != KEYCARD_SHOW_NOW) return;
    keycard_put(out, " ");
    keycard_put(out, keycard_shut_words(ask));
}
