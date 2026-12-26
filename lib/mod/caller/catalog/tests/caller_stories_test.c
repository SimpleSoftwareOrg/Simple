#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/caller/catalog/caller_checks.h"
#include "lib/rt/evcat/evcat.h"

enum { ROOM = CALLER_KNOWN_SEALED_BYTES + CALLER_SEALED_TAIL_MAX, HEX = 2 * CALLER_KNOWN_SEALED_BYTES + 1, STORIES = 19 };

typedef enum { ASK, KNOWN, REFUSED } story_sort;

typedef struct story_line {
    uint8_t story;
    story_sort sort;
    uint32_t start;
    uint32_t counter;
    char who;
    uint16_t digest_key;
    uint32_t person;
    uint32_t waiting;
    uint32_t waiting_free;
    uint16_t address_bytes;
    uint16_t name_bytes;
    uint8_t seal_version;
    uint8_t key_sort;
    uint8_t word;
} story_line;

static const story_line lines[] = {
    {1, ASK, 2, 1, 'B', 1, 0, 0, 0, 0, 0, 0, 3, 1},
    {1, KNOWN, 2, 1, 'B', 1, 6, 0, 0, 0, 32, 1, 1, 0},
    {1, KNOWN, 2, 0, 'A', 1, 4, 0, 0, 0, 33, 1, 1, 2},
    {1, KNOWN, 2, 0, 'B', 1, 6, 0, 0, 0, 32, 1, 1, 1},
    {2, ASK, 2, 1, 'B', 1, 0, 0, 0, 0, 0, 0, 3, 1},
    {2, KNOWN, 2, 1, 'B', 1, 6, 0, 0, 0, 32, 1, 1, 0},
    {3, KNOWN, 2, 0, 'A', 1, 4, 0, 0, 0, 33, 1, 1, 2},
    {3, ASK, 2, 1, 'C', 1, 0, 0, 0, 0, 0, 0, 3, 1},
    {3, REFUSED, 2, 1, 'C', 1, 0, 0, 0, 0, 0, 0, 0, 3},
    {3, ASK, 2, 2, 'C', 1, 0, 0, 0, 0, 0, 0, 3, 1},
    {3, REFUSED, 2, 2, 'C', 1, 0, 0, 0, 0, 0, 0, 0, 5},
    {3, KNOWN, 2, 0, 'C', 1, 7, 0, 0, 0, 34, 1, 1, 1},
    {4, ASK, 1, 1, 'A', 1, 0, 0, 0, 0, 0, 0, 3, 4},
    {4, REFUSED, 1, 1, 'A', 1, 0, 0, 0, 0, 0, 0, 0, 4},
    {4, KNOWN, 1, 0, 'A', 1, 1, 0, 0, 0, 33, 1, 1, 1},
    {4, KNOWN, 1, 0, 'A', 1, 1, 0, 0, 0, 33, 1, 1, 2},
    {5, ASK, 2, 1, 'B', 1, 0, 0, 0, 0, 0, 0, 3, 1},
    {5, KNOWN, 2, 0, 'A', 1, 4, 0, 0, 0, 33, 1, 1, 2},
    {5, KNOWN, 2, 1, 'B', 1, 6, 0, 0, 0, 32, 1, 1, 1},
    {5, ASK, 2, 2, 'B', 1, 0, 0, 0, 0, 0, 0, 3, 1},
    {5, REFUSED, 2, 2, 'B', 1, 0, 0, 0, 0, 0, 0, 0, 3},
    {5, KNOWN, 2, 0, 'B', 1, 9, 0, 0, 0, 32, 1, 1, 1},
    {6, ASK, 2, 9, 'B', 1, 0, 0, 0, 0, 0, 0, 3, 1},
    {6, KNOWN, 3, 0, 'A', 2, 4, 0, 0, 0, 33, 1, 1, 2},
    {6, KNOWN, 3, 0, 'B', 2, 6, 0, 0, 0, 32, 1, 1, 1},
    {6, REFUSED, 2, 9, 'B', 1, 0, 0, 0, 0, 0, 0, 0, 6},
    {7, KNOWN, 2, 0, 'A', 1, 4, 0, 0, 0, 33, 1, 1, 2},
    {7, KNOWN, 2, 0, 'B', 1, 6, 0, 0, 0, 32, 1, 1, 1},
    {7, KNOWN, 2, 0, 'D', 1, 4, 0, 0, 0, 33, 1, 1, 2},
    {7, KNOWN, 2, 0, 'A', 1, 6, 0, 0, 0, 32, 1, 1, 1},
    {7, KNOWN, 3, 0, 'D', 1, 4, 0, 0, 0, 33, 1, 1, 1},
    {7, KNOWN, 3, 0, 'A', 1, 6, 0, 0, 0, 32, 1, 1, 1},
    {8, ASK, 1, 1, 'E', 1, 0, 40, 0, 52, 40, 1, 3, 1},
    {8, KNOWN, 1, 1, 'E', 1, 12, 40, 0, 0, 40, 1, 3, 0},
    {8, KNOWN, 2, 0, 'E', 1, 12, 40, 0, 0, 40, 1, 3, 0},
    {8, KNOWN, 2, 0, 'E', 1, 12, 0, 40, 0, 40, 1, 1, 0},
    {9, ASK, 1, 1, 'F', 1, 0, 41, 0, 52, 0, 1, 3, 1},
    {9, REFUSED, 1, 1, 'F', 1, 0, 0, 41, 0, 0, 0, 0, 6},
    {9, ASK, 2, 1, 'F', 1, 0, 42, 0, 52, 0, 1, 3, 1},
    {9, KNOWN, 2, 1, 'F', 1, 1, 42, 0, 0, 0, 0, 3, 0},
    {9, KNOWN, 2, 0, 'F', 1, 1, 0, 42, 0, 33, 1, 1, 0},
    {10, ASK, 2, 1, 'B', 1, 0, 0, 0, 0, 0, 0, 3, 1},
    {10, KNOWN, 2, 1, 'B', 1, 6, 0, 0, 0, 32, 1, 1, 0},
    {11, KNOWN, 2, 0, 'B', 1, 6, 0, 0, 0, 32, 1, 1, 0},
    {12, KNOWN, 1, 0, 'B', 1, 6, 0, 0, 0, 32, 1, 1, 0},
    {12, ASK, 1, 1, 'G', 1, 0, 43, 0, 50, 0, 1, 3, 1},
    {12, ASK, 1, 3, 'H', 1, 0, 44, 0, 50, 0, 1, 3, 1},
    {12, REFUSED, 1, 1, 'G', 1, 0, 0, 43, 0, 0, 0, 0, 2},
    {12, REFUSED, 1, 3, 'H', 1, 0, 0, 44, 0, 0, 0, 0, 2},
    {13, KNOWN, 2, 0, 'A', 1, 4, 0, 0, 0, 33, 1, 1, 2},
    {13, KNOWN, 2, 0, 'B', 1, 6, 0, 0, 0, 32, 1, 1, 2},
    {13, KNOWN, 3, 0, 'A', 1, 4, 0, 0, 0, 33, 1, 1, 2},
    {13, KNOWN, 3, 0, 'B', 1, 6, 0, 0, 0, 32, 1, 1, 1},
    {14, ASK, 1, 1, 'E', 1, 0, 40, 0, 52, 40, 1, 3, 1},
    {14, KNOWN, 1, 1, 'E', 1, 12, 40, 0, 0, 40, 1, 3, 0},
    {14, ASK, 2, 1, 'B', 1, 0, 45, 0, 50, 0, 1, 3, 1},
    {14, KNOWN, 2, 1, 'B', 1, 6, 0, 45, 0, 32, 1, 1, 0},
    {14, ASK, 2, 2, 'E', 1, 0, 46, 0, 52, 40, 1, 3, 1},
    {14, KNOWN, 2, 2, 'E', 1, 12, 40, 46, 0, 40, 1, 3, 0},
    {14, KNOWN, 2, 0, 'E', 1, 12, 0, 40, 0, 40, 1, 1, 0},
    {15, ASK, 1, 1, 'E', 1, 0, 40, 0, 52, 40, 1, 3, 1},
    {15, KNOWN, 1, 1, 'E', 1, 12, 40, 0, 0, 40, 1, 3, 0},
    {15, KNOWN, 2, 0, 'E', 1, 12, 40, 0, 0, 40, 1, 3, 0},
    {15, ASK, 2, 1, 'E', 1, 0, 47, 0, 52, 40, 1, 3, 1},
    {15, KNOWN, 2, 1, 'E', 1, 13, 47, 0, 0, 40, 1, 3, 0},
    {16, ASK, 1, 1, 'E', 1, 0, 40, 0, 52, 0, 1, 3, 1},
    {16, ASK, 1, 2, 'E', 1, 0, 40, 0, 52, 0, 1, 3, 1},
    {16, KNOWN, 1, 1, 'E', 1, 12, 40, 0, 0, 0, 0, 3, 0},
    {16, ASK, 2, 1, 'E', 1, 0, 48, 0, 52, 0, 1, 3, 1},
    {16, REFUSED, 1, 2, 'E', 1, 0, 0, 0, 0, 0, 0, 0, 6},
    {16, KNOWN, 2, 1, 'E', 1, 12, 40, 48, 0, 0, 0, 3, 0},
    {17, ASK, 1, 1, 'E', 1, 0, 40, 0, 52, 40, 1, 3, 1},
    {17, KNOWN, 1, 1, 'E', 1, 12, 40, 0, 0, 40, 1, 3, 0},
    {17, ASK, 1, 2, 'E', 1, 0, 44, 0, 52, 40, 1, 3, 1},
    {17, KNOWN, 1, 2, 'E', 1, 13, 44, 0, 0, 40, 1, 3, 0},
    {18, ASK, 1, 1, 'E', 1, 0, 40, 0, 52, 0, 1, 3, 1},
    {18, KNOWN, 1, 1, 'E', 1, 12, 40, 0, 0, 0, 0, 3, 0},
    {18, ASK, 1, 2, 'E', 1, 0, 49, 0, 52, 0, 1, 3, 1},
    {18, REFUSED, 1, 2, 'E', 1, 0, 0, 49, 0, 0, 0, 0, 3},
    {19, KNOWN, 1, 0, 'B', 1, 6, 0, 0, 0, 32, 1, 1, 0},
    {19, ASK, 1, 1, 'E', 1, 0, 40, 0, 52, 40, 1, 3, 1},
    {19, ASK, 1, 2, 'E', 1, 0, 40, 0, 52, 40, 1, 3, 1},
    {19, REFUSED, 1, 1, 'E', 1, 0, 0, 40, 0, 0, 0, 0, 2},
    {19, KNOWN, 1, 2, 'E', 1, 12, 40, 0, 0, 40, 1, 3, 0},
    {19, KNOWN, 1, 0, 'E', 1, 12, 0, 40, 0, 40, 1, 1, 0},
};

