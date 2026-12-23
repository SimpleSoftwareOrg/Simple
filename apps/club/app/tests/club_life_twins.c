#include "apps/club/app/tests/club_life_twins.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_hands.h"
#include "apps/club/app/tests/club_order_kit.h"

enum {
    LIFE_TWINS_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES | CLUB_LIFE_HAS_GOOGLE | CLUB_LIFE_HAS_KEY |
                     CLUB_LIFE_HAS_FACEBOOK | CLUB_LIFE_HAS_HANDS,
    LIFE_TWINS_GENERAL_CALLS = 14,
    LIFE_TWINS_FIRST_DAY = 5,
    LIFE_TWINS_WEEK_DAYS = 7,
    LIFE_TWINS_HOURS = 8,
    LIFE_TWINS_ZONE_H = 2,
    LIFE_TWINS_DAY_H = 24,
    LIFE_TWINS_EVENING_S = 36000,
    LIFE_TWINS_NIGHT_S = 28800,
    LIFE_TWINS_ARGUMENTS = 256,
    LIFE_TWINS_NONE = 1000
};

typedef struct life_twins_shown {
    char *body;
    size_t room;
} life_twins_shown;

const char club_life_twins_title[] = "Blue Party";
static const char life_twins_new_title[] = "Red Party";
static char life_twins_told_hours[8];
static char life_twins_told_title[32];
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
    if (life_twins_channel == CLUB_LIFE_TWINS_VIBER) return club_life_hands_viber();
    if (life_twins_channel == CLUB_LIFE_TWINS_INSTAGRAM) return club_life_hands_instagram();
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

bool club_life_twins_draft(uint32_t number, const char *text) {
    char post[CLUB_LIFE_POST_CHARS];
    if (!life_twins_post(number, post)) return false;
    (void)snprintf(life_twins_arguments, sizeof life_twins_arguments,
                   "\"action\":\"edit\",\"post_id\":\"%s\",\"text\":\"%s\"", post, text);
    return club_life_call("posting", life_twins_arguments);
}

bool club_life_twins_edit(uint32_t number, const char *text) {
    char post[CLUB_LIFE_POST_CHARS];
    return club_life_twins_draft(number, text) && life_twins_post(number, post) && club_life_approve(post);
}

bool club_life_twins_again(uint32_t number, const char *text) {
    char post[CLUB_LIFE_POST_CHARS];
    if (!life_twins_post(number, post) || !club_life_withdraw(post)) return false;
    return club_life_pass(CLUB_LIFE_TWINS_MINUTE_S) && club_life_twins_edit(number, text) && club_life_twins_now(number);
}

bool club_life_twins_picture(uint32_t number, const char *picture) {
    life_twins_words[number].picture = picture;
    club_order_world_words(number, &life_twins_words[number]);
    club_order_world_set(number, 0, "published");
    return life_twins_sync();
}

bool club_life_twins_prefix(const char *prefix) {
    (void)snprintf(life_twins_arguments, sizeof life_twins_arguments,
                   "\"action\":\"rule_set\",\"kind\":\"image_form\",\"channel\":%u,\"prefix\":\"%s\"", (unsigned)life_twins_channel, prefix);
    return club_life_call("posting", life_twins_arguments);
}

bool club_life_twins_cancel(uint32_t number) {
    club_order_world_set(number, 0, "cancelled");
    return life_twins_sync();
}

bool club_life_twins_move_by(uint32_t number, uint32_t seconds) {
    life_twins_words[number].start_utc += seconds;
    life_twins_words[number].end_utc += seconds;
    return life_twins_sync();
}

bool club_life_twins_move(uint32_t number) {
    return club_life_twins_move_by(number, CLUB_LIFE_HOUR_S);
}

