#include "apps/club/app/tests/club_life_play.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_book.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

enum {
    LIFE_CHANNEL = 10,
    LIFE_SOON_S = 120,
    LIFE_POST_PASS_S = 240,
    LIFE_EVENT_LEAD_DAYS = 4,
    LIFE_LAST_DAY = 44,
    LIFE_NAME_BYTES = 16,
    LIFE_TRIED_BYTES = 48,
    LIFE_REPORT_BYTES = 384,
    LIFE_CLOCK_LOST = 1,
    LIFE_SYNC_S = 30,
    LIFE_EVENTS_ROOM = CLUB_ORDER_EVENTS + 1
};

typedef bool (*life_step_fn)(int64_t amount);

typedef struct life_step_row {
    const char *name;
    life_step_fn act;
    int64_t amount;
} life_step_row;

typedef struct life_club {
    uint32_t has;
    uint32_t posts;
    uint32_t events;
    int64_t event_starts[LIFE_EVENTS_ROOM];
    char last_post[CLUB_LIFE_POST_CHARS];
    bool switched_off;
    bool clock_wrong;
    bool clock_unknown;
    bool was_down;
} life_club;

static life_club life_now;
static char life_report[LIFE_REPORT_BYTES];

static int64_t life_true_s(void) {
    return club_life_true_ms() / 1000;
}

static bool life_done(bool done, const char *what) {
    static const char start[] = "\"text\":\"";
    char tried[LIFE_TRIED_BYTES];
    const char *words = strstr(club_life_reply(), start);
    if (done) return true;
    (void)snprintf(tried, sizeof tried, "cannot %s:", what);
    return club_life_blame(tried, words == NULL ? "no answer" : words + sizeof start - 1u);
}

static club_life_mood life_mood(void) {
    if (life_now.switched_off || life_now.clock_wrong) return CLUB_LIFE_HELD_BACK;
    if ((life_now.has & CLUB_LIFE_HAS_KEY) == 0u || life_now.was_down) return CLUB_LIFE_IN_TROUBLE;
    return club_life_telegram.side == CLUB_LIFE_SIDE_WELL ? CLUB_LIFE_ALL_WELL : CLUB_LIFE_IN_TROUBLE;
}

static bool life_quiet(int64_t seconds) {
    int64_t run_s = seconds < CLUB_LIFE_DAY_S ? seconds : CLUB_LIFE_DAY_S;
    hostsim_advance(&club_sim_host, (uint64_t)(seconds - run_s) * 1000u);
    return life_done(club_life_pass((uint64_t)run_s), "run on");
}

static bool life_plan(const char *key, const char *post, int64_t due_utc) {
    if (!life_done(club_life_approve(post), "approve")) return false;
    if (!life_done(club_life_schedule_at(post, due_utc), "schedule")) return false;
    return club_life_book_plan(key, post, due_utc);
}

static void life_post_key(char key[LIFE_NAME_BYTES]) {
    (void)snprintf(key, LIFE_NAME_BYTES, "post-%02u", (unsigned)life_now.posts);
}

static bool life_post(int64_t after_s) {
    char key[LIFE_NAME_BYTES];
    life_now.posts++;
    life_post_key(key);
    if (!life_done(club_life_compose(key, CLUB_LIFE_DAY_S, life_now.last_post), "compose")) return false;
    if (!life_plan(key, life_now.last_post, life_true_s() + after_s)) return false;
    return after_s > LIFE_SOON_S || life_quiet(LIFE_POST_PASS_S);
}

static bool life_withdraw(int64_t amount) {
    char key[LIFE_NAME_BYTES];
    (void)amount;
    life_post_key(key);
    return life_done(club_life_withdraw(life_now.last_post), "withdraw") && club_life_book_take_back(key);
}

