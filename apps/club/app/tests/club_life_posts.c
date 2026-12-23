#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "systems/posting/editorial/drafting/drafting.h"

enum {
    LIFE_ARGUMENTS = 256,
    LIFE_POST_DIGITS = 32,
    LIFE_HASH_DIGITS = 64
};

typedef struct life_setup_call {
    const char *tool;
    const char *arguments;
} life_setup_call;

static const life_setup_call life_setup_calls[CLUB_LIFE_SETUP_CALLS] = {
    {"people", "\"action\":\"add\",\"name\":\"person 2\",\"email\":\"caller02@example.org\""},
    {"people", "\"action\":\"add\",\"name\":\"person 3\",\"email\":\"caller03@example.org\""},
    {"people", "\"action\":\"add\",\"name\":\"person 4\",\"email\":\"caller04@example.org\""},
    {"people", "\"action\":\"add\",\"name\":\"person 5\",\"email\":\"caller05@example.org\""},
    {"people", "\"action\":\"add\",\"name\":\"person 6\",\"email\":\"caller06@example.org\""},
    {"posting", "\"action\":\"limits_set\",\"missed_limit_s\":3600,\"planning_window_days\":42"},
    {"posting", "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
                "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1"},
    {"posting", "\"action\":\"editors_set\",\"person\":6,\"role\":2"},
    {"posting", "\"action\":\"editors_set\",\"person\":1,\"role\":2"},
    {"posting", "\"action\":\"approvers_set\",\"person\":6,\"enabled\":true"},
    {"posting", "\"action\":\"approvers_set\",\"person\":1,\"enabled\":true"},
    {"posting", "\"action\":\"rule_set\",\"kind\":\"term_add\",\"term\":\"inventedword\""},
    {"posting", "\"action\":\"setup_show\",\"section\":\"all\""},
    {"posting", "\"action\":\"waiting_all\""},
    {"posting", "\"action\":\"channel_set\",\"channel\":10,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"telegram_test\""},
    {"posting", "\"action\":\"channel_desc_set\",\"channel\":10,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
                "\"langs\":[\"en\"],\"name\":\"telegram_test\",\"flags\":3,\"text_max_chars\":4096,\"caption_max_chars\":1024,"
                "\"image_rule\":1,\"image_max\":1"},
    {"posting", "\"action\":\"route_set\",\"route_id\":10,\"channel\":10,\"brand\":0,\"kind_mask\":0,\"enabled\":true,"
                "\"lang\":\"en\""},
    {"posting", "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":10,"
                "\"destinations\":[{\"kind\":1,\"value\":\"-1009998887776\"}]"},
};

static char life_arguments[LIFE_ARGUMENTS];

bool club_life_setup(uint32_t number) {
    if (number >= CLUB_LIFE_SETUP_CALLS) return false;
    return club_life_call(life_setup_calls[number].tool, life_setup_calls[number].arguments);
}

bool club_life_switch(bool enabled) {
    (void)snprintf(life_arguments, sizeof life_arguments,
                   "\"action\":\"switch_set\",\"channel\":10,\"enabled\":%s,\"old_publisher_stopped\":true",
                   enabled ? "true" : "false");
    return club_life_call("posting", life_arguments);
}

static bool life_hex_after(const char *marker, char *place, uint32_t digits) {
    const char *found = strstr(club_life_reply(), marker);
    if (found == NULL || strlen(found) < strlen(marker) + digits) return false;
    memcpy(place, found + strlen(marker), digits);
    place[digits] = '\0';
    return strspn(place, "0123456789abcdef") == digits;
}

bool club_life_compose(const char *key, uint32_t start_s, char post[CLUB_LIFE_POST_CHARS]) {
    (void)snprintf(life_arguments, sizeof life_arguments,
                   "\"action\":\"compose\",\"key\":\"%s\",\"channel\":10,\"lang\":\"en\",\"brand\":1,"
                   "\"start_utc\":%lld,\"text\":\"Test message %s\"",
                   key, (long long)(club_life_wall() + start_s), key);
    return club_life_call("posting", life_arguments) && life_hex_after("post: ", post, LIFE_POST_DIGITS);
}

bool club_life_event_post(uint32_t number, uint8_t channel, const char *lang, char post[CLUB_LIFE_POST_CHARS]) {
    uint8_t event_id[16];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    club_order_id(event_id, number);
    if (!drafting_post_id(event_id, channel, lang, post_id)) return false;
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(post + 2u * index, 3, "%02x", (unsigned)post_id[index]);
    }
    return true;
}

static bool life_about(const char *action, const char *post) {
    (void)snprintf(life_arguments, sizeof life_arguments, "\"action\":\"%s\",\"post_id\":\"%s\"", action, post);
    return club_life_call("posting", life_arguments);
}

bool club_life_show(const char *post) {
    return life_about("show", post);
}

bool club_life_withdraw(const char *post) {
    return life_about("withdraw", post);
}

bool club_life_approve(const char *post) {
    char hash[LIFE_HASH_DIGITS + 1];
    if (!club_life_show(post) || !life_hex_after("content_hash: ", hash, LIFE_HASH_DIGITS)) return false;
    (void)snprintf(life_arguments, sizeof life_arguments,
                   "\"action\":\"approve\",\"post_id\":\"%s\",\"content_hash\":\"%s\"", post, hash);
    return club_life_call("posting", life_arguments);
}

bool club_life_schedule_at(const char *post, int64_t due_utc) {
    (void)snprintf(life_arguments, sizeof life_arguments, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld",
                   post, (long long)due_utc);
    return club_life_call("posting", life_arguments);
}

bool club_life_schedule(const char *post, uint32_t after_s) {
    return club_life_schedule_at(post, club_life_wall() + after_s);
}
