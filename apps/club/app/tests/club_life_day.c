#include "apps/club/app/tests/club_life_day.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_order_kit.h"

enum {
    LIFE_DAY_NAME = 24,
    LIFE_DAY_PICTURE = 32,
    LIFE_DAY_SYNC_S = 60,
    LIFE_DAY_SETTINGS = 14,
    LIFE_DAY_TERM = 11,
    LIFE_DAY_NIGHTS_A_WEEK = 5,
    LIFE_DAY_FIRST_NIGHT = 5,
    LIFE_DAY_FAR_AWAY = 43,
    LIFE_DAY_EVENING_S = 36000,
    LIFE_DAY_NIGHT_S = 28800,
    LIFE_DAY_TEXT = 768,
    LIFE_DAY_JANUARY = 31,
    LIFE_DAY_FIRST = 15
};

typedef struct life_day_night {
    char name[LIFE_DAY_NAME];
    char wide[LIFE_DAY_PICTURE];
    char poster[LIFE_DAY_PICTURE];
    club_order_words words;
} life_day_night;

static char life_day_text[LIFE_DAY_TEXT];
static char life_day_line[LIFE_DAY_TEXT];
static life_day_night life_day_nights[CLUB_LIFE_DAY_FAR + 1];

static const char *const life_day_calls[CLUB_LIFE_DAY_CALLS] = {
    "\"action\":\"image_base_set\",\"base_url\":\"https://media.club.example/events/\"",
    "\"action\":\"channel_set\",\"channel\":3,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"google_posts\"",
    "\"action\":\"channel_desc_set\",\"channel\":3,\"mode\":1,\"enabled\":true,\"langs\":[\"en\"],\"name\":\"google_posts\","
    "\"service\":3,\"outcome_class\":1,\"flags\":19,\"text_max_chars\":1500,\"caption_max_chars\":1500,\"image_min\":1,\"image_max\":1",
    "\"action\":\"route_set\",\"route_id\":3,\"channel\":3,\"brand\":0,\"kind_mask\":15,\"enabled\":false,\"lang\":\"en\"",
    "\"action\":\"route_ids_set\",\"route_id\":3,\"channel\":3,\"destinations\":[{\"kind\":3,\"value\":\"100001\"},"
    "{\"kind\":4,\"value\":\"200002\"},{\"kind\":8,\"value\":\"https://club.example/events/\"}]",
    "\"action\":\"rule_set\",\"kind\":\"route_form\",\"route_id\":3,\"channel\":3,\"parts\":[],\"date_style\":\"short\","
    "\"image_max\":1,\"variants\":[\"google\",\"landscape-text\"]",
    "\"action\":\"rule_set\",\"kind\":\"image_form\",\"channel\":3,"
    "\"prefix\":\"cdn-cgi/image/width=1200,height=900,fit=pad,background=black,quality=90,format=jpeg/\"",
    "\"action\":\"rule_set\",\"kind\":\"cadence\",\"channel\":3,\"pref_hour\":12,\"pref_minute\":0,\"quiet_weekdays\":0,"
    "\"order_rank\":0,\"lead_s\":86400,\"max_per_day\":2",
    "\"action\":\"rule_set\",\"kind\":\"week_batch_add\",\"channel\":3",
    "\"action\":\"route_set\",\"route_id\":3,\"channel\":3,\"brand\":0,\"kind_mask\":15,\"enabled\":true,\"lang\":\"en\"",
};

bool club_life_day_settings(void) {
    for (uint32_t number = 0; number < LIFE_DAY_SETTINGS; number++) {
        if (number != LIFE_DAY_TERM && !club_life_setup(number)) return false;
    }
    return true;
}

bool club_life_day_step_three(void) {
    for (uint32_t number = 0; number < CLUB_LIFE_DAY_CALLS; number++) {
        if (club_life_call("posting", life_day_calls[number])) continue;
        (void)fprintf(stderr, "step 3, call %u: %s\n", (unsigned)number, club_life_reply());
        return false;
    }
    return true;
}

int64_t club_life_day_start_of(uint32_t number) {
    uint32_t night = number - 1u;
    uint32_t day = LIFE_DAY_FIRST_NIGHT + 7u * (night / LIFE_DAY_NIGHTS_A_WEEK) + night % LIFE_DAY_NIGHTS_A_WEEK;
    if (number == CLUB_LIFE_DAY_FAR) day = LIFE_DAY_FAR_AWAY;
    return HOSTSIM_WALL_START + (int64_t)day * CLUB_LIFE_DAY_S + LIFE_DAY_EVENING_S;
}

