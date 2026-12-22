#include "apps/club/app/tests/club_life_google.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"

enum {
    LIFE_GOOGLE_ANSWER = 512,
    LIFE_GOOGLE_LIST = 16384,
    LIFE_GOOGLE_OK = 200
};

const char club_life_google_keys[] =
    "GBP_CLIENT_ID=fake-client-id\nGBP_CLIENT_ID_HOSTS=oauth2.googleapis.com\n"
    "GBP_CLIENT_SECRET=fake-client-secret\nGBP_CLIENT_SECRET_HOSTS=oauth2.googleapis.com\n"
    "GBP_REFRESH_TOKEN=fake-refresh-token\nGBP_REFRESH_TOKEN_HOSTS=oauth2.googleapis.com\n"
    "GBP_TAKEN_HOSTS=oauth2.googleapis.com,mybusiness.googleapis.com\n";

static const char *const life_google_calls[] = {
    "\"action\":\"channel_set\",\"channel\":3,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"google_test\"",
    "\"action\":\"channel_desc_set\",\"channel\":3,\"mode\":1,\"outcome_class\":1,\"service\":3,\"enabled\":true,"
    "\"langs\":[\"en\"],\"name\":\"google_test\",\"flags\":3,\"text_max_chars\":1500,\"caption_max_chars\":1500,"
    "\"title_max_chars\":58,\"image_rule\":1,\"image_max\":1",
    "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":3,\"destinations\":[{\"kind\":3,\"value\":\"100001\"},"
    "{\"kind\":4,\"value\":\"200002\"},{\"kind\":8,\"value\":\"https://club.example/events/\"}]",
    "\"action\":\"image_base_set\",\"base_url\":\"https://media.club.example/events/\"",
    "\"action\":\"rule_set\",\"kind\":\"cadence\",\"channel\":3,\"lead_s\":86400,\"min_gap_s\":0,\"max_per_day\":2,"
    "\"pref_hour\":12,\"pref_minute\":0,\"quiet_weekdays\":0,\"forbid_prices\":false,\"order_rank\":0",
    "\"action\":\"rule_set\",\"kind\":\"week_batch_add\",\"channel\":3",
    "\"action\":\"route_set\",\"route_id\":3,\"channel\":3,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\"",
    "\"action\":\"switch_set\",\"channel\":3,\"enabled\":true,\"old_publisher_stopped\":true",
};

club_life_google_far club_life_google;
static char life_google_list[LIFE_GOOGLE_LIST];

bool club_life_google_setup(void) {
    for (uint32_t number = 0; number < sizeof life_google_calls / sizeof life_google_calls[0]; number++) {
        if (club_life_call("posting", life_google_calls[number])) continue;
        (void)fprintf(stderr, "set-up call %u: %s\n", (unsigned)number, club_life_reply());
        return false;
    }
    return true;
}

static bool life_google_host(const https_exchange *call, const char *host) {
    return core_str_eq(call->wire->host, core_str_from_cstr(host));
}

bool club_life_google_serves(const https_exchange *call) {
    return life_google_host(call, "oauth2.googleapis.com") || life_google_host(call, "mybusiness.googleapis.com");
}

static https_outcome life_google_say(const https_exchange *call, https_reply *reply, uint16_t status, const char *body) {
    size_t length = strlen(body);
    if (length > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, body, length);
    reply->exchanged = 1u;
    reply->status = status;
    reply->body_len = length;
    return HTTPS_ANSWERED;
}

static https_outcome life_google_give(const https_exchange *call, https_reply *reply, const char *body) {
    return life_google_say(call, reply, LIFE_GOOGLE_OK, body);
}

static https_outcome life_google_token(const https_exchange *call, https_reply *reply) {
    club_life_google.tokens++;
    if (club_life_google.token_status != 0u) {
        return life_google_say(call, reply, club_life_google.token_status, "{\"error\":\"fake-refresh-token refused\"}");
    }
    return life_google_give(call, reply, "{\"access_token\":\"fake-access\",\"expires_in\":3599,\"token_type\":\"Bearer\"}");
}

static void life_google_keep(core_str_t body) {
    club_life_google_post *made = &club_life_google.made[club_life_google.posts];
    size_t length = body.len < sizeof made->body - 1u ? body.len : sizeof made->body - 1u;
    if (club_life_google.posts >= CLUB_LIFE_GOOGLE_POSTS) return;
    made->wall_s = club_life_wall();
    memcpy(made->body, body.ptr, length);
    made->body[length] = '\0';
}

static const char *life_google_posts(void) {
    size_t used = strlen(strcpy(life_google_list, "{\"localPosts\":["));
    for (uint32_t number = 0; number < club_life_google.posts && number < CLUB_LIFE_GOOGLE_POSTS; number++) {
        used += (size_t)snprintf(life_google_list + used, sizeof life_google_list - used,
                                 "%s{\"name\":\"accounts/100001/locations/200002/localPosts/live%u\",\"state\":\"LIVE\","
                                 "\"createTime\":\"2099-01-01T00:00:00Z\",%s",
                                 number > 0 ? "," : "", (unsigned)(number + 1u), club_life_google.made[number].body + 1);
    }
    (void)snprintf(life_google_list + used, sizeof life_google_list - used, "]}");
    return life_google_list;
}

https_outcome club_life_google_answer(const https_exchange *call, https_reply *reply) {
    static char answer[LIFE_GOOGLE_ANSWER];
    if (life_google_host(call, "oauth2.googleapis.com")) return life_google_token(call, reply);
    if (core_str_find(call->wire->path, core_str_from_cstr("/localPosts")) == CORE_NPOS || call->wire->body.len == 0u) {
        club_life_google.others++;
        return life_google_give(call, reply, life_google_posts());
    }
    life_google_keep(call->wire->body);
    club_life_google.posts++;
    if (club_life_google.lose_posts) {
        reply->exchanged = 1u;
        return HTTPS_TIMEOUT;
    }
    (void)snprintf(answer, sizeof answer, "{\"name\":\"accounts/100001/locations/200002/localPosts/live%u\",\"state\":\"LIVE\"}",
                   (unsigned)club_life_google.posts);
    return life_google_give(call, reply, answer);
}
