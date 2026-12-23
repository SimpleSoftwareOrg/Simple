#include "apps/club/app/tests/club_life_twins.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_order_kit.h"

enum {
    LIFE_TWINS_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES | CLUB_LIFE_HAS_GOOGLE | CLUB_LIFE_HAS_KEY |
                     CLUB_LIFE_HAS_FACEBOOK,
    LIFE_TWINS_GENERAL_CALLS = 14,
    LIFE_TWINS_FIRST_DAY = 5,
    LIFE_TWINS_WEEK_DAYS = 7,
    LIFE_TWINS_EVENING_S = 36000,
    LIFE_TWINS_NIGHT_S = 28800,
    LIFE_TWINS_ARGUMENTS = 256,
    LIFE_TWINS_NONE = 1000
};

const char club_life_twins_title[] = "Blue Party";
static const char life_twins_new_title[] = "Red Party";
static club_order_words life_twins_words[CLUB_LIFE_THIS_WEEK + 1];
static char life_twins_arguments[LIFE_TWINS_ARGUMENTS];
static uint8_t life_twins_channel;

static const char life_twins_route[] =
    "\"action\":\"route_set\",\"route_id\":11,\"channel\":10,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\"";
static const char life_twins_pictures[] =
    "\"action\":\"image_base_set\",\"base_url\":\"https://media.club.example/events/\"";
static const char life_twins_no_batch[] = "\"action\":\"rule_set\",\"kind\":\"week_batch_remove\",\"channel\":3";

static void life_twins_event(uint32_t number) {
    club_order_words *words = &life_twins_words[number];
    int64_t day = LIFE_TWINS_FIRST_DAY + (int64_t)(number - 1u) * LIFE_TWINS_WEEK_DAYS;
    *words = (club_order_words){.name = club_life_twins_title, .short_en = "", .short_bg = "", .dress_en = "", .dress_bg = "",
                                .variant = "cover", .picture = "blue.jpg"};
    words->start_utc = HOSTSIM_WALL_START + day * CLUB_LIFE_DAY_S + LIFE_TWINS_EVENING_S;
    words->end_utc = words->start_utc + LIFE_TWINS_NIGHT_S;
    club_order_world_words(number, words);
    club_order_world_set(number, 0, "published");
}

static bool life_twins_sync(void) {
    return club_life_call("sync", "\"action\":\"run\"") && club_life_pass(CLUB_LIFE_TWINS_MINUTE_S);
}

static bool life_twins_google(void) {
    return club_life_google_setup() && club_life_call("posting", life_twins_no_batch);
}

static bool life_twins_telegram(void) {
    for (uint32_t number = LIFE_TWINS_GENERAL_CALLS; number < CLUB_LIFE_SETUP_CALLS; number++) {
        if (!club_life_setup(number)) return false;
    }
    return club_life_call("posting", life_twins_pictures) && club_life_call("posting", life_twins_route) && club_life_switch(true);
}

static bool life_twins_start(void) {
    if (!club_life_start(LIFE_TWINS_HAS)) return false;
    for (uint32_t number = 0; number < LIFE_TWINS_GENERAL_CALLS; number++) {
        if (!club_life_setup(number)) return false;
    }
    life_twins_event(CLUB_LIFE_LAST_WEEK);
    life_twins_event(CLUB_LIFE_THIS_WEEK);
    return true;
}

static bool life_twins_channel_setup(void) {
    if (life_twins_channel == CLUB_LIFE_TWINS_FACEBOOK) return club_life_facebook_setup();
    return life_twins_channel == CLUB_LIFE_TWINS_GOOGLE ? life_twins_google() : life_twins_telegram();
}

bool club_life_twins_open(uint8_t channel) {
    life_twins_channel = channel;
    if (!life_twins_start()) return false;
    if (!life_twins_channel_setup()) return false;
    return life_twins_sync();
}

bool club_life_twins_both(void) {
    life_twins_channel = CLUB_LIFE_TWINS_GOOGLE;
    return life_twins_start() && life_twins_google() && life_twins_telegram() && life_twins_sync();
}

static bool life_twins_post(uint32_t number, char post[CLUB_LIFE_POST_CHARS]) {
    return club_life_event_post(number, life_twins_channel, "en", post);
}

bool club_life_twins_plan_in(uint32_t number, uint32_t seconds) {
    char post[CLUB_LIFE_POST_CHARS];
    return life_twins_post(number, post) && club_life_approve(post) && club_life_schedule(post, seconds);
}

bool club_life_twins_plan(uint32_t number) {
    return club_life_twins_plan_in(number, CLUB_LIFE_TWINS_SOON_S);
}

bool club_life_twins_now(uint32_t number) {
    char post[CLUB_LIFE_POST_CHARS];
    if (!life_twins_post(number, post)) return false;
    (void)snprintf(life_twins_arguments, sizeof life_twins_arguments,
                   "\"action\":\"schedule\",\"post_id\":\"%s\",\"at\":\"now\"", post);
    return club_life_call("posting", life_twins_arguments);
}

bool club_life_twins_edit(uint32_t number, const char *text) {
    char post[CLUB_LIFE_POST_CHARS];
    if (!life_twins_post(number, post)) return false;
    (void)snprintf(life_twins_arguments, sizeof life_twins_arguments,
                   "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"%s\"", post, text);
    return club_life_call("posting", life_twins_arguments) && club_life_approve(post);
}

