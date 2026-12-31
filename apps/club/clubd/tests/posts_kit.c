#include "apps/club/clubd/tests/posts_kit.h"
#include "lib/sim/testfit/testfit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { POSTS_HASH_DIGITS = 64, POSTS_ARGUMENTS_BYTES = 512, POSTS_TARGET_BYTES = 128, POSTS_DAY_S = 86400, POSTS_SOON_S = 120, POSTS_SENT_MS = 720000 };
enum { KIT_OPEN_BYTES = 1024 };

static const char posts_wrong[] = "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: chat -1009998887776 has no such topic\"}";
const char *const posts_kit_texts[POSTS_KIT_POSTS] = {"Quiz night: bring two friends and one good guess.", "Vinyl evening: the needle drops at nine.",
                                                      "Open stage: ten chairs, one microphone.", "Film night: the curtain opens at ten.",
                                                      "Garden breakfast \xf0\x9f\x8c\xb8 with music."};
char posts_kit_numbers[POSTS_KIT_POSTS][POSTS_KIT_DIGITS + 1];
static char posts_arguments[POSTS_ARGUMENTS_BYTES];
static char posts_target[POSTS_TARGET_BYTES];

static long long posts_wall(void) {
    return (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000);
}

static bool posts_digits(const char *mark, char *into, uint32_t digits) {
    const char *place = strstr(keys_kit_reply, mark);
    if (place == NULL || strspn(place + strlen(mark), "0123456789abcdef") < digits) return false;
    memcpy(into, place + strlen(mark), digits);
    into[digits] = '\0';
    return true;
}

static bool posts_compose(uint32_t which) {
    (void)snprintf(posts_arguments, sizeof posts_arguments,
                   "\"action\":\"compose\",\"key\":\"invented-%u\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,\"text\":\"%s\"",
                   (unsigned)which, posts_wall() + (long long)(which + 3u) * POSTS_DAY_S, posts_kit_texts[which]);
    return keys_kit_call("caller01", "posting", posts_arguments) && posts_digits("post: ", posts_kit_numbers[which], POSTS_KIT_DIGITS);
}

static bool posts_about(const char *action, uint32_t which, const char *rest) {
    (void)snprintf(posts_arguments, sizeof posts_arguments, "\"action\":\"%s\",\"post_id\":\"%s\"%s", action, posts_kit_numbers[which], rest);
    return keys_kit_call("caller01", "posting", posts_arguments);
}

bool posts_kit_plan(posts_kit_which which, uint32_t after_s) {
    static char rest[POSTS_TARGET_BYTES];
    char hash[POSTS_HASH_DIGITS + 1];
    if (!posts_about("show", which, "") || !posts_digits("content_hash: ", hash, POSTS_HASH_DIGITS)) return false;
    (void)snprintf(rest, sizeof rest, ",\"content_hash\":\"%s\"", hash);
    if (!posts_about("approve", which, rest)) return false;
    (void)snprintf(rest, sizeof rest, ",\"due_utc\":%lld", posts_wall() + after_s);
    return posts_about("schedule", which, rest);
}

static bool posts_leaves(posts_kit_which which) {
    const uint32_t before = keys_kit_sent.turned_away;
    return posts_kit_plan(which, POSTS_SOON_S) && hostsim_run_for(&clubd_kit_sim, POSTS_SENT_MS) == HOSTSIM_RUNNING && keys_kit_sent.turned_away > before;
}

static bool posts_refused(posts_kit_which which) {
    bool ran;
    keys_kit_sent.wrong = posts_wrong;
    ran = posts_leaves(which);
    keys_kit_sent.wrong = NULL;
    return ran;
}

static bool posts_not_online(posts_kit_which which) {
    char pub[POSTS_KIT_DIGITS + 1];
    bool ran;
    keys_kit_sent.lost = true;
    ran = posts_leaves(which);
    keys_kit_sent.lost = false;
    if (!ran || !keys_kit_call("caller01", "posting", "\"action\":\"waiting\"") || !posts_digits("pub ", pub, POSTS_KIT_DIGITS)) return false;
    (void)snprintf(posts_arguments, sizeof posts_arguments, "\"action\":\"resolve\",\"pub_id\":\"%s\",\"outcome\":\"not_online\"", pub);
    return keys_kit_call("caller01", "posting", posts_arguments);
}

static bool posts_zone(void) {
    return keys_kit_call("caller01", "posting",
                         "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,\"dst_start_month\":3,"
                         "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1") &&
           strstr(keys_kit_reply, "efused") == NULL;
}

static bool posts_ground(const char *more, bool has_zone) {
    return page_kit_start(more) && page_kit_club() && keys_kit_channel_ready() && (!has_zone || posts_zone());
}

static bool posts_club(const char *more, bool has_zone) {
    if (!posts_ground(more, has_zone)) return false;
    if (keys_kit_change("PUT", "", keys_kit_first) != 200) return false;
    for (uint32_t which = 0; which < POSTS_KIT_POSTS; which++) {
        if (!posts_compose(which)) return false;
    }
    return posts_kit_plan(POSTS_KIT_PLANNED, 2 * POSTS_DAY_S) && posts_not_online(POSTS_KIT_NOT_SENT) && posts_refused(POSTS_KIT_REFUSED);
}

bool posts_kit_club(const char *more) {
    return posts_club(more, true);
}

