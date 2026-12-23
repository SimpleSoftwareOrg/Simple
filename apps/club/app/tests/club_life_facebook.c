#include "apps/club/app/tests/club_life_facebook.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "lib/base/core/parse.h"

enum {
    LIFE_FACEBOOK_ANSWER = 16384,
    LIFE_FACEBOOK_ROWS = 10,
    LIFE_FACEBOOK_OK = 200,
    LIFE_FACEBOOK_BAD_REQUEST = 400,
    LIFE_FACEBOOK_FIRST = 9001,
    LIFE_FACEBOOK_TIME = 40,
    LIFE_FACEBOOK_HEX = 16
};

const char club_life_facebook_keys[] =
    "FACEBOOK_PAGE_TOKEN=fake-page-token\nFACEBOOK_PAGE_TOKEN_HOSTS=graph.facebook.com\n"
    "FACEBOOK_PAGE_ID=300003\nFACEBOOK_PAGE_ID_HOSTS=graph.facebook.com\n";

static const char life_facebook_cadence[] =
    "\"action\":\"rule_set\",\"kind\":\"cadence\",\"channel\":4,\"lead_s\":86400,\"min_gap_s\":0,\"max_per_day\":2,"
    "\"pref_hour\":12,\"pref_minute\":0,\"quiet_weekdays\":0,\"forbid_prices\":false,\"order_rank\":0";

static const char *const life_facebook_calls[] = {
    "\"action\":\"channel_set\",\"channel\":4,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"facebook_test\"",
    "\"action\":\"channel_desc_set\",\"channel\":4,\"mode\":1,\"outcome_class\":1,\"service\":4,\"enabled\":true,"
    "\"langs\":[\"en\"],\"name\":\"facebook_test\",\"flags\":3,\"text_max_chars\":63206,\"caption_max_chars\":63206,"
    "\"title_max_chars\":0,\"image_rule\":1,\"image_max\":1",
    "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":4,\"destinations\":[{\"kind\":2,\"value\":\"300003\"}]",
    "\"action\":\"image_base_set\",\"base_url\":\"https://media.club.example/events/\"",
    life_facebook_cadence,
    "\"action\":\"route_set\",\"route_id\":4,\"channel\":4,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\"",
    "\"action\":\"switch_set\",\"channel\":4,\"enabled\":true,\"old_publisher_stopped\":true",
};

static const char life_facebook_none[] =
    "{\"error\":{\"message\":\"Unsupported request. Object does not exist or cannot be loaded.\","
    "\"type\":\"GraphMethodException\",\"code\":100,\"error_subcode\":33}}";

static const char life_facebook_no_right[] =
    "{\"error\":{\"message\":\"(#200) Permissions error\",\"type\":\"OAuthException\",\"code\":200}}";

club_life_facebook_far club_life_facebook;

bool club_life_facebook_setup(void) {
    for (uint32_t number = 0; number < sizeof life_facebook_calls / sizeof life_facebook_calls[0]; number++) {
        if (club_life_call("posting", life_facebook_calls[number])) continue;
        (void)fprintf(stderr, "facebook set-up call %u: %s\n", (unsigned)number, club_life_reply());
        return false;
    }
    return true;
}

bool club_life_facebook_serves(const https_exchange *call) {
    return core_str_eq(call->wire->host, core_str_from_cstr("graph.facebook.com"));
}

static bool life_facebook_has(const https_exchange *call, const char *part) {
    return core_str_find(call->wire->path, core_str_from_cstr(part)) != CORE_NPOS;
}

static bool life_facebook_method(const https_exchange *call, const char *method) {
    return core_str_eq(call->wire->method, core_str_from_cstr(method));
}

static https_outcome life_facebook_say(const https_exchange *call, https_reply *reply, uint16_t status, const char *body) {
    size_t length = strlen(body);
    if (length > call->capacity) return HTTPS_TOO_LARGE;
    memcpy(call->answer, body, length);
    reply->exchanged = 1u;
    reply->status = status;
    reply->body_len = length;
    return HTTPS_ANSWERED;
}

static https_outcome life_facebook_lose(uint32_t *left, https_reply *reply) {
    (*left)--;
    reply->exchanged = 1u;
    return HTTPS_TIMEOUT;
}