enum { LINES = sizeof lines / sizeof lines[0] };

static unsigned char payload[ROOM];
static char hex[HEX];

static bool put_ask(const story_line *line) {
    caller_ask_sealed ask = {.conn = (uint64_t)line->start << CALLER_START_PLACE | line->counter, .waiting = line->waiting,
                             .digest_key = line->digest_key, .address_bytes = line->address_bytes, .name_bytes = line->name_bytes,
                             .seal_version = line->seal_version, .key_sort = line->key_sort, .caller = line->word};
    memset(ask.address_digest, line->who, sizeof ask.address_digest);
    memcpy(payload, &ask, sizeof ask);
    return caller_ask_sealed_sound(&ask);
}

static bool put_known(const story_line *line) {
    caller_known_sealed known = {.conn = (uint64_t)line->start << CALLER_START_PLACE | line->counter, .person = line->person,
                                 .waiting = line->waiting, .digest_key = line->digest_key, .address_bytes = line->address_bytes,
                                 .name_bytes = line->name_bytes, .seal_version = line->seal_version, .key_sort = line->key_sort,
                                 .is_owner = line->word, .waiting_free = line->waiting_free};
    memset(known.address_digest, line->who, sizeof known.address_digest);
    memcpy(payload, &known, sizeof known);
    return caller_known_sealed_sound(&known);
}

