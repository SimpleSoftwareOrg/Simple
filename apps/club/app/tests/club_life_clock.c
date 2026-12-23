#include "apps/club/app/tests/club_life_clock.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"

enum { CLOCK_ARGUMENTS = 128 };

bool club_life_clock_plan_at(const char *post, const char *local) {
    char arguments[CLOCK_ARGUMENTS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"schedule\",\"post_id\":\"%s\",\"at\":\"%s\"", post, local);
    return club_life_call("posting", arguments);
}

bool club_life_clock_says(const char *words) {
    if (strstr(club_life_reply(), words) != NULL) return true;
    (void)fprintf(stderr, "wanted: %s, got: %.700s\n", words, club_life_reply());
    return false;
}

bool club_life_clock_google_has(uint8_t channel, const char *words) {
    const club_life_google_post *made = &club_life_google.made[1];
    if (channel != CLUB_LIFE_TWINS_GOOGLE || strstr(made->body, words) != NULL) return true;
    (void)fprintf(stderr, "wanted: %s, body: %.900s\n", words, made->body);
    return false;
}

int64_t club_life_clock_left_utc(uint8_t channel) {
    if (channel == CLUB_LIFE_TWINS_GOOGLE) return club_life_google.made[1].wall_s;
    if (channel == CLUB_LIFE_TWINS_FACEBOOK) return club_life_facebook.made[1].wall_s;
    return club_life_telegram.asked[1].wall_ms / 1000;
}
