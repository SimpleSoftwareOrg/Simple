#include "apps/club/app/tests/club_life_certain.h"

#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_order_kit.h"

enum {
    CERTAIN_CALLS = 14,
    CERTAIN_LEAD_S = 120
};

static const char certain_post[] = "a499e880799111b30ed3336c57eb22ac";
const char club_life_certain_show[] = "\"action\":\"show\",\"post_id\":\"a499e880799111b30ed3336c57eb22ac\"";

static bool certain_setup(void) {
    bool fine = club_life_start(CERTAIN_HAS);
    for (uint32_t number = 0; fine && number < CERTAIN_CALLS; number++) {
        fine = club_life_setup(number);
    }
    fine = fine && club_life_google_setup();
    fine = fine && club_life_call("posting", "\"action\":\"rule_set\",\"kind\":\"week_batch_remove\",\"channel\":3");
    if (!fine) return false;
    club_order_world_picture(1, "night.jpg");
    club_order_world_set(1, 0, "published");
    return club_life_call("sync", "\"action\":\"run\"") && club_life_pass(60);
}

bool club_life_certain_live(void) {
    return certain_setup() && club_life_approve(certain_post) &&
           club_life_schedule(certain_post, CERTAIN_LEAD_S) && club_life_pass(CERTAIN_LEAD_S + 30u) &&
           club_life_told(club_life_certain_show, "state=live");
}