static bool put_refused(const story_line *line) {
    caller_refused_sealed refused = {.conn = (uint64_t)line->start << CALLER_START_PLACE | line->counter,
                                     .waiting_free = line->waiting_free, .digest_key = line->digest_key, .reason = line->word};
    memset(refused.address_digest, line->who, sizeof refused.address_digest);
    memcpy(payload, &refused, sizeof refused);
    return caller_refused_sealed_sound(&refused);
}

static bool put(const story_line *line) {
    memset(payload, 'x', sizeof payload);
    if (line->sort == ASK) return put_ask(line);
    return line->sort == KNOWN ? put_known(line) : put_refused(line);
}

static const ev_entry *entry_of(const story_line *line) {
    if (line->sort == ASK) return &caller_ask_sealed_entry;
    return line->sort == KNOWN ? &caller_known_sealed_entry : &caller_refused_sealed_entry;
}

static const char *bytes_of(ctest_t *test, const story_line *line) {
    uint32_t bytes = entry_of(line)->fixed_bytes;
    CHECK(test, put(line));
    for (uint32_t index = 0; index < bytes; index++) CHECK_EQ_I64(test, snprintf(hex + 2 * index, 3, "%02x", payload[index]), 2);
    return hex;
}

static void t_every_line_of_the_stories_is_good(ctest_t *test) {
    uint32_t stories = 0;
    for (size_t index = 0; index < LINES; index++) {
        const story_line *line = &lines[index];
        const ev_entry *entry = entry_of(line);
        uint32_t length = entry->fixed_bytes + line->address_bytes + line->name_bytes;
        CHECK(test, put(line));
        CHECK_EQ_I64(test, evcat_layout(entry, payload, length), EVCAT_VALID);
        CHECK_EQ_I64(test, evcat_values(entry, payload, length), EVCAT_VALID);
        stories |= 1u << line->story;
    }
    CHECK_EQ_U64(test, stories, (1u << (STORIES + 1)) - 2u);
}

