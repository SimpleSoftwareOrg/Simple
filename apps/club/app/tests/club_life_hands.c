#include "apps/club/app/tests/club_life_hands.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"

typedef struct hands_answer {
    const char *host;
    const char *part;
    const char *body;
} hands_answer;

const char club_life_hands_keys[] =
    "VIBER_AUTH_TOKEN=fake-viber-token-001\nVIBER_AUTH_TOKEN_HOSTS=chatapi.viber.com\n"
    "IG_ACCESS_TOKEN=fake-instagram-token\nIG_ACCESS_TOKEN_HOSTS=graph.instagram.com\n"
    "IG_USER_ID=17841400000000001\nIG_USER_ID_HOSTS=graph.instagram.com\n";

static const char *const hands_viber_calls[] = {
    "\"action\":\"channel_set\",\"channel\":2,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"viber_test\"",
    "\"action\":\"channel_desc_set\",\"channel\":2,\"mode\":1,\"outcome_class\":2,\"service\":2,\"enabled\":true,"
    "\"langs\":[\"en\"],\"name\":\"viber_test\",\"text_max_chars\":768,\"caption_max_chars\":768,"
    "\"image_max_bytes\":1048576,\"media_formats\":1,\"image_rule\":1,\"image_max\":1",
    "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":2,\"destinations\":[{\"kind\":5,\"value\":\"viber-member-01\"}]",
    "\"action\":\"image_base_set\",\"base_url\":\"https://media.club.example/events/\"",
    "\"action\":\"route_set\",\"route_id\":2,\"channel\":2,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\"",
    "\"action\":\"switch_set\",\"channel\":2,\"enabled\":true,\"old_publisher_stopped\":true",
};

static const char *const hands_instagram_calls[] = {
    "\"action\":\"channel_set\",\"channel\":5,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"instagram_test\"",
    "\"action\":\"channel_desc_set\",\"channel\":5,\"mode\":1,\"outcome_class\":1,\"service\":5,\"enabled\":true,"
    "\"flags\":40,\"media_formats\":1,\"image_rule\":1,\"image_max\":4,\"text_max_chars\":2200,"
    "\"caption_max_chars\":1024,\"image_max_bytes\":5242880,\"langs\":[\"en\"],\"name\":\"instagram_test\"",
    "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":5,\"destinations\":[{\"kind\":7,\"value\":\"17841400000000001\"}]",
    "\"action\":\"image_base_set\",\"base_url\":\"https://media.club.example/events/\"",
    "\"action\":\"route_set\",\"route_id\":5,\"channel\":5,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\"",
    "\"action\":\"switch_set\",\"channel\":5,\"enabled\":true,\"old_publisher_stopped\":true",
};

static const hands_answer hands_answers[] = {
    {"chatapi.viber.com", "/pa/post", "{\"status\":0,\"status_message\":\"ok\",\"message_token\":5741311803571721087}"},
    {"graph.instagram.com", "content_publishing_limit", "{\"data\":[{\"quota_usage\":0,\"config\":{\"quota_total\":100}}]}"},
    {"graph.instagram.com", "media_publish", "{\"id\":\"med_1\"}"},
    {"graph.instagram.com", "/media", "{\"id\":\"ctr_1\"}"},
};

static const hands_answer hands_refusals[] = {
    {"api.telegram.org", "/sendPhoto",
     "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: wrong type of the web page content\"}"},
    {"mybusiness.googleapis.com", "/localPosts",
     "{\"error\":{\"code\":400,\"message\":\"Request contains an invalid argument.\",\"status\":\"INVALID_ARGUMENT\"}}"},
    {"graph.facebook.com", "/photos",
     "{\"error\":{\"message\":\"(#324) Missing or invalid image file\",\"type\":\"OAuthException\",\"code\":324}}"},
};

static const hands_answer hands_key_refusals[] = {
    {"api.telegram.org", "/", "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}"},
    {"mybusiness.googleapis.com", "/",
     "{\"error\":{\"code\":401,\"message\":\"Request had invalid authentication credentials.\",\"status\":\"UNAUTHENTICATED\"}}"},
    {"graph.facebook.com", "/",
     "{\"error\":{\"message\":\"Error validating access token\",\"type\":\"OAuthException\",\"code\":190}}"},
};

club_life_hands_far club_life_hands;

static bool hands_setup(const char *const *calls, size_t count) {
    for (size_t number = 0; number < count; number++) {
        if (club_life_call("posting", calls[number])) continue;
        (void)fprintf(stderr, "set-up call %zu: %s\n", number, club_life_reply());
        return false;
    }
    return true;
}

bool club_life_hands_viber(void) {
    return hands_setup(hands_viber_calls, sizeof hands_viber_calls / sizeof hands_viber_calls[0]);
}

bool club_life_hands_instagram(void) {
    return hands_setup(hands_instagram_calls, sizeof hands_instagram_calls / sizeof hands_instagram_calls[0]);
}

static const hands_answer *hands_find(const https_exchange *call, const hands_answer *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (!core_str_eq(call->wire->host, core_str_from_cstr(rows[index].host))) continue;
        if (core_str_find(call->wire->path, core_str_from_cstr(rows[index].part)) != CORE_NPOS) return &rows[index];
    }
    return NULL;
}

static https_outcome hands_say(const https_exchange *call, https_reply *reply, uint16_t status, const char *body) {
    size_t length = strlen(body);
    if (length > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, body, length);
    reply->exchanged = 1u;
    reply->status = status;
    reply->body_len = length;
    return HTTPS_ANSWERED;
}

bool club_life_hands_serves(const https_exchange *call) {
    return hands_find(call, hands_answers, sizeof hands_answers / sizeof hands_answers[0]) != NULL;
}

https_outcome club_life_hands_answer(const https_exchange *call, https_reply *reply) {
    const hands_answer *row = hands_find(call, hands_answers, sizeof hands_answers / sizeof hands_answers[0]);
    if (row == &hands_answers[0] || row == &hands_answers[2]) club_life_hands.posts++;
    return hands_say(call, reply, 200, row->body);
}

bool club_life_hands_refuses(const https_exchange *call) {
    if (!club_life_hands.refuse_pictures || core_str_eq(call->wire->method, core_str_from_cstr("GET"))) return false;
    return hands_find(call, hands_refusals, sizeof hands_refusals / sizeof hands_refusals[0]) != NULL;
}

https_outcome club_life_hands_refuse(const https_exchange *call, https_reply *reply) {
    const hands_answer *row = hands_find(call, hands_refusals, sizeof hands_refusals / sizeof hands_refusals[0]);
    club_life_hands.refused_pictures++;
    return hands_say(call, reply, 400, row->body);
}

bool club_life_hands_key_is_refused(const https_exchange *call) {
    if (!club_life_hands.refuse_key) return false;
    return hands_find(call, hands_key_refusals, sizeof hands_key_refusals / sizeof hands_key_refusals[0]) != NULL;
}

https_outcome club_life_hands_refuse_key(const https_exchange *call, https_reply *reply) {
    const hands_answer *row = hands_find(call, hands_key_refusals, sizeof hands_key_refusals / sizeof hands_key_refusals[0]);
    club_life_hands.refused_keys++;
    return hands_say(call, reply, row == &hands_key_refusals[2] ? 400 : 401, row->body);
}