static bool life_clock(int64_t wrong_s) {
    int64_t true_ms = club_life_true_ms();
    uint16_t rest_ms = 0;
    life_now.clock_wrong = wrong_s != 0;
    life_now.clock_unknown = wrong_s == LIFE_CLOCK_LOST;
    if (wrong_s == LIFE_CLOCK_LOST) {
        club_sim_host.clock.wall_synced = false;
        return true;
    }
    if (!posting_values_narrow_u16((uint64_t)(true_ms % 1000), &rest_ms)) return false;
    simclock_wall_set(&club_sim_host.clock, true_ms / 1000 + wrong_s, rest_ms);
    return true;
}

static bool life_take_over(void) {
    if (life_now.clock_unknown) return life_quiet(LIFE_SYNC_S);
    return life_done(club_life_call("sync", "\"action\":\"run\""), "sync") && life_quiet(LIFE_SYNC_S);
}

static bool life_event(int64_t wrong_s) {
    int64_t today = (life_true_s() - HOSTSIM_WALL_START) / CLUB_LIFE_DAY_S;
    uint32_t number = life_now.events + 1u;
    uint32_t move = 0;
    while (4 + (int64_t)number + 2 * (int64_t)move < today + LIFE_EVENT_LEAD_DAYS) move++;
    if (number > CLUB_ORDER_EVENTS || 4u + number + 2u * move > LIFE_LAST_DAY) {
        return club_life_blame("the row", "has no room for one more event");
    }
    life_now.events = number;
    life_now.event_starts[number] = club_order_start_of(number, move);
    club_order_world_set(number, move, "published");
    if (wrong_s == 0) return life_take_over();
    return life_done(club_order_publish_at(club_life_wall() + wrong_s), "sync") && life_clock(0);
}

static bool life_event_post(uint32_t number, char post[CLUB_LIFE_POST_CHARS]) {
    uint8_t event_id[16];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    club_order_id(event_id, number);
    if (!drafting_post_id(event_id, LIFE_CHANNEL, "en", post_id)) return false;
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(post + 2u * index, 3, "%02x", (unsigned)post_id[index]);
    }
    return true;
}

static bool life_draft(uint32_t number, char name[LIFE_NAME_BYTES], char post[CLUB_LIFE_POST_CHARS]) {
    (void)snprintf(name, LIFE_NAME_BYTES, "Night %02u", (unsigned)number);
    return (life_event_post(number, post) && club_life_show(post)) || club_life_blame(name, "has no draft");
}

static bool life_cancel(int64_t amount) {
    char name[LIFE_NAME_BYTES];
    (void)amount;
    (void)snprintf(name, sizeof name, "Night %02u", (unsigned)life_now.events);
    club_order_world_set(life_now.events, 0, "cancelled");
    return life_take_over() && club_life_book_take_back(name);
}

static bool life_post_the_event(int64_t after_s) {
    char name[LIFE_NAME_BYTES];
    char post[CLUB_LIFE_POST_CHARS];
    return life_draft(life_now.events, name, post) && life_plan(name, post, life_true_s() + after_s);
}

static bool life_key(int64_t has) {
    life_now.has = CLUB_LIFE_HAS_CALENDAR | (has != 0 ? CLUB_LIFE_HAS_KEY : 0u);
    return life_done(club_life_restart(life_now.has), "restart");
}

static bool life_side(int64_t side) {
    static const club_life_side sides[] = {
        CLUB_LIFE_SIDE_WELL, CLUB_LIFE_SIDE_401, CLUB_LIFE_SIDE_403, CLUB_LIFE_SIDE_503, CLUB_LIFE_SIDE_LOST,
    };
    for (uint32_t index = 0; index < sizeof sides / sizeof sides[0]; index++) {
        if ((int64_t)sides[index] != side) continue;
        club_life_telegram.side = sides[index];
        return true;
    }
    return false;
}

static bool life_switch(int64_t enabled) {
    life_now.switched_off = enabled == 0;
    return life_done(club_life_switch(enabled != 0), "switch");
}