static void t_three_lines_keep_their_bytes(ctest_t *test) {
    static const story_line ask = {14, ASK, 2, 2, 'E', 1, 0, 46, 0, 52, 40, 1, 3, 1};
    static const story_line known = {14, KNOWN, 2, 2, 'E', 1, 12, 40, 46, 0, 40, 1, 3, 0};
    static const story_line refused = {18, REFUSED, 1, 2, 'E', 1, 0, 0, 49, 0, 0, 0, 0, 3};
    CHECK_EQ_STR(test, bytes_of(test, &ask),
                 "0200000002000000" "4545454545454545454545454545454545454545454545454545454545454545"
                 "2e000000" "0100" "3400" "2800" "01" "03" "01" "00" "0000");
    CHECK_EQ_STR(test, bytes_of(test, &known),
                 "0200000002000000" "4545454545454545454545454545454545454545454545454545454545454545"
                 "0c000000" "28000000" "0100" "0000" "2800" "01" "03" "00" "00" "0000" "2e000000");
    CHECK_EQ_STR(test, bytes_of(test, &refused),
                 "0200000001000000" "4545454545454545454545454545454545454545454545454545454545454545"
                 "31000000" "0100" "03" "00");
}

CTEST_SUITE("caller_stories",
            {"every_line_of_the_stories_is_good", t_every_line_of_the_stories_is_good},
            {"three_lines_keep_their_bytes", t_three_lines_keep_their_bytes})