int64_t club_life_twins_start(uint32_t number) {
    return life_twins_words[number].start_utc;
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

static uint32_t life_twins_place(const char *message) {
    static const uint32_t firsts[] = {
        [CLUB_LIFE_TWINS_GOOGLE] = 1, [CLUB_LIFE_TWINS_FACEBOOK] = 9001, [CLUB_LIFE_TWINS_TELEGRAM] = 42};
    const char *last = strrchr(message, '_');
    const char *digits = strpbrk(last == NULL ? message : last, "0123456789");
    unsigned number = 0;
    if (digits == NULL || sscanf(digits, "%u", &number) != 1) return LIFE_TWINS_NONE;
    return number < firsts[life_twins_channel] ? LIFE_TWINS_NONE : number - firsts[life_twins_channel];
}

bool club_life_twins_remove(const char *message) {
    uint32_t place = life_twins_place(message);
    if (life_twins_channel == CLUB_LIFE_TWINS_VIBER || life_twins_channel == CLUB_LIFE_TWINS_INSTAGRAM) return true;
    if (life_twins_channel == CLUB_LIFE_TWINS_TELEGRAM && place < club_life_telegram.sends) {
        club_life_telegram.asked[place].online = false;
    } else if (life_twins_channel == CLUB_LIFE_TWINS_GOOGLE && place < club_life_google.posts) {
        club_life_google.made[place].gone = true;
    } else if (life_twins_channel == CLUB_LIFE_TWINS_FACEBOOK && place < club_life_facebook.posts) {
        club_life_facebook.made[place].gone = true;
    } else {
        return false;
    }
    return true;
}

static life_twins_shown life_twins_at(uint32_t place) {
    life_twins_shown shown = {NULL, 0};
    if (life_twins_channel == CLUB_LIFE_TWINS_TELEGRAM && place < club_life_telegram.sends) {
        club_life_asked *asked = &club_life_telegram.asked[place];
        if (asked->online) shown = (life_twins_shown){asked->body, sizeof asked->body};
    } else if (life_twins_channel == CLUB_LIFE_TWINS_GOOGLE && place < club_life_google.posts) {
        club_life_google_post *made = &club_life_google.made[place];
        if (!made->gone) shown = (life_twins_shown){made->body, sizeof made->body};
    } else if (life_twins_channel == CLUB_LIFE_TWINS_FACEBOOK && place < club_life_facebook.posts) {
        club_life_facebook_post *made = &club_life_facebook.made[place];
        if (!made->gone) shown = (life_twins_shown){made->text, sizeof made->text};
    }
    return shown;
}

static bool life_twins_swap(const life_twins_shown *shown, const char *field, const char *text) {
    static char after[CLUB_LIFE_GOOGLE_BODY];
    char *place = strstr(shown->body, field);
    size_t head;
    if (place == NULL) return false;
    place += strlen(field);
    head = (size_t)(place - shown->body);
    (void)snprintf(after, sizeof after, "%s", place + strcspn(place, "\""));
    if (head + strlen(text) + strlen(after) >= shown->room) return false;
    (void)snprintf(place, shown->room - head, "%s%s", text, after);
    return true;
}

static void life_twins_plain(const char *text, const life_twins_shown *shown) {
    static const char line[] = "\\u000a";
    size_t used = 0;
    for (const char *letter = text; *letter != '\0' && used + 1u < shown->room; letter++) {
        bool ends = strncmp(letter, line, strlen(line)) == 0;
        shown->body[used] = *letter;
        if (ends) shown->body[used] = '\n';
        if (ends) letter += strlen(line) - 1u;
        used++;
    }
    shown->body[used] = '\0';
}

static bool life_twins_correct_time(const life_twins_shown *shown) {
    const uint32_t number = strstr(shown->body, life_twins_bands[CLUB_LIFE_LAST_WEEK]) != NULL ? CLUB_LIFE_LAST_WEEK : CLUB_LIFE_THIS_WEEK;
    const int64_t hour = (life_twins_words[number].start_utc / CLUB_LIFE_HOUR_S + LIFE_TWINS_ZONE_H) % LIFE_TWINS_DAY_H;
    char hours[LIFE_TWINS_HOURS];
    (void)snprintf(hours, sizeof hours, "%" PRId64 ",", hour);
    return life_twins_swap(shown, "\"startTime\":{\"hours\":", hours);
}

void club_life_twins_told(const char *hours, const char *title) {
    (void)snprintf(life_twins_told_hours, sizeof life_twins_told_hours, "%s", hours);
    (void)snprintf(life_twins_told_title, sizeof life_twins_told_title, "%s", title);
}

bool club_life_twins_is_as_told(const char *words) {
    char start[48];
    (void)snprintf(start, sizeof start, "\"startTime\":{\"hours\":%s", life_twins_told_hours);
    if (life_twins_channel != CLUB_LIFE_TWINS_GOOGLE || life_twins_told_hours[0] == '\0') return club_life_twins_text(words) > 0u;
    for (uint32_t place = 0; place < CLUB_LIFE_GOOGLE_POSTS; place++) {
        life_twins_shown shown = life_twins_at(place);
        if (shown.body == NULL || strstr(shown.body, words) == NULL || strstr(shown.body, start) == NULL) continue;
        if (strstr(shown.body, life_twins_told_title) != NULL) return true;
    }
    return false;
}

static bool life_twins_start_as_told(const life_twins_shown *shown) {
    if (life_twins_told_hours[0] == '\0') return life_twins_correct_time(shown);
    return life_twins_swap(shown, "\"startTime\":{\"hours\":", life_twins_told_hours);
}

static bool life_twins_title_as_told(const life_twins_shown *shown, const char *text) {
    const char *title = strstr(text, life_twins_new_title) != NULL ? life_twins_new_title : life_twins_told_title;
    return title[0] == '\0' || life_twins_swap(shown, "\"title\":\"", title);
}

static bool life_twins_correct_one(const life_twins_shown *shown, const char *text) {
    if (life_twins_channel == CLUB_LIFE_TWINS_TELEGRAM) {
        return life_twins_swap(shown, "\"caption\":\"", text) || life_twins_swap(shown, "\"text\":\"", text);
    }
    if (life_twins_channel == CLUB_LIFE_TWINS_GOOGLE) {
        return life_twins_swap(shown, "\"summary\":\"", text) && life_twins_start_as_told(shown) &&
               life_twins_title_as_told(shown, text);
    }
    life_twins_plain(text, shown);
    return true;
}

bool club_life_twins_correct(uint32_t number, const char *text) {
    for (uint32_t place = 0; place < CLUB_LIFE_GOOGLE_POSTS; place++) {
        life_twins_shown shown = life_twins_at(place);
        if (shown.body != NULL && strstr(shown.body, life_twins_bands[number]) != NULL) return life_twins_correct_one(&shown, text);
    }
    return false;
}

bool club_life_twins_correct_named(const char *message, const char *text) {
    life_twins_shown shown = life_twins_at(life_twins_place(message));
    return shown.body != NULL && life_twins_correct_one(&shown, text);
}

bool club_life_twins_has_old_title(uint32_t number) {
    for (uint32_t place = 0; place < CLUB_LIFE_GOOGLE_POSTS; place++) {
        life_twins_shown shown = life_twins_at(place);
        if (shown.body == NULL || strstr(shown.body, life_twins_bands[number]) == NULL) continue;
        if (strstr(shown.body, club_life_twins_title) != NULL) return true;
    }
    return false;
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
