#include "apps/club/app/tests/club_life_google.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"

enum {
    LIFE_GOOGLE_ANSWER = 16384,
    LIFE_GOOGLE_OK = 200,
    LIFE_GOOGLE_NOT_FOUND = 404,
    LIFE_GOOGLE_EPOCH = 1970,
    LIFE_GOOGLE_TIME = 40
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

static const char life_google_no_delete[] =
    "{\"error\":{\"code\":403,\"message\":\"The caller does not have permission\",\"status\":\"PERMISSION_DENIED\"}}";

club_life_google_far club_life_google;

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
    reply->retry_after_s = status == LIFE_GOOGLE_OK ? 0u : club_life_google.retry_after_s;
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

static void life_google_body(club_life_google_post *made, core_str_t body) {
    size_t length = body.len < sizeof made->body - 1u ? body.len : sizeof made->body - 1u;
    memcpy(made->body, body.ptr, length);
    made->body[length] = '\0';
}

static uint32_t life_google_count(void) {
    return club_life_google.posts < CLUB_LIFE_GOOGLE_POSTS ? club_life_google.posts : CLUB_LIFE_GOOGLE_POSTS;
}

static void life_google_place(core_str_t path, char place[CLUB_LIFE_GOOGLE_PLACE]) {
    size_t from = core_str_find(path, core_str_from_cstr("accounts/"));
    size_t end = core_str_find(path, core_str_from_cstr("/localPosts"));
    place[0] = '\0';
    if (from == CORE_NPOS || end == CORE_NPOS || end < from || end - from >= CLUB_LIFE_GOOGLE_PLACE) return;
    memcpy(place, path.ptr + from, end - from);
    place[end - from] = '\0';
}

static bool life_google_at(const https_exchange *call, uint32_t number) {
    char place[CLUB_LIFE_GOOGLE_PLACE];
    life_google_place(call->wire->path, place);
    return !club_life_google.made[number].gone && strcmp(place, club_life_google.made[number].place) == 0;
}

static uint32_t life_google_keep(const https_exchange *call) {
    uint32_t number = club_life_google.posts;
    club_life_google.posts++;
    if (number >= CLUB_LIFE_GOOGLE_POSTS) return number;
    club_life_google.made[number].wall_s = club_life_wall();
    club_life_google.made[number].state = club_life_google.new_state != NULL ? club_life_google.new_state : "LIVE";
    club_life_google.made[number].gone = false;
    life_google_place(call->wire->path, club_life_google.made[number].place);
    life_google_body(&club_life_google.made[number], call->wire->body);
    return number;
}

uint32_t club_life_google_online(const char *words) {
    uint32_t online = 0;
    for (uint32_t number = 0; number < life_google_count(); number++) {
        const club_life_google_post *made = &club_life_google.made[number];
        if (!made->gone && strcmp(made->state, "REJECTED") != 0 && strstr(made->body, words) != NULL) online++;
    }
    return online;
}

void club_life_google_by_hand(const char *words) {
    for (uint32_t number = 0; number < life_google_count(); number++) {
        club_life_google_post *made = &club_life_google.made[number];
        if (strstr(made->body, words) != NULL) made->gone = true;
    }
}

static uint32_t life_google_month_days(uint32_t year, uint32_t month) {
    static const uint8_t days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return month == 1u && year % 4u == 0u ? 29u : days[month];
}

void club_life_google_time(int64_t wall_s, char *out, size_t room) {
    int64_t days = wall_s / CLUB_LIFE_DAY_S;
    int64_t second = wall_s % CLUB_LIFE_DAY_S;
    uint32_t year = LIFE_GOOGLE_EPOCH;
    uint32_t month = 0;
    while (days >= (year % 4u == 0u ? 366 : 365)) {
        days -= year % 4u == 0u ? 366 : 365;
        year++;
    }
    while (days >= life_google_month_days(year, month)) {
        days -= life_google_month_days(year, month);
        month++;
    }
    (void)snprintf(out, room, "%04u-%02u-%02" PRId64 "T%02" PRId64 ":%02" PRId64 ":%02" PRId64 "Z", (unsigned)year,
                   (unsigned)(month + 1u), days + 1, second / 3600, second / 60 % 60, second % 60);
}

static int life_google_event_length(const char *event) {
    int depth = 0;
    int length = 0;
    while (event[length] != '\0') {
        if (event[length] == '{') depth++;
        if (event[length] == '}') depth--;
        length++;
        if (depth == 0) return length;
    }
    return 0;
}

static size_t life_google_standard(char *answer, size_t room, uint32_t number, const char *created) {
    const club_life_google_post *made = &club_life_google.made[number];
    int written = snprintf(answer, room, "{\"name\":\"%s/localPosts/live%u\",\"state\":\"%s\","
                           "\"topicType\":\"STANDARD\",\"createTime\":\"%s\"}", made->place, (unsigned)number + 1u, made->state,
                           created);
    return written > 0 && (size_t)written < room ? (size_t)written : 0;
}

static size_t life_google_one(char *answer, size_t room, uint32_t number) {
    const club_life_google_post *made = &club_life_google.made[number];
    const char *event = strstr(made->body, "\"event\":{");
    char created[LIFE_GOOGLE_TIME];
    int written;
    club_life_google_time(made->wall_s - (int64_t)club_life_google.behind_s, created, sizeof created);
    if (event == NULL) return life_google_standard(answer, room, number, created);
    event += strlen("\"event\":");
    written = snprintf(answer, room, "{\"name\":\"%s/localPosts/live%u\",\"state\":\"%s\","
                       "\"topicType\":\"EVENT\",\"createTime\":\"%s\",\"event\":%.*s}", made->place, (unsigned)number + 1u, made->state,
                       created, life_google_event_length(event), event);
    return written > 0 && (size_t)written < room ? (size_t)written : 0;
}

static size_t life_google_put(char *answer, size_t room, size_t used, const char *text) {
    int written = snprintf(answer + used, room - used, "%s", text);
    return written > 0 && (size_t)written < room - used ? used + (size_t)written : used;
}

static uint32_t life_google_listed(void) {
    if (club_life_google.late_looks == 0u) return life_google_count();
    club_life_google.late_looks--;
    return 0;
}

static void life_google_list(const https_exchange *call, char *answer, size_t room) {
    size_t used = life_google_put(answer, room, 0, "{\"localPosts\":[");
    bool first = club_life_google.foreign == NULL;
    if (!first) used = life_google_put(answer, room, used, club_life_google.foreign);
    for (uint32_t number = life_google_listed(); number > 0u; number--) {
        if (!life_google_at(call, number - 1u)) continue;
        if (!first) used = life_google_put(answer, room, used, ",");
        used += life_google_one(answer + used, room - used, number - 1u);
        first = false;
    }
    (void)life_google_put(answer, room, used, "]}");
}

static https_outcome life_google_refuse(const https_exchange *call, https_reply *reply) {
    static const struct {
        uint16_t status;
        const char *body;
    } words[] = {
        {401, "{\"error\":{\"code\":401,\"message\":\"Request had invalid authentication credentials.\",\"status\":\"UNAUTHENTICATED\"}}"},
        {403, "{\"error\":{\"code\":403,\"message\":\"The caller does not have permission\",\"status\":\"PERMISSION_DENIED\"}}"},
        {404, "{\"error\":{\"code\":404,\"message\":\"Requested entity was not found.\",\"status\":\"NOT_FOUND\"}}"},
        {429, "{\"error\":{\"code\":429,\"message\":\"Quota exceeded\",\"status\":\"RESOURCE_EXHAUSTED\"}}"},
        {503, "{\"error\":{\"code\":503,\"message\":\"The service is currently unavailable.\",\"status\":\"UNAVAILABLE\"}}"},
    };
    uint16_t status = club_life_google.refuse_status != 0u ? club_life_google.refuse_status : LIFE_GOOGLE_NOT_FOUND;
    for (uint32_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        if (words[index].status == status) return life_google_say(call, reply, status, words[index].body);
    }
    return life_google_say(call, reply, status, "{}");
}

static https_outcome life_google_lose(const https_exchange *call, https_reply *reply) {
    club_life_google.lose_posts--;
    if (club_life_google.lost_status != 0u) return life_google_say(call, reply, club_life_google.lost_status, "{}");
    reply->exchanged = 1u;
    return HTTPS_TIMEOUT;
}

static bool life_google_method(const https_exchange *call, const char *method) {
    return core_str_eq(call->wire->method, core_str_from_cstr(method));
}

static https_outcome life_google_show(const https_exchange *call, https_reply *reply, uint32_t number) {
    static char answer[LIFE_GOOGLE_ANSWER];
    answer[life_google_one(answer, sizeof answer, number)] = '\0';
    if (club_life_google.cut_answers > 0u && !life_google_method(call, "GET")) {
        club_life_google.cut_answers--;
        answer[strlen(answer) / 2u] = '\0';
    }
    return life_google_give(call, reply, answer);
}

static https_outcome life_google_send(const https_exchange *call, https_reply *reply) {
    uint32_t number = life_google_keep(call);
    if (club_life_google.lose_posts > 0u) return life_google_lose(call, reply);
    return number < CLUB_LIFE_GOOGLE_POSTS ? life_google_show(call, reply, number) : HTTPS_UNREACHABLE;
}

static bool life_google_named(const https_exchange *call, uint32_t *number) {
    size_t place = core_str_find(call->wire->path, core_str_from_cstr("/localPosts/live"));
    char digits[4] = {0};
    size_t from = place + strlen("/localPosts/live");
    unsigned found = 0;
    if (place == CORE_NPOS || from >= call->wire->path.len) return false;
    memcpy(digits, call->wire->path.ptr + from, call->wire->path.len - from < 3u ? call->wire->path.len - from : 3u);
    if (sscanf(digits, "%3u", &found) != 1 || found == 0u || found > life_google_count()) return false;
    *number = found - 1u;
    if (club_life_google.hides_by_name && life_google_method(call, "GET")) return false;
    return life_google_at(call, *number);
}

static void life_google_count_change(const https_exchange *call) {
    if (life_google_method(call, "PATCH")) club_life_google.edits++;
    else if (life_google_method(call, "DELETE")) club_life_google.deletes++;
    else club_life_google.others++;
}

static void life_google_change(const https_exchange *call, club_life_google_post *made) {
    if (life_google_method(call, "PATCH")) life_google_body(made, call->wire->body);
    if (life_google_method(call, "DELETE")) made->gone = true;
}

static https_outcome life_google_about(const https_exchange *call, https_reply *reply) {
    uint32_t number = 0;
    bool known = life_google_named(call, &number);
    bool deletes = life_google_method(call, "DELETE");
    life_google_count_change(call);
    if (!known) return life_google_refuse(call, reply);
    if (club_life_google.refuse_deletes && deletes) return life_google_say(call, reply, 403, life_google_no_delete);
    life_google_change(call, &club_life_google.made[number]);
    if (club_life_google.lose_changes > 0u && !life_google_method(call, "GET")) {
        club_life_google.lose_changes--;
        reply->exchanged = 1u;
        return HTTPS_TIMEOUT;
    }
    if (deletes) return life_google_give(call, reply, "{}");
    return life_google_show(call, reply, number);
}

https_outcome club_life_google_answer(const https_exchange *call, https_reply *reply) {
    static char answer[LIFE_GOOGLE_ANSWER];
    if (life_google_host(call, "oauth2.googleapis.com")) return life_google_token(call, reply);
    if (club_life_google.not_reached > 0u) {
        club_life_google.not_reached--;
        return HTTPS_TIMEOUT;
    }
    if (club_life_google.refuse_status != 0u) {
        club_life_google.refused++;
        return life_google_refuse(call, reply);
    }
    if (core_str_find(call->wire->path, core_str_from_cstr("/localPosts/")) != CORE_NPOS) return life_google_about(call, reply);
    if (life_google_method(call, "POST")) return life_google_send(call, reply);
    club_life_google.others++;
    club_life_google.lists++;
    if (club_life_google.list_status != 0u) return life_google_say(call, reply, club_life_google.list_status, "{}");
    life_google_list(call, answer, sizeof answer);
    return life_google_give(call, reply, answer);
}
