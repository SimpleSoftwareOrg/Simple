#include <stdio.h>
#include <string.h>

#include "systems/posting/system/walks/tests/posting_walk_kept.h"
#include "systems/posting/system/walks/tests/posting_walk_kit.h"

enum { PLAY_NAME = 64 };

typedef struct play_start {
    size_t length;
    uint8_t channel;
    uint8_t kind;
    bool has_twin;
} play_start;

static bool walk_is_a_start(const play_start *start) {
    return start->channel != WALK_GOOGLE || (start->kind != WALK_NO_EVENT && start->kind != WALK_WEEK_NO_EVENT);
}

static uint8_t walk_channel_of(char first) {
    if (first == '3') return WALK_GOOGLE;
    return first == '4' ? WALK_FACEBOOK : WALK_TELEGRAM;
}

static play_start walk_start_of(const char *story) {
    play_start start = {.channel = walk_channel_of(story[0]), .has_twin = story[0] == '2'};
    if (start.channel != WALK_TELEGRAM || start.has_twin) start.length = 1u;
    if (story[start.length] == '\0' || strchr("hnWQZ", story[start.length]) == NULL) return start;
    start.kind = (uint8_t)story[start.length];
    start.length += 1u;
    return start;
}

size_t walk_start_length(const char *story) {
    return walk_start_of(story).length;
}

static void walk_keep_story(const char *story, size_t length, size_t start) {
    char name[PLAY_NAME];
    if (length >= sizeof name) return;
    (void)snprintf(name, sizeof name, "%.*s", (int)length, story);
    walk_kept_add(name, start);
}

static bool walk_is_played_again(const char *story) {
    static char last[PLAY_NAME];
    const bool is_again = strcmp(last, story) == 0;
    (void)snprintf(last, sizeof last, "%s", story);
    return is_again;
}

bool walk_play_until(ctest_t *test, const char *story, char *refused) {
    const play_start start = walk_start_of(story);
    size_t played = start.length;
    *refused = '\0';
    if (start.length != 0u) *refused = story[start.length - 1u];
    if (!walk_is_a_start(&start)) return false;
    if (walk_kept_back(story, start.length, &played)) {
        walk_now()->test = test;
    } else {
        walk_open(test, start.channel, start.kind, start.has_twin);
        walk_keep_story(story, played, start.length);
    }
    for (; story[played] != '\0'; played++) {
        *refused = story[played];
        if (!walk_act(test, story[played])) return false;
        if (story[played + 1u] != '\0' || walk_is_played_again(story)) walk_keep_story(story, played + 1u, start.length);
    }
    *refused = '\0';
    return true;
}

bool walk_play(ctest_t *test, const char *story) {
    char refused;
    return walk_play_until(test, story, &refused);
}
