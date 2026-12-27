#include "systems/posting/editorial/posting_sheets/tests/claims_words.h"

#include <stdint.h>
#include <string.h>

enum { WORDS_EACH = 6 };

static const char *const WORDS[CLAIMS_WORDS_KINDS][WORDS_EACH] = {
    [CLAIMS_WORDS_BY_ITSELF] = {"Goes out by itself"},
    [CLAIMS_WORDS_LATER] = {"Goes out later than planned"},
    [CLAIMS_WORDS_DENIES] = {"Does not go out"},
    [CLAIMS_WORDS_BY_HAND] = {"somebody has to post it"},
    [CLAIMS_WORDS_IN_THE_AIR] = {"It is being sent now"},
    [CLAIMS_WORDS_KEY_NOT_KNOWN] = {"not known here whether the key"},
    [CLAIMS_WORDS_DOUBT] = {"may be online", "may already be online", "may still be online",
                            "ot known whether it is online", "ot known whether the new text is online", "ot known whether it is gone"},
    [CLAIMS_WORDS_STILL_ONLINE] = {"is online", "still online", "stays online", "still on the channel"}};

bool claims_words_said(claims_words_kind kind, claims_words_fn says) {
    for (uint32_t index = 0u; index < WORDS_EACH && WORDS[kind][index] != NULL; index++) {
        if (says(WORDS[kind][index])) return true;
    }
    return false;
}

bool claims_words_in(claims_words_kind kind, const char *text) {
    for (uint32_t index = 0u; index < WORDS_EACH && WORDS[kind][index] != NULL; index++) {
        if (strstr(text, WORDS[kind][index]) != NULL) return true;
    }
    return false;
}