bool posts_kit_club_without_zone(const char *more) {
    return posts_club(more, false);
}

bool posts_kit_role(const char *role) {
    (void)snprintf(posts_arguments, sizeof posts_arguments, "\"action\":\"editors_set\",\"person\":1,\"role\":%s", role);
    return keys_kit_call("caller01", "posting", posts_arguments);
}

bool posts_kit_look(const char *address, const char *token) {
    (void)snprintf(posts_target, sizeof posts_target, "/look?at=%s&wide=412&line=38", address);
    clubd_kit_sim.client_count = 0;
    return page_kit_get(posts_target, token) == 200;
}

bool posts_kit_look_at(posts_kit_which which, const char *token) {
    char address[POSTS_TARGET_BYTES];
    (void)snprintf(address, sizeof address, "/posts/%s", posts_kit_numbers[which]);
    return posts_kit_look(address, token);
}

bool posts_kit_open(uint32_t after_s) {
    static char lines[KIT_OPEN_BYTES];
    const int written = snprintf(lines, sizeof lines, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    if (written <= 0 || (size_t)written >= sizeof lines || !posts_kit_club(lines)) return false;
    return after_s == 0u || posts_kit_plan(POSTS_KIT_WAITING, after_s);
}

bool posts_kit_call(const char *words) {
    return keys_kit_call("caller01", "posting", words) && strstr(keys_kit_reply, "efused") == NULL;
}

bool posts_kit_run(uint32_t rounds, uint64_t round_ms) {
    for (uint32_t round = 0; round < rounds; round++) {
        if (hostsim_run_for(&clubd_kit_sim, round_ms) != HOSTSIM_RUNNING) return false;
    }
    return true;
}

uint32_t posts_kit_rest(void) {
    static const char all[] = "\"Show the next ";
    static const char some[] = "\"Show ";
    const char *place = strstr(page_kit_reply, all);
    if (place != NULL) place = strstr(place, " of ");
    if (place != NULL) return testfit_u32(strtoul(place + strlen(" of "), NULL, 10));
    place = strstr(page_kit_reply, some);
    return place == NULL ? 0u : testfit_u32(strtoul(place + strlen(some), NULL, 10));
}

static bool posts_find_fact(const char *from, const char *end, const char *name, const char *value) {
    char words[POSTS_TARGET_BYTES];
    const char *place;
    (void)snprintf(words, sizeof words, "\"%s\":\"%s", name, value);
    place = strstr(from, words);
    return place != NULL && (end == NULL || place < end);
}

bool posts_kit_fact(const char *name, const char *value) {
    return posts_find_fact(page_kit_reply, NULL, name, value);
}

bool posts_kit_fact_in(const char *name, const char *values) {
    while (*values != '\0') {
        char word[POSTS_KIT_DIGITS];
        const size_t length = strcspn(values, " ");
        if (length + 2 > sizeof word) return false;
        memcpy(word, values, length);
        memcpy(word + length, "\"", 2);
        if (posts_kit_fact(name, word)) return true;
        values += length + strspn(values + length, " ");
    }
    return false;
}

static const char *posts_part_of(const char *place) {
    static const char mark[] = "\"id\":\"";
    const char *part = page_kit_reply;
    for (const char *next = strstr(part, mark); next != NULL && next < place; next = strstr(next + 1, mark)) part = next;
    return part;
}

bool posts_kit_asks_openly(const char *words) {
    static const char pick[] = "\"text\":{\"@call\":\"juiPick\",\"args\":{\"value\":{\"@path\":\"lacks\"},"
                               "\"from\":{\"look_only\":\"This login only looks.\"},\"otherwise\":";
    for (const char *place = strstr(page_kit_reply, words); place != NULL; place = strstr(place + 1, words)) {
        const char *found = strstr(posts_part_of(place), pick);
        if (found == NULL || found > place) return true;
    }
    return false;
}

bool posts_kit_only_looks(void) {
    static const char key[] = "\"lacks\":";
    for (const char *place = strstr(page_kit_reply, key); place != NULL; place = strstr(place + 1, key)) {
        const char *value = place + strlen(key);
        if (strncmp(value, "null", 4) != 0 && strncmp(value, "\"look_only\"", 11) != 0) return false;
    }
    return true;
}

void posts_kit_only_row(posts_kit_which which) {
    static const char mark[] = "\"to_post\":\"/posts/";
    char words[POSTS_TARGET_BYTES];
    char *row;
    char *next;
    (void)snprintf(words, sizeof words, "%s%s", mark, posts_kit_numbers[which]);
    row = strstr(page_kit_reply, words);
    if (row == NULL) row = page_kit_reply + strlen(page_kit_reply);
    next = *row == '\0' ? NULL : strstr(row + 1, mark);
    if (next != NULL) *next = '\0';
    memmove(page_kit_reply, row, strlen(row) + 1u);
}

bool posts_kit_fact_of(const char *number, const char *name, const char *value) {
    static const char mark[] = "\"to_post\":\"/posts/";
    char words[POSTS_TARGET_BYTES];
    const char *row;
    (void)snprintf(words, sizeof words, "%s%s", mark, number);
    row = strstr(page_kit_reply, words);
    return row != NULL && posts_find_fact(row, strstr(row + 1, mark), name, value);
}
