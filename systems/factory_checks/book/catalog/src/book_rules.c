#include "systems/factory_checks/book/catalog/src/book_rules.h"

#include <stddef.h>

static bool any_set(const uint8_t digest[BOOK_DIGEST_BYTES], size_t first) {
    uint32_t together = 0;
    for (size_t index = first; index < BOOK_DIGEST_BYTES; index++) together |= digest[index];
    return together != 0;
}

bool book_digest_set(const uint8_t digest[BOOK_DIGEST_BYTES]) {
    return any_set(digest, 0);
}

bool book_git_id_sound(const uint8_t commit[BOOK_DIGEST_BYTES], bool is_short) {
    return any_set(commit, 0) && !(is_short && any_set(commit, BOOK_GIT_BYTES));
}

bool book_yes_fits(uint64_t yes, uint8_t yes_form) {
    return (yes != 0) == (yes_form != BOOK_YES_NONE);
}

static bool time_sound(uint64_t time_ms, uint32_t timed, uint32_t runs) {
    return (time_ms != 0) == (timed != 0) && timed <= runs && time_ms >= timed;
}

bool book_sums_sound(const book_sums *sums) {
    if (sums->ended > sums->reds || (sums->began != 0) != (sums->runs != 0)) return false;
    return time_sound(sums->wait_ms, sums->wait_timed, sums->runs) && time_sound(sums->cpu_ms, sums->cpu_timed, sums->runs);
}