static bool life_restart(int64_t crash) {
    if (crash == 0) return life_done(club_sim_stopped() && club_sim_again(), "restart");
    hostsim_crash(&club_sim_host);
    return life_done(club_sim_again(), "start after a crash");
}

static bool life_down(int64_t seconds) {
    life_now.was_down = true;
    if (!life_done(club_sim_stopped(), "stop")) return false;
    hostsim_advance(&club_sim_host, (uint64_t)seconds * 1000u);
    return life_done(club_sim_again(), "start") && life_quiet(LIFE_POST_PASS_S);
}

static const life_step_row life_steps[] = {
    [QUIET_HOUR] = {"QUIET_HOUR", life_quiet, CLUB_LIFE_HOUR_S},
    [QUIET_DAY] = {"QUIET_DAY", life_quiet, CLUB_LIFE_DAY_S},
    [QUIET_25_DAYS] = {"QUIET_25_DAYS", life_quiet, 25 * CLUB_LIFE_DAY_S},
    [POST_NOW] = {"POST_NOW", life_post, LIFE_SOON_S},
    [POST_IN_AN_HOUR] = {"POST_IN_AN_HOUR", life_post, CLUB_LIFE_HOUR_S},
    [WITHDRAW_THE_POST] = {"WITHDRAW_THE_POST", life_withdraw, 0},
    [NEW_EVENT] = {"NEW_EVENT", life_event, 0},
    [NEW_EVENT_STAMPED_300_DAYS_AHEAD] = {"NEW_EVENT_STAMPED_300_DAYS_AHEAD", life_event, 300 * CLUB_LIFE_DAY_S},
    [POST_THE_EVENT] = {"POST_THE_EVENT", life_post_the_event, LIFE_SOON_S},
    [CANCEL_THE_EVENT] = {"CANCEL_THE_EVENT", life_cancel, 0},
    [KEY_GONE] = {"KEY_GONE", life_key, 0},
    [KEY_BACK] = {"KEY_BACK", life_key, 1},
    [SIDE_SAYS_401] = {"SIDE_SAYS_401", life_side, CLUB_LIFE_SIDE_401},
    [SIDE_SAYS_403] = {"SIDE_SAYS_403", life_side, CLUB_LIFE_SIDE_403},
    [SIDE_SAYS_503] = {"SIDE_SAYS_503", life_side, CLUB_LIFE_SIDE_503},
    [SIDE_LOSES_ANSWERS] = {"SIDE_LOSES_ANSWERS", life_side, CLUB_LIFE_SIDE_LOST},
    [SIDE_WELL] = {"SIDE_WELL", life_side, CLUB_LIFE_SIDE_WELL},
    [SWITCH_OFF] = {"SWITCH_OFF", life_switch, 0},
    [SWITCH_ON] = {"SWITCH_ON", life_switch, 1},
    [RESTART] = {"RESTART", life_restart, 0},
    [CRASH] = {"CRASH", life_restart, 1},
    [SERVER_DOWN_HALF_AN_HOUR] = {"SERVER_DOWN_HALF_AN_HOUR", life_down, CLUB_LIFE_HOUR_S / 2},
    [SERVER_DOWN_3_HOURS] = {"SERVER_DOWN_3_HOURS", life_down, 3 * CLUB_LIFE_HOUR_S},
    [CLOCK_300_DAYS_AHEAD] = {"CLOCK_300_DAYS_AHEAD", life_clock, 300 * CLUB_LIFE_DAY_S},
    [CLOCK_AN_HOUR_BACK] = {"CLOCK_AN_HOUR_BACK", life_clock, -CLUB_LIFE_HOUR_S},
    [CLOCK_UNKNOWN] = {"CLOCK_UNKNOWN", life_clock, LIFE_CLOCK_LOST},
    [CLOCK_RIGHT] = {"CLOCK_RIGHT", life_clock, 0},
};

