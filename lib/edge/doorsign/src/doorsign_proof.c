#include <string.h>

#include "lib/edge/doorsign/src/doorsign_internal.h"
#include "lib/fmt/sha256/sha256.h"

enum { ACT_BYTES = 8, KIND_BYTES = 2, BYTE_BITS = 8, BYTE_MASK = 255, FLAGS_AT = 32 };

static const char first_words[] = "act 1";

typedef struct signed_words {
    uint8_t words[sizeof first_words - 1u];
    uint8_t act[ACT_BYTES];
    uint8_t kind[KIND_BYTES];
    uint8_t subject_digest[ACTS_DIGEST_BYTES];
    uint8_t text_digest[SHA256_BYTES];
    uint8_t random[DOORTALK_RANDOM_BYTES];
} signed_words;

_Static_assert(sizeof(signed_words) == 111, "the signed words have no gaps");

static void number_put(uint8_t *bytes, size_t size, uint64_t number) {
    uint64_t rest = number;
    for (size_t place = size; place > 0; place--) {
        bytes[place - 1] = rest & BYTE_MASK;
        rest >>= BYTE_BITS;
    }
}

bool doorsign_challenge(const doorsign_act *act, const uint8_t random[DOORTALK_RANDOM_BYTES],
                        uint8_t challenge[PASSKEYCHECK_CHALLENGE_BYTES]) {
    signed_words words;
    memcpy(words.words, first_words, sizeof words.words);
    number_put(words.act, sizeof words.act, act->act);
    number_put(words.kind, sizeof words.kind, act->kind);
    memcpy(words.subject_digest, act->subject_digest, sizeof words.subject_digest);
    memcpy(words.random, random, sizeof words.random);
    return sha256_of(act->text.ptr, act->text.len, words.text_digest) && sha256_of(&words, sizeof words, challenge);
}

doorsign_act doorsign_act_of(const acts_open *row) {
    size_t bytes = row->text_bytes < sizeof row->text ? row->text_bytes : sizeof row->text;
    return (doorsign_act){
        .act = row->act, .subject_digest = row->subject_digest, .text = {row->text, bytes}, .kind = row->kind};
}

static bool proof_whole(const doorsign_act *act, const doorsign_proof *proof) {
    return act->act > 0 && act->subject_digest != NULL && act->text.ptr != NULL && act->text.len > 0 &&
           proof->random != NULL && proof->device.bytes != NULL && proof->device.size >= ACTS_DEVICE_LEAST;
}

bool doorsign_proof_ok(const doorsign_act *act, const es256_key_t *key, const doorsign_proof *proof,
                       passkeycheck_work *work) {
    uint8_t challenge[PASSKEYCHECK_CHALLENGE_BYTES];
    passkeycheck_passkey stored = {.key = *key};
    passkeycheck_question question = {proof->address, proof->origin, challenge, &stored};
    passkeycheck_answer answer = {proof->client, proof->device, proof->signature};
    passkeycheck_used used;
    if (!proof_whole(act, proof) || !doorsign_challenge(act, proof->random, challenge)) {
        return false;
    }
    stored.flags = proof->device.bytes[FLAGS_AT];
    return passkeycheck_touch(&question, &answer, work, &used) == PASSKEYCHECK_OK;
}
