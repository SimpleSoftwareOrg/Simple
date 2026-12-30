#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/originrule/originrule.h"

enum { WORDS = 7, SMALL = 7, DIGESTS = 2 * ORIGINRULE_DIGEST_BYTES };

typedef struct fuzz_input {
    uint32_t words[WORDS];
    uint32_t bits;
    uint8_t digests[DIGESTS];
} fuzz_input;

static fuzz_input g_input;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t plain_origin(uint32_t number) {
    return number == 1 || number == 2 || number == 3 ? number : 4;
}

static uint32_t plain_verdict(const uint32_t *words) {
    uint32_t foreign = plain_origin(words[0]) == 4 ? 1 : 0;
    uint32_t count = foreign + (words[2] == 1 ? 0u : 1u) + (words[3] == 1 || words[3] == 2 ? 0u : 1u);
    if (words[1] != 1 && words[1] != 2) return ORIGINRULE_NO_LOGIN;
    if (count == 3) return ORIGINRULE_ALL_THREE;
    return foreign == 1 && words[1] == 1 ? ORIGINRULE_NEEDS_KEY : ORIGINRULE_YES;
}

static void check_may(const uint32_t *words) {
    originrule_question question = {(originrule_origin)words[0], (originrule_login)words[1], (originrule_content)words[2],
                                    (originrule_outside)words[3]};
    originrule_verdict verdict = originrule_may(&question);
    require(verdict == plain_verdict(words));
    if (verdict == ORIGINRULE_YES) require((originrule_logins(question.worst) & words[1]) == words[1]);
    require(originrule_logins(question.worst) == (plain_origin(words[0]) == 4 ? 2u : 3u));
}

static void check_worst(uint32_t left, uint32_t right) {
    uint32_t worst = originrule_worst((originrule_origin)left, (originrule_origin)right);
    require(worst == plain_origin(left) || worst == plain_origin(right));
    require(worst >= plain_origin(left) && worst >= plain_origin(right));
    require(worst == originrule_worst((originrule_origin)right, (originrule_origin)left));
}

static bool plain_same_text(const uint8_t *digests) {
    uint32_t different = 0;
    uint32_t filled = 0;
    for (uint32_t index = 0; index < ORIGINRULE_DIGEST_BYTES; index++) {
        different += digests[index] != digests[index + ORIGINRULE_DIGEST_BYTES] ? 1u : 0u;
        filled += digests[index] != 0 ? 1u : 0u;
    }
    return different == 0 && filled != 0;
}

static void check_agreed(uint32_t origin, uint32_t person) {
    originrule_yes yes = {.person = (originrule_origin)person};
    uint32_t before = plain_origin(origin);
    bool better = (person == 1 || person == 2) && person < before && plain_same_text(g_input.digests);
    memcpy(yes.shown, g_input.digests, sizeof yes.shown);
    memcpy(yes.text, g_input.digests + sizeof yes.shown, sizeof yes.text);
    require(originrule_agreed((originrule_origin)origin, &yes) == (better ? person : before));
}

static void make_small(void) {
    for (uint32_t index = 0; index < WORDS; index++) g_input.words[index] %= SMALL;
    memcpy(g_input.digests + ORIGINRULE_DIGEST_BYTES, g_input.digests, ORIGINRULE_DIGEST_BYTES);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    memset(&g_input, 0, sizeof g_input);
    memcpy(&g_input, data, size < sizeof g_input ? size : sizeof g_input);
    if (g_input.bits % 2 == 1) make_small();
    check_may(g_input.words);
    check_worst(g_input.words[4], g_input.words[5]);
    check_agreed(g_input.words[4], g_input.words[6]);
    return 0;
}