static char life_facebook_letter(core_str_t text, size_t *place) {
    int high;
    int low;
    unsigned value;
    char letter;
    if (text.ptr[*place] != '%' || *place + 2u >= text.len) return text.ptr[*place];
    high = core_parse_hex_nibble(text.ptr[*place + 1u]);
    low = core_parse_hex_nibble(text.ptr[*place + 2u]);
    if (high < 0 || low < 0) return text.ptr[*place];
    *place += 2u;
    value = (unsigned)high * LIFE_FACEBOOK_HEX + (unsigned)low;
    memcpy(&letter, &value, sizeof letter);
    return letter;
}

static void life_facebook_text(club_life_facebook_post *made, core_str_t body) {
    size_t from = core_str_find(body, core_str_from_cstr("message="));
    size_t used = 0;
    if (from != CORE_NPOS) {
        for (size_t place = from + strlen("message="); place < body.len && body.ptr[place] != '&'; place++) {
            if (used + 1u >= sizeof made->text) break;
            made->text[used] = life_facebook_letter(body, &place);
            used++;
        }
    }
    made->text[used] = '\0';
}

static uint32_t life_facebook_count(void) {
    return club_life_facebook.posts < CLUB_LIFE_FACEBOOK_POSTS ? club_life_facebook.posts : CLUB_LIFE_FACEBOOK_POSTS;
}

uint32_t club_life_facebook_online(const char *words) {
    uint32_t online = 0;
    for (uint32_t number = 0; number < life_facebook_count(); number++) {
        const club_life_facebook_post *made = &club_life_facebook.made[number];
        if (!made->gone && strstr(made->text, words) != NULL) online++;
    }
    return online;
}

void club_life_facebook_by_hand(const char *words) {
    for (uint32_t number = 0; number < life_facebook_count(); number++) {
        club_life_facebook_post *made = &club_life_facebook.made[number];
        if (strstr(made->text, words) != NULL) made->gone = true;
    }
}

static void life_facebook_page(core_str_t path, char page[CLUB_LIFE_FACEBOOK_PAGE]) {
    static const char digits[] = "0123456789";
    size_t from = core_str_find(path, core_str_from_cstr("/v26.0/")) + strlen("/v26.0/");
    size_t used = 0;
    for (; from + used < path.len && used + 1u < CLUB_LIFE_FACEBOOK_PAGE; used++) {
        if (strchr(digits, path.ptr[from + used]) == NULL) break;
        page[used] = path.ptr[from + used];
    }
    page[used] = '\0';
}

static bool life_facebook_at(const https_exchange *call, uint32_t number) {
    char page[CLUB_LIFE_FACEBOOK_PAGE];
    life_facebook_page(call->wire->path, page);
    return !club_life_facebook.made[number].gone && strcmp(page, club_life_facebook.made[number].page) == 0;
}

static https_outcome life_facebook_send(const https_exchange *call, https_reply *reply) {
    char answer[128];
    uint32_t number = club_life_facebook.posts;
    bool photo = life_facebook_has(call, "/photos");
    club_life_facebook_post *made;
    if (number >= CLUB_LIFE_FACEBOOK_POSTS) return HTTPS_UNREACHABLE;
    club_life_facebook.posts++;
    made = &club_life_facebook.made[number];
    *made = (club_life_facebook_post){.wall_s = club_life_wall(), .photo = photo};
    life_facebook_page(call->wire->path, made->page);
    life_facebook_text(made, call->wire->body);
    if (club_life_facebook.lose_posts > 0u) return life_facebook_lose(&club_life_facebook.lose_posts, reply);
    number += LIFE_FACEBOOK_FIRST;
    if (photo) (void)snprintf(answer, sizeof answer, "{\"id\":\"%u\",\"post_id\":\"%s_%u\"}", (unsigned)number + 500u, made->page, (unsigned)number);
    else (void)snprintf(answer, sizeof answer, "{\"id\":\"%s_%u\"}", made->page, (unsigned)number);
    return life_facebook_say(call, reply, LIFE_FACEBOOK_OK, answer);
}

static size_t life_facebook_escape(char *answer, char letter) {
    bool marked = letter == '\n' || letter == '"' || letter == '\\';
    answer[0] = '\\';
    answer[marked ? 1 : 0] = letter;
    if (letter == '\n') answer[1] = 'n';
    return marked ? 2u : 1u;
}

