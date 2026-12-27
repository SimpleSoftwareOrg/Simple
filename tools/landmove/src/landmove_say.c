#include <stdio.h>
#include <string.h>

#include "tools/landmove/src/landmove_internal.h"

static const char *const wont_words[] = {
    [LANDMOVE_WONT_ORDER_TEXT] = "order-text",
    [LANDMOVE_WONT_ELSEWHERE] = "elsewhere",
    [LANDMOVE_WONT_NO_PROOF] = "no-proof",
    [LANDMOVE_WONT_CLEARED_REDS] = "cleared-reds",
    [LANDMOVE_WONT_NOT_WHAT_WAS_READ] = "not-what-was-read",
    [LANDMOVE_WONT_YES_MISSING] = "yes-missing",
    [LANDMOVE_WONT_NOT_THAT_UNDOING] = "not-that-undoing",
    [LANDMOVE_WONT_COMMIT_LINES] = "commit-lines",
    [LANDMOVE_WONT_JUDGE_ALONE] = "judge-alone",
};

bool landmove_end(landmove_room *room, landorder_moved_word result, const char *why) {
    room->answer.content.moved.result = result;
    (void)snprintf(room->why, sizeof room->why, "%s", why);
    return false;
}

bool landmove_no(landmove_room *room, landmove_wont wont, const char *text) {
    room->answer.content.moved.result = LANDORDER_MOVED_REFUSED;
    (void)snprintf(room->why, sizeof room->why, "%s: %s", wont_words[wont], text);
    return false;
}

bool landmove_no_commit(landmove_room *room, const gitrun_id *commit, const char *text) {
    room->answer.content.moved.result = LANDORDER_MOVED_REFUSED;
    (void)snprintf(room->why, sizeof room->why, "%s: commit %s: %s", wont_words[LANDMOVE_WONT_COMMIT_LINES], commit->hex, text);
    return false;
}

bool landmove_no_change(landmove_room *room, landmove_wont wont, landorder_number change, const char *text) {
    room->answer.content.moved.result = LANDORDER_MOVED_REFUSED;
    (void)snprintf(room->why, sizeof room->why, "%s: change %u.%u: %s", wont_words[wont], change.change, change.version, text);
    return false;
}

bool landmove_same_id(const gitrun_id *left, const gitrun_id *right) {
    return memcmp(left->hex, right->hex, GITRUN_ID_BYTES) == 0;
}

void landmove_hex(char out[LANDMOVE_DIGEST_HEX + 1], const uint8_t *digest) {
    static const char digits[] = "0123456789abcdef";
    for (size_t index = 0u; index < LANDMOVE_DIGEST_HEX; index++) {
        uint32_t half = index % 2u == 0u ? digest[index / 2u] >> 4u : digest[index / 2u] & 15u;
        out[index] = digits[half];
    }
    out[LANDMOVE_DIGEST_HEX] = '\0';
}
