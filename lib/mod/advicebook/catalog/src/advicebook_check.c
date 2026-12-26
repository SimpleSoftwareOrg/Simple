#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/advicebook/catalog/src/advicebook_inner.h"

enum { DIGEST_BYTES = 8, PROJECT_BYTES = 4, BEFORE_NAMES = PROJECT_BYTES + 2 };

static bool texts_fit(const advicebook_figures *figures, ev_bytes tail) {
    uint32_t names = (uint32_t)figures->screen_bytes + figures->element_bytes;
    if (figures->screen_bytes == 0 || figures->screen_bytes > ADVICEBOOK_NAME_MOST) return false;
    if (figures->element_bytes > ADVICEBOOK_NAME_MOST || figures->sentence_bytes == 0) return false;
    return tail.bytes != NULL && tail.len <= ADVICEBOOK_TEXT_MOST && names + figures->sentence_bytes == tail.len;
}

static bool days_fit(const advicebook_figures *figures) {
    return figures->first_day <= figures->last_day && figures->days_used <= figures->last_day - figures->first_day + 1u;
}

static bool uses_fit(const advicebook_figures *figures) {
    if (figures->uses_known == ADVICEBOOK_USES_ONLY_RARE) return figures->uses == 0;
    return figures->uses_known == ADVICEBOOK_USES_COUNTED;
}

static bool people_named(const advicebook_figures *figures) {
    return figures->most_people_on_one_day > 0 && figures->most_people_on_one_day < ADVICEBOOK_PEOPLE_LEAST;
}

static bool people_fit(const advicebook_figures *figures) {
    if (figures->people_known == ADVICEBOOK_PEOPLE_COUNTED) return figures->most_people_on_one_day >= ADVICEBOOK_PEOPLE_LEAST;
    if (figures->people_known != ADVICEBOOK_PEOPLE_FEW && figures->people_known != ADVICEBOOK_PEOPLE_NOT_COUNTED) return false;
    return figures->most_people_on_one_day == 0;
}

static bool numbers_fit(const advicebook_figures *figures) {
    return days_fit(figures) && uses_fit(figures) && people_fit(figures) && figures->cases <= figures->cases_of;
}

advicebook_asking advicebook_check(const advicebook_figures *figures, ev_bytes tail) {
    if (!texts_fit(figures, tail)) return ADVICEBOOK_BAD_TEXT;
    if (people_named(figures)) return ADVICEBOOK_PEOPLE_TOO_FEW;
    if (figures->kind < ADVICEBOOK_NOT_USED || figures->kind > ADVICEBOOK_BROKEN_OFF) return ADVICEBOOK_BAD_FIGURES;
    if (figures->project == 0) return ADVICEBOOK_BAD_FIGURES;
    return numbers_fit(figures) ? ADVICEBOOK_IS_NEW : ADVICEBOOK_BAD_FIGURES;
}

uint64_t advicebook_digest(const advicebook_figures *figures, ev_bytes tail) {
    uint8_t subject[BEFORE_NAMES + 2 * ADVICEBOOK_NAME_MOST] = {0};
    uint8_t whole[SHA256_BYTES] = {0};
    size_t names = (size_t)figures->screen_bytes + figures->element_bytes;
    uint64_t digest = 0;
    if (!texts_fit(figures, tail)) return 0;
    for (uint32_t index = 0; index < PROJECT_BYTES; index++) subject[index] = figures->project >> 8 * index & UINT8_MAX;
    subject[PROJECT_BYTES] = figures->kind;
    subject[PROJECT_BYTES + 1] = figures->screen_bytes & UINT8_MAX;
    memcpy(subject + BEFORE_NAMES, tail.bytes, names);
    if (!sha256_of(subject, BEFORE_NAMES + names, whole)) return 0;
    for (uint32_t index = DIGEST_BYTES; index > 0; index--) digest = digest << 8 | whole[index - 1];
    return digest == 0 ? 1 : digest;
}
