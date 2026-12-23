#include "apps/club/app/tests/club_life_two.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"

enum { TWO_BODY = 640, TWO_HASH = 64 };

club_life_two_side club_life_two[CLUB_LIFE_TWO_PEOPLE];

static const char *const two_people[CLUB_LIFE_TWO_PEOPLE] = {"caller01", "caller06"};

void club_life_two_ask(uint32_t side, const char *action, const char *post, const char *more) {
    const char *name = strcmp(action, "resolve") == 0 ? "pub_id" : "post_id";
    (void)snprintf(club_life_two[side].arguments, sizeof club_life_two[side].arguments, "\"action\":\"%s\",\"%s\":\"%s\"%s", action,
                   name, post, more);
}

bool club_life_two_approve(uint32_t side, const char *post) {
    static const char before[] = "\\u000acontent_hash: ";
    char more[TWO_HASH * 2];
    const char *place = club_life_show(post) ? strstr(club_life_reply(), before) : NULL;
    if (place == NULL) return false;
    (void)snprintf(more, sizeof more, ",\"content_hash\":\"%.64s\"", place + strlen(before));
    club_life_two_ask(side, "approve", post, more);
    return true;
}

static uint32_t two_send(uint32_t side, uint64_t at_ms) {
    static char bodies[CLUB_LIFE_TWO_PEOPLE][TWO_BODY];
    hostsim_request request = {.token = hostsim_token(two_people[side])};
    int written = snprintf(bodies[side], sizeof bodies[side],
                           "{\"jsonrpc\":\"2.0\",\"id\":9,\"method\":\"tools/call\","
                           "\"params\":{\"name\":\"posting\",\"arguments\":{%s}}}",
                           club_life_two[side].arguments);
    if (written <= 0 || (size_t)written >= sizeof bodies[side]) return 0;
    request.body = (core_str_t){bodies[side], (size_t)written};
    return hostsim_post(&club_sim_host, at_ms, &request);
}

static bool two_keep(uint32_t side, uint32_t client) {
    core_str_t body = hostsim_body_of(&club_sim_host, client);
    size_t length = body.len < CLUB_LIFE_TWO_REPLY ? body.len : CLUB_LIFE_TWO_REPLY - 1u;
    if (length > 0u) memcpy(club_life_two[side].reply, body.ptr, length);
    club_life_two[side].reply[length] = '\0';
    club_life_two[side].is_good = length > 0u && strstr(club_life_two[side].reply, "\"isError\":true") == NULL;
    return length > 0u;
}

bool club_life_two_at_once(uint32_t first) {
    uint32_t second = CLUB_LIFE_TWO_PEOPLE - 1u - first;
    uint64_t now_ms;
    uint32_t early;
    uint32_t late;
    club_sim_host.client_count = 0;
    now_ms = hostsim_now(&club_sim_host);
    early = two_send(first, now_ms);
    late = two_send(second, now_ms);
    if (early == 0u || late == 0u || hostsim_settle(&club_sim_host) != HOSTSIM_RUNNING) return false;
    return two_keep(first, early) && two_keep(second, late);
}

bool club_life_two_says(uint32_t side, const char *words) {
    if (strstr(club_life_two[side].reply, words) != NULL) return true;
    (void)fprintf(stderr, "wanted: %s, got: %.900s\n", words, club_life_two[side].reply);
    return false;
}