bool club_life_twins_again(uint32_t number, const char *text) {
    char post[CLUB_LIFE_POST_CHARS];
    if (!life_twins_post(number, post) || !club_life_withdraw(post)) return false;
    return club_life_pass(CLUB_LIFE_TWINS_MINUTE_S) && club_life_twins_edit(number, text) && club_life_twins_now(number);
}

bool club_life_twins_cancel(uint32_t number) {
    club_order_world_set(number, 0, "cancelled");
    return life_twins_sync();
}

bool club_life_twins_move(uint32_t number) {
    life_twins_words[number].start_utc += CLUB_LIFE_HOUR_S;
    life_twins_words[number].end_utc += CLUB_LIFE_HOUR_S;
    return life_twins_sync();
}

bool club_life_twins_rename(uint32_t number) {
    life_twins_words[number].name = life_twins_new_title;
    club_order_world_name(number, life_twins_new_title);
    return life_twins_sync();
}

bool club_life_twins_id(uint32_t number, char post[CLUB_LIFE_POST_CHARS]) {
    return life_twins_post(number, post);
}

bool club_life_twins_quiet(uint32_t seconds) {
    hostsim_advance(&club_sim_host, (uint64_t)seconds * 1000u);
    return club_life_pass(CLUB_LIFE_TWINS_MINUTE_S);
}

bool club_life_twins_last_week(void) {
    if (!club_life_twins_plan(CLUB_LIFE_LAST_WEEK) || !club_life_pass(2u * CLUB_LIFE_TWINS_SOON_S)) return false;
    return club_life_twins_online(CLUB_LIFE_LAST_WEEK) == 1u &&
           club_life_twins_quiet(LIFE_TWINS_WEEK_DAYS * CLUB_LIFE_DAY_S) && club_life_pass(CLUB_LIFE_HOUR_S);
}

bool club_life_twins_restart(void) {
    return club_life_restart(LIFE_TWINS_HAS);
}

bool club_life_twins_switch(bool enabled) {
    if (life_twins_channel == CLUB_LIFE_TWINS_TELEGRAM) return club_life_switch(enabled);
    (void)snprintf(life_twins_arguments, sizeof life_twins_arguments,
                   "\"action\":\"switch_set\",\"channel\":%u,\"enabled\":%s,\"old_publisher_stopped\":true",
                   (unsigned)life_twins_channel, enabled ? "true" : "false");
    return club_life_call("posting", life_twins_arguments);
}

uint32_t club_life_twins_text(const char *words) {
    if (life_twins_channel == CLUB_LIFE_TWINS_TELEGRAM) return club_life_telegram_online(words);
    if (life_twins_channel == CLUB_LIFE_TWINS_FACEBOOK) return club_life_facebook_online(words);
    return club_life_google_online(words);
}

static const char *const life_twins_bands[] = {"", "Band 01", "Band 02"};

uint32_t club_life_twins_message(uint32_t number) {
    return life_twins_channel == CLUB_LIFE_TWINS_TELEGRAM ? club_life_telegram_number(life_twins_bands[number]) : 0u;
}

void club_life_twins_by_hand(uint32_t number) {
    if (life_twins_channel == CLUB_LIFE_TWINS_TELEGRAM) club_life_telegram_by_hand(life_twins_bands[number]);
    else if (life_twins_channel == CLUB_LIFE_TWINS_FACEBOOK) club_life_facebook_by_hand(life_twins_bands[number]);
    else club_life_google_by_hand(life_twins_bands[number]);
}

uint32_t club_life_twins_looks(void) {
    return club_life_google.others + club_life_facebook.looks;
}

uint32_t club_life_twins_online(uint32_t number) {
    if (number > CLUB_LIFE_THIS_WEEK) return LIFE_TWINS_NONE;
    return club_life_twins_text(life_twins_bands[number]);
}

bool club_life_twins_show(uint32_t number, const char *words) {
    char post[CLUB_LIFE_POST_CHARS];
    return life_twins_post(number, post) && club_life_show(post) && strstr(club_life_reply(), words) != NULL;
}

uint32_t club_life_twins_rows(const char *list, const char *words) {
    uint32_t rows = 0;
    return club_life_list_count(list, words, &rows) ? rows : LIFE_TWINS_NONE;
}

bool club_life_twins_calm(void) {
    return club_life_told("\"action\":\"alerts\"", "alerts: 0");
}

void club_life_twins_refuse_deletes(bool refuse) {
    club_life_telegram.refuse_deletes = refuse;
    club_life_google.refuse_deletes = refuse;
    club_life_facebook.refuse_deletes = refuse;
}

void club_life_twins_well(void) {
    club_life_telegram.side = CLUB_LIFE_SIDE_WELL;
    club_life_twins_refuse_deletes(false);
    club_life_google.refuse_status = 0;
    club_life_google.retry_after_s = 0;
    club_life_google.not_reached = 0;
    club_life_google.lose_posts = 0;
    club_life_google.lost_status = 0;
    club_life_google.cut_answers = 0;
    club_life_google.lose_changes = 0;
    club_life_google.late_looks = 0;
    club_life_google.new_state = NULL;
    club_life_facebook.lose_posts = 0;
    club_life_facebook.lose_changes = 0;
    club_life_facebook.not_reached = 0;
    club_life_facebook.late_looks = 0;
}
