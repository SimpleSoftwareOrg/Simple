#include "apps/club/face/keycard/src/keycard_internal.h"

const keycard_name keycard_names[KEYCARD_KEYS] = {
    {.row = "Telegram, test", .sentence = "the Telegram test channel"},
    {.row = "Telegram", .sentence = "Telegram"},
    {.row = "Telegram, staff group", .sentence = "the Telegram staff group"},
};

const uint32_t keycard_order[KEYCARD_KEYS] = {1, 2, 0};

static bool keycard_wants(keycard_held held) {
    return held == KEYCARD_HELD_MISSING || held == KEYCARD_HELD_UNUSABLE;
}

keycard_count keycard_count_of(const keycard_ask *ask) {
    keycard_count count = {0};
    if (ask->state != KEYCARD_OPEN) return count;
    for (uint32_t place = 0; place < KEYCARD_KEYS; place++) {
        uint32_t key = keycard_order[place];
        count.unknown += ask->held[key] == KEYCARD_HELD_NOT_KNOWN ? 1u : 0u;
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

static void keycard_sentence_open(keycard_count count, core_buf_t *out) {
    if (count.wanting == 0) {
        const char *fine = count.unknown == 0 ? "All keys are there." : "Not every key has been looked at yet.";
        keycard_put(out, count.refused == 0 ? fine : "Posts that need a key wait. Ask whoever set it up.");
        return;
    }
    if (count.wanting > 1) {
        keycard_put(out, "Posts that need them wait until then.");
        return;
    }
    keycard_put(out, "Posts to ");
    keycard_put(out, keycard_names[count.first].sentence);
    keycard_put(out, count.unusable == 0 ? " wait until it is added." : " wait until it is entered again.");
}

void keycard_sentence(const keycard_ask *ask, keycard_count count, core_buf_t *out) {
    if (ask->state == KEYCARD_OPEN) keycard_sentence_open(count, out);
    if (ask->state == KEYCARD_LOCKED) keycard_put(out, "Posts that need a key wait. Everything else works.");
    if (ask->state == KEYCARD_AWAY) keycard_put(out, "Posts that need a key wait. Everything else works. This page looks again by itself.");
    if (ask->state == KEYCARD_REFUSES) keycard_put(out, "Posts that need a key wait. Ask whoever set it up.");
}
