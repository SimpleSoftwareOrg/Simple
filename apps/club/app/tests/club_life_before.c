#include "apps/club/app/tests/club_life_before.h"

#include <string.h>

#include "apps/club/app/tests/club_order_kit.h"
#include "systems/posting/editorial/drafting/drafting.h"

enum {
    BEFORE_CHANNEL = 10,
    BEFORE_MOVED_EVENT = 3,
    BEFORE_SOON_S = 120,
    BEFORE_PASS_S = 240
};

static const char before_route[] = "\"action\":\"route_set\",\"route_id\":11,\"channel\":10,\"brand\":1,\"kind_mask\":1,"
                                   "\"enabled\":true,\"lang\":\"en\"";

static uint32_t before_move(uint32_t number) {
    return number == BEFORE_MOVED_EVENT ? 1u : 0u;
}

void club_life_before_world(uint32_t number) {
    club_order_world_set(number, before_move(number), "published");
}

int64_t club_life_before_start(uint32_t number) {
    return club_order_start_of(number, before_move(number));
}

static bool before_sync(void) {
    return club_life_call("sync", "\"action\":\"run\"") && club_life_pass(BEFORE_PASS_S);
}

static club_life_before_post *before_add(club_life_before *before, club_life_was was, const char *key) {
    club_life_before_post *post = &before->posts[before->count];
    if (before->count >= CLUB_LIFE_BEFORE_POSTS) return NULL;
    post->was = was;
    (void)snprintf(post->key, sizeof post->key, "%s", key);
    before->count++;
    return post;
}

static bool before_plan(club_life_before_post *post, uint32_t after_s) {
    post->due_utc = club_life_wall() + after_s;
    return club_life_approve(post->post) && club_life_schedule_at(post->post, post->due_utc);
}

static bool before_by_hand(club_life_before *before, club_life_was was, const char *key, uint32_t after_s) {
    club_life_before_post *post = before_add(before, was, key);
    return post != NULL && club_life_compose(key, CLUB_LIFE_DAY_S, post->post) && before_plan(post, after_s);
}

static club_life_before_post *before_event(club_life_before *before, club_life_was was, uint32_t number) {
    char name[CLUB_LIFE_BEFORE_KEY];
    uint8_t event_id[16];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    club_life_before_post *post;
    (void)snprintf(name, sizeof name, "Night %02u", (unsigned)number);
    club_order_id(event_id, number);
    post = before_add(before, was, name);
    if (post == NULL || !drafting_post_id(event_id, BEFORE_CHANNEL, "en", post_id)) return NULL;
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(post->post + 2u * index, 3, "%02x", (unsigned)post_id[index]);
    }
    return club_life_show(post->post) ? post : NULL;
}

static bool before_events(club_life_before *before) {
    club_life_before_post *planned;
    club_life_before_post *approved;
    club_life_before_post *stale;
    for (uint32_t number = 1; number <= CLUB_LIFE_BEFORE_EVENTS; number++) {
        club_order_world_set(number, 0, "published");
    }
    if (!before_sync()) return false;
    planned = before_event(before, CLUB_LIFE_WAS_PLANNED, 1);
    approved = before_event(before, CLUB_LIFE_WAS_APPROVED, 2);
    stale = before_event(before, CLUB_LIFE_WAS_STALE, BEFORE_MOVED_EVENT);
    if (planned == NULL || approved == NULL || stale == NULL) return false;
    if (before_event(before, CLUB_LIFE_WAS_DRAFT, CLUB_LIFE_BEFORE_EVENTS) == NULL) return false;
    if (!before_plan(planned, CLUB_LIFE_HOUR_S) || !club_life_approve(approved->post)) return false;
    if (!before_plan(stale, CLUB_LIFE_HOUR_S)) return false;
    club_life_before_world(BEFORE_MOVED_EVENT);
    return before_sync();
}

static bool before_club(void) {
    if (!club_life_start(CLUB_LIFE_HAS_KEY | CLUB_LIFE_HAS_CALENDAR)) return false;
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) {
        if (!club_life_setup(number)) return false;
    }
    return club_life_call("posting", before_route) && club_life_switch(true);
}

bool club_life_before_play(club_life_before *before) {
    before->count = 0;
    if (!before_club() || !before_events(before)) return false;
    if (!before_by_hand(before, CLUB_LIFE_WAS_LIVE, "before-live", BEFORE_SOON_S)) return false;
    if (!club_life_pass(BEFORE_PASS_S) || club_life_telegram.sends != 1u) return false;
    if (!before_by_hand(before, CLUB_LIFE_WAS_PLANNED, "before-hour", CLUB_LIFE_HOUR_S)) return false;
    if (!before_by_hand(before, CLUB_LIFE_WAS_PLANNED, "before-soon", BEFORE_SOON_S)) return false;
    before->stopped_utc = club_life_wall();
    return club_sim_stopped();
}

bool club_life_before_write(const club_life_before *before, FILE *notes) {
    if (fprintf(notes, "%s %lld\n", before->version, (long long)before->stopped_utc) <= 0) return false;
    for (uint32_t index = 0; index < before->count; index++) {
        const club_life_before_post *post = &before->posts[index];
        if (fprintf(notes, "%u %lld %s %s\n", (unsigned)post->was, (long long)post->due_utc, post->post, post->key) <= 0) return false;
    }
    return true;
}
