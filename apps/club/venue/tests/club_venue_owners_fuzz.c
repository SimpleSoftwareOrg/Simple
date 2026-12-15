#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/venue/club_venue.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { ROOM = 400, MODEL_MOST = 4, MODEL_LONGEST = 64 };

typedef struct model_list {
    uint32_t count;
    uint32_t starts[MODEL_MOST];
    uint32_t lengths[MODEL_MOST];
} model_list;

static char room[ROOM];
static people_owners parsed;

static bool printable(char letter) {
    return letter > ' ' && letter <= '~';
}

static bool model_email(const char *text, uint32_t length) {
    uint32_t signs = 0;
    if (length < 3u || length > MODEL_LONGEST || text[0] == '@' || text[length - 1u] == '@') return false;
    for (uint32_t place = 0; place < length; place++) {
        if (!printable(text[place])) return false;
        if (text[place] == '@') signs++;
    }
    return signs == 1u;
}

static char folded(char letter) {
    char lowered = letter;
    if (letter >= 'A' && letter <= 'Z') lowered += 'a' - 'A';
    return lowered;
}

static bool model_repeats(const model_list *list, const char *text, uint32_t start, uint32_t length) {
    for (uint32_t index = 0; index < list->count; index++) {
        bool same = list->lengths[index] == length;
        for (uint32_t place = 0; same && place < length; place++) {
            same = folded(text[list->starts[index] + place]) == folded(text[start + place]);
        }
        if (same) return true;
    }
    return false;
}

static club_venue_rule model_part(model_list *list, const char *text, uint32_t start, uint32_t length) {
    if (list->count >= MODEL_MOST) return VENUE_TOO_MANY_OWNERS;
    if (!model_email(text + start, length)) return VENUE_NOT_EMAILS;
    if (model_repeats(list, text, start, length)) return VENUE_REPEATED_EMAIL;
    list->starts[list->count] = start;
    list->lengths[list->count] = length;
    list->count++;
    return VENUE_OK;
}

static club_venue_rule model_parse(const char *text, uint32_t length, model_list *list) {
    uint32_t start = 0;
    memset(list, 0, sizeof *list);
    if (length == 0u) return VENUE_OK;
    for (uint32_t place = 0; place <= length; place++) {
        club_venue_rule rule;
        if (place < length && text[place] != ',') continue;
        rule = model_part(list, text, start, place - start);
        if (rule != VENUE_OK) return rule;
        start = place + 1u;
    }
    return VENUE_OK;
}

static char shaped(uint8_t byte, uint8_t seed) {
    static const char letters[] = "abAB@,.~ \x7f";
    char letter;
    if (byte < 200u) return letters[(byte + seed) % 10u];
    memcpy(&letter, &byte, 1);
    return letter;
}

static uint32_t make_value(const uint8_t *data, size_t size) {
    uint32_t length = 0;
    uint8_t seed = size > 0u ? data[0] : 0u;
    for (size_t place = 1; place < size && length < ROOM; place++) {
        uint8_t byte = data[place];
        if (byte >= 240u) {
            uint32_t run = (byte - 239u) * 8u;
            for (uint32_t step = 0; step < run && length < ROOM; step++) room[length++] = 'r';
            continue;
        }
        room[length++] = shaped(byte, seed);
    }
    return length;
}

static void require(bool holds) {
    if (!holds) abort();
}

static void compare(const model_list *list, club_venue_rule rule, club_venue_refusal refusal) {
    require(refusal.rule == rule && refusal.key == VENUE_KEY_OWNERS);
    if (rule != VENUE_OK) {
        require(parsed.count == 0u);
        return;
    }
    require(parsed.count == list->count);
    for (uint32_t index = 0; index < MODEL_MOST; index++) {
        uint32_t bytes = index < list->count ? list->lengths[index] : 0u;
        require(parsed.email_bytes[index] == bytes);
        require(memcmp(parsed.email[index], room + (index < list->count ? list->starts[index] : 0u), bytes) == 0);
        for (uint32_t place = bytes; place < PEOPLE_EMAIL_MAX; place++) require(parsed.email[index][place] == 0);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    model_list list;
    uint32_t length = make_value(data, size);
    club_venue_rule rule = model_parse(room, length, &list);
    club_venue_refusal refusal = club_venue_owners((core_str_t){room, length}, &parsed);
    compare(&list, rule, refusal);
    return 0;
}
