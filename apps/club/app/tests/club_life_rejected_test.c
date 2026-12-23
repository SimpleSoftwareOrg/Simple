#include <stdio.h>

#include "apps/club/app/tests/club_life_pairs.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

static void rejected_goes_down(ctest_t *test, uint8_t channel) {
    static const club_life_pairs_clock clocks[] = {CLUB_LIFE_PAIRS_BEFORE, CLUB_LIFE_PAIRS_AFTER, CLUB_LIFE_PAIRS_OVER};
    for (uint32_t index = 0; index < sizeof clocks / sizeof clocks[0]; index++) {
        const club_life_pairs_case story = {.first = CLUB_LIFE_PAIRS_REJECTED, .second = CLUB_LIFE_PAIRS_WITHDRAW, .clock = clocks[index],
                                            .channel = channel};
        const club_life_pairs_seen seen = club_life_pairs_run(&story);
        (void)fprintf(stderr, "clock %u: faults %u\n", (unsigned)clocks[index], (unsigned)seen.faults);
        CHECK_EQ_U64(test, seen.faults, 0u);
        CHECK(test, !seen.simple_refused && !seen.no_call);
        CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0u);
    }
}

static void club_life_rejected_telegram_withdraw_takes_the_live_post_down(ctest_t *test) { rejected_goes_down(test, CLUB_LIFE_TWINS_TELEGRAM); }
static void club_life_rejected_google_withdraw_takes_the_live_post_down(ctest_t *test) { rejected_goes_down(test, CLUB_LIFE_TWINS_GOOGLE); }
static void club_life_rejected_facebook_withdraw_takes_the_live_post_down(ctest_t *test) { rejected_goes_down(test, CLUB_LIFE_TWINS_FACEBOOK); }

CTEST_SUITE("club_life_rejected",
            {"telegram_withdraw_takes_the_live_post_down", club_life_rejected_telegram_withdraw_takes_the_live_post_down},
            {"google_withdraw_takes_the_live_post_down", club_life_rejected_google_withdraw_takes_the_live_post_down},
            {"facebook_withdraw_takes_the_live_post_down", club_life_rejected_facebook_withdraw_takes_the_live_post_down})