static bool life_every_event_has_a_draft(void) {
    char name[LIFE_NAME_BYTES];
    char post[CLUB_LIFE_POST_CHARS];
    for (uint32_t number = 2; number <= life_now.events; number++) {
        if (life_now.event_starts[number] > life_true_s() && !life_draft(number, name, post)) return false;
    }
    return true;
}

static bool life_setup(void) {
    life_now = (life_club){.has = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_KEY};
    if (!club_life_start(life_now.has)) return club_life_blame("the club", "it does not start");
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) {
        if (!club_life_setup(number)) return club_life_blame("a set-up call", club_life_reply());
    }
    if (!club_life_call("posting", "\"action\":\"route_set\",\"route_id\":11,\"channel\":10,\"brand\":1,\"kind_mask\":1,"
                                   "\"enabled\":true,\"lang\":\"en\"")) return club_life_blame("route_set", club_life_reply());
    return life_switch(1);
}

static bool life_taken_back(void) {
    char post[CLUB_LIFE_POST_CHARS];
    if (!life_done(club_life_compose("never-approved", CLUB_LIFE_DAY_S, post), "compose")) return false;
    if (!life_done(club_life_compose("withdrawn", CLUB_LIFE_DAY_S, post), "compose")) return false;
    if (!life_done(club_life_approve(post) && club_life_schedule(post, LIFE_POST_PASS_S), "approve and schedule")) return false;
    if (!life_done(club_life_withdraw(post), "withdraw")) return false;
    if (!life_event(0) || !life_event_post(life_now.events, post)) return false;
    if (!life_done(club_life_approve(post) && club_life_schedule(post, LIFE_POST_PASS_S), "approve and schedule")) return false;
    return life_cancel(0);
}

static bool life_repair(void) {
    life_now.was_down = false;
    club_life_telegram.side = CLUB_LIFE_SIDE_WELL;
    if (life_now.clock_wrong) (void)life_clock(0);
    if ((life_now.has & CLUB_LIFE_HAS_KEY) == 0u && !life_key(1)) return false;
    if ((life_now.switched_off || club_life_stopped()) && !life_switch(1)) return false;
    return life_quiet(LIFE_POST_PASS_S) && club_life_book_look(CLUB_LIFE_ALL_WELL);
}

static bool life_goes_on(void) {
    if (!life_event(0) || !life_every_event_has_a_draft()) return false;
    if (!life_post_the_event(LIFE_SOON_S) || !life_post(LIFE_SOON_S)) return false;
    return club_life_book_look(CLUB_LIFE_ALL_WELL) && club_life_book_close();
}

static bool life_same_after_restart(void) {
    uint32_t sends = club_life_telegram.sends;
    if (!club_order_same_after_restart()) return club_life_blame("the state", "differs after a restart or a replay");
    if (!life_quiet(LIFE_POST_PASS_S)) return false;
    return club_life_telegram.sends == sends || club_life_blame("the last restart", "sent something again");
}

static bool life_take(club_life_step step) {
    club_life_mood before = life_mood();
    life_now.was_down = false;
    if (!life_steps[step].act(life_steps[step].amount)) return false;
    return club_life_book_look(before > life_mood() ? before : life_mood());
}

static const char *life_told(uint32_t number, const char *name) {
    (void)snprintf(life_report, sizeof life_report, "%s (step %u, %s)", club_life_fault(), (unsigned)number, name);
    return life_report;
}

const char *club_life_play(const club_life_row *row) {
    uint32_t number = 0;
    club_life_book_open();
    if (!life_setup() || !life_taken_back()) return life_told(0, "the opening");
    while (number < CLUB_LIFE_STEPS && row->steps[number] != THE_END) {
        club_life_step step = row->steps[number];
        number++;
        if (!life_take(step)) return life_told(number, life_steps[step].name);
    }
    if (!life_repair()) return life_told(number + 1u, "the repair");
    if (!life_goes_on()) return life_told(number + 2u, "the next post and draft");
    if (!life_same_after_restart()) return life_told(number + 3u, "the last restart");
    return "";
}