static size_t life_facebook_row(char *answer, size_t room, uint32_t number, bool first) {
    const club_life_facebook_post *made = &club_life_facebook.made[number];
    char created[LIFE_FACEBOOK_TIME];
    size_t used;
    int written;
    club_life_google_time(made->wall_s, created, sizeof created);
    created[strlen(created) - 1u] = '\0';
    written = snprintf(answer, room, "%s{\"id\":\"%s_%u\",\"created_time\":\"%s+0000\",\"message\":\"", first ? "" : ",",
                       made->page, (unsigned)(number + LIFE_FACEBOOK_FIRST), created);
    if (written <= 0 || (size_t)written >= room) return 0;
    used = (size_t)written;
    for (const char *letter = made->text; *letter != '\0' && used + 4u < room; letter++) {
        used += life_facebook_escape(answer + used, *letter);
    }
    memcpy(answer + used, "\"}", sizeof "\"}");
    return used + strlen("\"}");
}

static https_outcome life_facebook_list(const https_exchange *call, https_reply *reply) {
    static char answer[LIFE_FACEBOOK_ANSWER];
    size_t used = strlen("{\"data\":[");
    uint32_t rows = 0;
    uint32_t number = club_life_facebook.late_looks > 0u ? 0u : life_facebook_count();
    club_life_facebook.looks++;
    if (club_life_facebook.late_looks > 0u) club_life_facebook.late_looks--;
    memcpy(answer, "{\"data\":[", used + 1u);
    for (; number > 0u && rows < LIFE_FACEBOOK_ROWS; number--) {
        if (!life_facebook_at(call, number - 1u)) continue;
        used += life_facebook_row(answer + used, sizeof answer - used - 4u, number - 1u, rows == 0u);
        rows++;
    }
    memcpy(answer + used, "]}", sizeof "]}");
    return life_facebook_say(call, reply, LIFE_FACEBOOK_OK, answer);
}

static club_life_facebook_post *life_facebook_named(const https_exchange *call) {
    size_t place = core_str_find(call->wire->path, core_str_from_cstr("_"));
    uint32_t number = 0;
    if (place == CORE_NPOS) return NULL;
    for (place += 1u; place < call->wire->path.len; place++) {
        int digit = core_parse_hex_nibble(call->wire->path.ptr[place]);
        if (digit < 0 || digit > 9 || number > LIFE_FACEBOOK_FIRST * 2u) break;
        number = number * 10u + (uint32_t)digit;
    }
    if (number < LIFE_FACEBOOK_FIRST || number - LIFE_FACEBOOK_FIRST >= life_facebook_count()) return NULL;
    number -= LIFE_FACEBOOK_FIRST;
    return life_facebook_at(call, number) ? &club_life_facebook.made[number] : NULL;
}

static https_outcome life_facebook_change(const https_exchange *call, https_reply *reply) {
    club_life_facebook_post *made = life_facebook_named(call);
    bool deletes = life_facebook_method(call, "DELETE");
    if (deletes) club_life_facebook.deletes++;
    else club_life_facebook.edits++;
    if (deletes && club_life_facebook.refuse_deletes) return life_facebook_say(call, reply, 403, life_facebook_no_right);
    if (made != NULL && deletes) made->gone = true;
    if (made != NULL && !deletes) life_facebook_text(made, call->wire->body);
    if (club_life_facebook.lose_changes > 0u) return life_facebook_lose(&club_life_facebook.lose_changes, reply);
    if (made == NULL) return life_facebook_say(call, reply, LIFE_FACEBOOK_BAD_REQUEST, life_facebook_none);
    return life_facebook_say(call, reply, LIFE_FACEBOOK_OK, "{\"success\":true}");
}

https_outcome club_life_facebook_answer(const https_exchange *call, https_reply *reply) {
    if (club_life_facebook.not_reached > 0u) {
        club_life_facebook.not_reached--;
        return HTTPS_UNREACHABLE;
    }
    if (life_facebook_method(call, "GET")) return life_facebook_list(call, reply);
    if (life_facebook_has(call, "/feed") || life_facebook_has(call, "/photos")) return life_facebook_send(call, reply);
    return life_facebook_change(call, reply);
}