void club_life_day_event(uint32_t number) {
    life_day_night *night = &life_day_nights[number];
    bool has_wide = number != CLUB_LIFE_DAY_POSTER_ONLY && number != CLUB_LIFE_DAY_NO_PICTURE;
    (void)snprintf(night->name, sizeof night->name, "Night %02u", (unsigned)number);
    (void)snprintf(night->wide, sizeof night->wide, "night-%02u-google.webp", (unsigned)number);
    (void)snprintf(night->poster, sizeof night->poster, "night-%02u.webp", (unsigned)number);
    night->words = (club_order_words){.name = night->name, .short_en = "Come early.", .short_bg = "", .dress_en = "", .dress_bg = "",
                                      .variant = "landscape-text", .second_variant = "google"};
    if (number != CLUB_LIFE_DAY_NO_PICTURE) night->words.picture = night->poster;
    if (has_wide) night->words.second_picture = night->wide;
    night->words.start_utc = club_life_day_start_of(number);
    night->words.end_utc = night->words.start_utc + LIFE_DAY_NIGHT_S;
    club_order_world_words(number, &night->words);
    club_order_world_set(number, 0, "published");
}

void club_life_day_move(uint32_t number) {
    club_order_words *words = &life_day_nights[number].words;
    words->start_utc += CLUB_LIFE_DAY_S;
    words->end_utc += CLUB_LIFE_DAY_S;
    club_order_world_words(number, words);
}

static void life_day_calendar(void) {
    for (uint32_t number = 1; number <= CLUB_LIFE_DAY_NIGHTS; number++) {
        club_life_day_event(number);
    }
    club_life_day_event(CLUB_LIFE_DAY_FAR);
}

bool club_life_day_sync(void) {
    return club_life_call("sync", "\"action\":\"run\"") && club_life_pass(LIFE_DAY_SYNC_S);
}

bool club_life_day_one(void) {
    if (!club_life_day_settings()) return false;
    life_day_calendar();
    return club_life_day_sync() && club_life_day_step_three() && club_life_pass(LIFE_DAY_SYNC_S);
}

bool club_life_day_post(uint32_t number, char post[CLUB_LIFE_POST_CHARS]) {
    return club_life_event_post(number, CLUB_LIFE_DAY_CHANNEL, "en", post);
}

static bool life_day_has_line(const char *line) {
    (void)snprintf(life_day_text, sizeof life_day_text, "\\u000a%s\\u000a", line);
    return strstr(club_life_reply(), life_day_text) != NULL;
}

static bool life_day_has_picture(uint32_t number) {
    const club_order_words *words = &life_day_nights[number].words;
    const char *variant = words->second_picture != NULL ? words->second_variant : words->variant;
    const char *path = words->second_picture != NULL ? words->second_picture : words->picture;
    if (path == NULL) return strstr(club_life_reply(), "\\u000aimages: none") != NULL;
    (void)snprintf(life_day_line, sizeof life_day_line,
                   "image: %s https://media.club.example/events/cdn-cgi/image/width=1200,height=900,fit=pad,background=black,"
                   "quality=90,format=jpeg/%s", variant, path);
    if (!life_day_has_line(life_day_line)) return false;
    (void)snprintf(life_day_line, sizeof life_day_line, "images: %s", variant);
    return life_day_has_line(life_day_line);
}

static bool life_day_has_date(uint32_t number) {
    int64_t days = (life_day_nights[number].words.start_utc - HOSTSIM_WALL_START) / CLUB_LIFE_DAY_S + LIFE_DAY_FIRST;
    int64_t month = days > LIFE_DAY_JANUARY ? 2 : 1;
    int64_t day = days > LIFE_DAY_JANUARY ? days - LIFE_DAY_JANUARY : days;
    (void)snprintf(life_day_line, sizeof life_day_line, "button: https://club.example/events/night-%02u-%02lld-%02lld/",
                   (unsigned)number, (long long)month, (long long)day);
    if (!life_day_has_line(life_day_line)) return false;
    (void)snprintf(life_day_line, sizeof life_day_line, "date: 2027-%02lld-%02lld 20:00", (long long)month, (long long)day);
    return life_day_has_line(life_day_line);
}

bool club_life_day_reads(uint32_t number, const char *state) {
    char post[CLUB_LIFE_POST_CHARS];
    if (!club_life_day_post(number, post) || !club_life_show(post)) return false;
    (void)snprintf(life_day_line, sizeof life_day_line, "state: %s", state);
    if (!life_day_has_line(life_day_line)) return false;
    (void)snprintf(life_day_line, sizeof life_day_line, "title: Night %02u", (unsigned)number);
    if (!life_day_has_line(life_day_line) || !life_day_has_date(number)) return false;
    if (!life_day_has_line("publications: none") || !life_day_has_line("text: none")) return false;
    return life_day_has_picture(number);
}

bool club_life_day_approve(uint32_t number) {
    char post[CLUB_LIFE_POST_CHARS];
    return club_life_day_post(number, post) && club_life_approve(post);
}

bool club_life_day_show(uint32_t number) {
    char post[CLUB_LIFE_POST_CHARS];
    return club_life_day_post(number, post) && club_life_show(post);
}
