#include "apps/club/app/tests/club_life_shadow.h"

#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_order_kit.h"

enum {
    LIFE_SHADOW_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES | CLUB_LIFE_HAS_GOOGLE,
    LIFE_SHADOW_WHOLE_WEEK = 5,
    LIFE_SHADOW_HALF_WEEK = 6,
    LIFE_SHADOW_HALF_WEEK_TOO = 8,
    LIFE_SHADOW_UPDATE_DAY = 5,
    LIFE_SHADOW_SECOND_UPDATE_DAY = 10,
    LIFE_SHADOW_TEN_MINUTES_S = 600
};

static club_order_version life_shadow_older;

bool club_life_shadow_past_noon(uint32_t day) {
    int64_t before = HOSTSIM_WALL_START + (int64_t)day * CLUB_LIFE_DAY_S + CLUB_LIFE_SHADOW_NOON_S - LIFE_SHADOW_TEN_MINUTES_S;
    int64_t quiet_s = before - club_life_wall();
    if (quiet_s > 0) hostsim_advance(&club_sim_host, (uint64_t)quiet_s * 1000u);
    return club_life_pass(2u * LIFE_SHADOW_TEN_MINUTES_S);
}

static bool life_shadow_day(uint32_t day) {
    if (!club_life_shadow_past_noon(day)) return false;
    if (day == LIFE_SHADOW_UPDATE_DAY) return club_order_go_to(club_sim_root(0)) && club_life_day_sync();
    if (day == LIFE_SHADOW_SECOND_UPDATE_DAY) return club_order_go_to(&life_shadow_older.root) && club_life_day_sync();
    return true;
}

bool club_life_shadow_first_day(void) {
    club_order_make_unflagged(&life_shadow_older);
    if (!club_life_start(LIFE_SHADOW_HAS) || !club_order_go_to(&life_shadow_older.root)) return false;
    if (!club_life_day_one()) return false;
    for (uint32_t number = 1; number <= LIFE_SHADOW_WHOLE_WEEK; number++) {
        if (!club_life_day_approve(number)) return false;
    }
    return club_life_day_approve(LIFE_SHADOW_HALF_WEEK) && club_life_day_approve(LIFE_SHADOW_HALF_WEEK_TOO);
}

bool club_life_shadow_two_weeks(void) {
    for (uint32_t day = 1; day <= CLUB_LIFE_SHADOW_DAYS; day++) {
        if (!life_shadow_day(day)) return false;
    }
    return true;
}

bool club_life_shadow_start_with_keys(void) {
    return club_life_restart(LIFE_SHADOW_HAS);
}

bool club_life_shadow_switch_on(void) {
    return club_life_shadow_start_with_keys() &&
           club_life_call("posting", "\"action\":\"switch_set\",\"channel\":3,\"enabled\":true,\"old_publisher_stopped\":true") &&
           club_life_pass(CLUB_LIFE_HOUR_S);
}
