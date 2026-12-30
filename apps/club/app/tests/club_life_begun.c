#include "apps/club/app/tests/club_life_begun.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_facebook.h"

static const char begun_way[] = "schedule";

bool club_life_begun_unsent(uint8_t channel) {
    return club_life_twins_open(channel) && club_life_twins_last_week();
}

bool club_life_begun_live(uint8_t channel) {
    if (!club_life_begun_unsent(channel) || !club_life_twins_plan(CLUB_LIFE_THIS_WEEK)) return false;
    return club_life_pass(CLUB_LIFE_TWINS_SOON_S + CLUB_LIFE_TWINS_MINUTE_S) && club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 1u;
}

bool club_life_begun_go_to(int32_t after_start_s) {
    int64_t left = club_life_twins_start(CLUB_LIFE_THIS_WEEK) + after_start_s - club_life_wall();
    while (left > CLUB_LIFE_DAY_S) {
        if (!club_life_twins_quiet(CLUB_LIFE_DAY_S)) return false;
        left -= CLUB_LIFE_DAY_S + CLUB_LIFE_TWINS_MINUTE_S;
    }
    return left >= 0 && club_life_pass((uint64_t)left);
}

bool club_life_begun_reply_is_clean(void) {
    const char *place = strstr(club_life_reply(), begun_way);
    while (place != NULL && place[sizeof begun_way - 1u] == 'd') place = strstr(place + 1, begun_way);
    if (place == NULL) return true;
    (void)fprintf(stderr, "names schedule after the start: %.900s\n", club_life_reply());
    return false;
}

bool club_life_begun_lists_are_clean(void) {
    static const char *const lists[] = {"\"action\":\"alerts\"", "\"action\":\"waiting\"", "\"action\":\"waiting_all\""};
    char post[CLUB_LIFE_POST_CHARS];
    bool good = true;
    for (uint32_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        good = club_life_call("posting", lists[index]) && club_life_begun_reply_is_clean() && good;
    }
    if (!club_life_twins_id(CLUB_LIFE_THIS_WEEK, post) || !club_life_show(post)) return false;
    return club_life_begun_reply_is_clean() && good;
}

uint32_t club_life_begun_edits(void) {
    return club_life_telegram.edits + club_life_google.edits + club_life_facebook.edits;
}

static bool begun_only_the_key_is_asked(void) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    const uint32_t open = club_life_advice_open();
    for (uint32_t index = 0; index < open; index++) {
        if (!club_life_advice_row(index, row) || strstr(row, "alert kind=planned_key_unknown ") == NULL) return false;
    }
    return true;
}

bool club_life_begun_settled(uint32_t online) {
    uint32_t seen;
    if (!club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S)) return false;
    seen = club_life_twins_online(CLUB_LIFE_THIS_WEEK);
    if (seen != online || club_life_twins_online(CLUB_LIFE_LAST_WEEK) != 1u) {
        (void)fprintf(stderr, "online: %u, wanted %u\n", (unsigned)seen, (unsigned)online);
        return false;
    }
    if (begun_only_the_key_is_asked()) return true;
    (void)fprintf(stderr, "still open: %.1200s\n", club_life_reply());
    return false;
}
