#include <string.h>

#include "lib/fmt/jutf8/jutf8.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/view/answerbar/src/answerbar_internal.h"

enum { OFFER_BYTES = 320, OFFER_DELETE = 0x7F };

_Static_assert((size_t)SCREENASKS_HASH_BYTES == (size_t)SHA256_BYTES, "a hash is a SHA-256");

static bool offer_sign(core_str_t text, size_t place, size_t bytes) {
    const unsigned char *signs = (const unsigned char *)text.ptr;
    if (bytes == 0 || signs[place] < ' ' || signs[place] == OFFER_DELETE) return false;
    return !json_utf8_hidden(signs + place, bytes) || json_utf8_in_emoji(signs, text.len, place);
}

static bool offer_readable(core_str_t text, size_t most) {
    if (text.len > most || core_str_trim(text).len != text.len) return false;
    size_t place = 0;
    while (place < text.len) {
        size_t bytes = json_utf8_seq_len((const unsigned char *)text.ptr + place, text.len - place);
        if (!offer_sign(text, place, bytes)) return false;
        place += bytes;
    }
    return true;
}

static bool offer_answer_sound(const answerbar_decision *decision, uint32_t index) {
    const answerbar_answer *answer = &decision->answers[index];
    if (answer->words.len == 0 || answer->follows.len == 0 || answer->kind > ANSWERBAR_ASK) return false;
    for (uint32_t before = 0; before < index; before++) {
        const answerbar_answer *other = &decision->answers[before];
        if (core_str_eq(other->words, answer->words)) return false;
        if (other->kind == ANSWERBAR_BACK && answer->kind == ANSWERBAR_BACK) return false;
    }
    return offer_readable(answer->words, ANSWERBAR_WORDS_MAX) && offer_readable(answer->follows, ANSWERBAR_FOLLOWS_MAX);
}

static bool offer_head_sound(const answerbar_decision *decision) {
    static const uint8_t none[SCREENASKS_HASH_BYTES];
    if (decision->count == 0 || decision->count > ANSWERBAR_ANSWERS_MAX || decision->about > ANSWERBAR_ABOUT_ALL) return false;
    if (decision->remarks > ANSWERBAR_COUNT_MAX || decision->unchecked > ANSWERBAR_COUNT_MAX) return false;
    return !answerbar_same_hash(decision->shown, none) && offer_readable(decision->silence, ANSWERBAR_FOLLOWS_MAX);
}

static bool offer_sound(const answerbar_decision *decision) {
    if (!offer_head_sound(decision)) return false;
    bool back = false;
    for (uint32_t index = 0; index < decision->count; index++) {
        if (!offer_answer_sound(decision, index)) return false;
        if (decision->answers[index].kind == ANSWERBAR_BACK) back = true;
    }
    return back || decision->remarks == 0;
}

static void offer_number(core_buf_t *room, uint64_t number) {
    core_buf_put_u64(room, number);
    core_buf_put_char(room, ' ');
}

static void offer_text(core_buf_t *room, core_str_t text) {
    offer_number(room, text.len);
    core_buf_put_str(room, text);
}

static bool offer_seal(const core_buf_t *room, uint8_t offer[SCREENASKS_HASH_BYTES]) {
    return !core_buf_overflow(room) && sha256_of(room->data, core_buf_len(room), offer);
}

static bool offer_head(const answerbar_decision *decision, uint8_t offer[SCREENASKS_HASH_BYTES]) {
    char bytes[OFFER_BYTES];
    core_buf_t room;
    if (!core_buf_init(&room, bytes, sizeof bytes)) return false;
    core_buf_put(&room, decision->shown, sizeof decision->shown);
    offer_number(&room, decision->work);
    offer_number(&room, decision->count);
    offer_number(&room, decision->unchecked);
    offer_number(&room, decision->about);
    return offer_seal(&room, offer);
}

static bool offer_answer(const answerbar_answer *answer, uint8_t offer[SCREENASKS_HASH_BYTES]) {
    char bytes[OFFER_BYTES];
    core_buf_t room;
    if (!core_buf_init(&room, bytes, sizeof bytes)) return false;
    core_buf_put(&room, offer, SCREENASKS_HASH_BYTES);
    offer_number(&room, answer->action);
    offer_number(&room, answer->kind);
    offer_number(&room, answer->lasts ? 1 : 0);
    offer_number(&room, answer->touch ? 1 : 0);
    offer_text(&room, answer->words);
    offer_text(&room, answer->follows);
    return offer_seal(&room, offer);
}

bool answerbar_offer_hash(const answerbar_decision *decision, uint8_t offer[SCREENASKS_HASH_BYTES]) {
    if (!offer_sound(decision) || !offer_head(decision, offer)) return false;
    for (uint32_t index = 0; index < decision->count; index++) {
        if (!offer_answer(&decision->answers[index], offer)) return false;
    }
    return true;
}

bool answerbar_same_number(const screenasks_number *left, const screenasks_number *right) {
    return memcmp(left->bytes, right->bytes, sizeof left->bytes) == 0;
}

bool answerbar_same_hash(const uint8_t left[SCREENASKS_HASH_BYTES], const uint8_t right[SCREENASKS_HASH_BYTES]) {
    return memcmp(left, right, SCREENASKS_HASH_BYTES) == 0;
}
