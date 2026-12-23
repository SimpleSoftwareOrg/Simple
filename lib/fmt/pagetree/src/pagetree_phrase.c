#include <string.h>

#include "lib/fmt/deskplan/names/desknames.h"
#include "lib/fmt/pagetree/src/pagetree_internal.h"

typedef struct pagetree_ring {
    uint32_t codes[PAGETREE_FOLD_PHRASE_CAP];
    size_t head;
    size_t count;
} pagetree_ring;

static const char *const pagetree_raw_phrases[PAGETREE_FOLD_PHRASE_COUNT] = {
    "captcha",
    "verify you are human",
    "are you a robot",
    "security challenge",
    "unusual activity",
    "i'm not a robot",
    "verify you're human",
    "unusual traffic",
    "security check",
    "\xD0\xBD\xD0\xB5 \xD1\x81\xD1\x8A\xD0\xBC \xD1\x80\xD0\xBE\xD0\xB1\xD0\xBE\xD1\x82",
    ("\xD0\xBF\xD0\xBE\xD1\x82\xD0\xB2\xD1\x8A\xD1\x80\xD0\xB4\xD0\xB5\xD1\x82\xD0\xB5, "
     "\xD1\x87\xD0\xB5 \xD1\x81\xD1\x82\xD0\xB5 \xD1\x87\xD0\xBE\xD0\xB2\xD0\xB5\xD0\xBA"),
    "ich bin kein roboter",
    ("sicherheits\xC3\xBC" "berpr\xC3\xBC" "fung"),
    ("\xD0\xBD\xD0\xB5 \xD1\x81\xD1\x82\xD0\xB5 \xD1\x80\xD0\xBE\xD0\xB1\xD0\xBE\xD1\x82"),
    "sie kein roboter",
    "checking your browser",
    ("best\xC3\xA4" "tigen sie, dass sie ein mensch sind")
};

static size_t pagetree_fold_phrase(const char *phrase, uint32_t codes[PAGETREE_FOLD_PHRASE_CAP]) {
    desknames_reader_t reader = {core_str_from_cstr(phrase), 0u, false};
    size_t len = 0u;
    uint32_t code = desknames_next(&reader);
    while (code != (uint32_t)DESKNAMES_END && len < (size_t)PAGETREE_FOLD_PHRASE_CAP) {
        codes[len] = code;
        len++;
        code = desknames_next(&reader);
    }
    return len;
}

void pagetree_init_phrases(pagetree_phrase_set *phrases) {
    memset(phrases, 0, sizeof *phrases);
    for (size_t index = 0u; index < (size_t)PAGETREE_FOLD_PHRASE_COUNT; index++) {
        phrases->lens[index] = pagetree_fold_phrase(pagetree_raw_phrases[index], phrases->codes[index]);
    }
}

static bool pagetree_ring_ends_with(const pagetree_ring *ring, const uint32_t *codes, size_t len) {
    if (len == 0u || ring->count < len) {
        return false;
    }
    size_t cap = (size_t)PAGETREE_FOLD_PHRASE_CAP;
    for (size_t back = 1u; back <= len; back++) {
        if (ring->codes[(ring->head + cap - back) % cap] != codes[len - back]) {
            return false;
        }
    }
    return true;
}

static void pagetree_ring_push(pagetree_ring *ring, uint32_t code) {
    ring->codes[ring->head] = code;
    ring->head = (ring->head + 1u) % (size_t)PAGETREE_FOLD_PHRASE_CAP;
    if (ring->count < (size_t)PAGETREE_FOLD_PHRASE_CAP) {
        ring->count++;
    }
}

static bool pagetree_ring_matches(const pagetree_ring *ring, const pagetree_phrase_set *phrases) {
    for (size_t index = 0u; index < (size_t)PAGETREE_FOLD_PHRASE_COUNT; index++) {
        if (pagetree_ring_ends_with(ring, phrases->codes[index], phrases->lens[index])) {
            return true;
        }
    }
    return false;
}

bool pagetree_has_phrase(const pagetree_phrase_set *phrases, core_str_t name) {
    desknames_reader_t reader = {name, 0u, false};
    pagetree_ring ring;
    memset(&ring, 0, sizeof ring);
    uint32_t code = desknames_next(&reader);
    while (code != (uint32_t)DESKNAMES_END) {
        pagetree_ring_push(&ring, code);
        if (pagetree_ring_matches(&ring, phrases)) {
            return true;
        }
        code = desknames_next(&reader);
    }
    return false;
}
