#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/face/lead/lead.h"
#include "ctest/ctest.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { LEAD_GEN_QUESTIONS = 20000, LEAD_GEN_HOSTILE_LEN = 5000 };

static uint64_t lead_gen_seed = 0x9E3779B97F4A7C15ULL;
static lead_facts lead_gen_facts;
static lead_words lead_gen_one;
static lead_words lead_gen_two;
static char lead_gen_hostile[LEAD_GEN_HOSTILE_LEN + 1];

static const char *const lead_gen_names[] = {
    "",
    "Lantern Night",
    "Paper Boats",
    "Нощен клуб",
    "A\nB\t\xE2\x80\xAE\x43",
    "Party \xF0\x9F\x91\xA8\xE2\x80\x8D\xF0\x9F\x91\xA9\xE2\x80\x8D\xF0\x9F\x91\xA7",
    " \xE2\x80\xAE\x01 ",
    "1\xEF\xB8\x8F\xE2\x83\xA3 Stars \xF0\x9F\x87\xA7\xF0\x9F\x87\xAC",
    "Very long hall name with \xF0\x9F\x91\x8D\xF0\x9F\x8F\xBD and extra words for the border check"
};

static const char *const lead_gen_times[] = {"", "22:00", "01:00", "05:00", " \n ", "\xE2\x80\xAE\x30\x33:00"};
static const char *const lead_gen_places[] = {"", "Bar 2", "Door", "Main \n Deck", "Stage \xE2\x80\xAE 3"};
static const char *const lead_gen_days[] = {"", "Fri 22 January", "Sat 23 January", "\nSun 24\tJanuary"};

static uint64_t lead_gen_next_u64(void) {
    uint64_t value = 0;
    lead_gen_seed += 0x9E3779B97F4A7C15ULL;
    value = lead_gen_seed;
    value = (value ^ (value >> 30u)) * 0xBF58476D1CE4E5B9ULL;
    value = (value ^ (value >> 27u)) * 0x94D049BB133111EBULL;
    return value ^ (value >> 31u);
}

static core_str_t lead_gen_pick(const char *const *table, size_t count) {
    return core_str_from_cstr(table[lead_gen_next_u64() % count]);
}

static void lead_gen_fill_facts(void) {
    memset(&lead_gen_facts, 0, sizeof lead_gen_facts);
    lead_gen_facts.count = (uint32_t)(lead_gen_next_u64() % (LEAD_EVENTS_MAX + 1u));
    lead_gen_facts.events_left = (uint32_t)(lead_gen_next_u64() % 5u);
    lead_gen_facts.events_known = (lead_gen_next_u64() & 7u) != 0;
    for (uint32_t index = 0; index < lead_gen_facts.count; index++) {
        lead_gen_facts.events[index].name = lead_gen_pick(lead_gen_names, sizeof lead_gen_names / sizeof lead_gen_names[0]);
        lead_gen_facts.events[index].from = lead_gen_pick(lead_gen_times, sizeof lead_gen_times / sizeof lead_gen_times[0]);
        lead_gen_facts.events[index].until = lead_gen_pick(lead_gen_times, sizeof lead_gen_times / sizeof lead_gen_times[0]);
        lead_gen_facts.events[index].is_running = (lead_gen_next_u64() & 3u) == 0;
        lead_gen_facts.events[index].is_over = (lead_gen_next_u64() & 3u) == 1u;
    }
    lead_gen_facts.shift.state = (uint8_t)(lead_gen_next_u64() % 256u);
    lead_gen_facts.shift.place = lead_gen_pick(lead_gen_places, sizeof lead_gen_places / sizeof lead_gen_places[0]);
    lead_gen_facts.shift.from = lead_gen_pick(lead_gen_times, sizeof lead_gen_times / sizeof lead_gen_times[0]);
    lead_gen_facts.shift.until = lead_gen_pick(lead_gen_times, sizeof lead_gen_times / sizeof lead_gen_times[0]);
    if (lead_gen_facts.count > 0 && (lead_gen_next_u64() & 1u) != 0) {
        lead_gen_facts.shift.event = (uint8_t)(lead_gen_next_u64() % lead_gen_facts.count);
    } else {
        lead_gen_facts.shift.event = LEAD_NO_EVENT;
    }
    lead_gen_facts.next.name = lead_gen_pick(lead_gen_names, sizeof lead_gen_names / sizeof lead_gen_names[0]);
    lead_gen_facts.next.day_words = lead_gen_pick(lead_gen_days, sizeof lead_gen_days / sizeof lead_gen_days[0]);
}

static bool lead_gen_text_clean(const char *text, size_t capacity) {
    unsigned char copy[LEAD_LINE_BYTES];
    size_t len = 0;
    size_t place = 0;
    const void *zero = memchr(text, '\0', capacity);
    if (zero == NULL) return false;
    len = strlen(text);
    memcpy(copy, text, len);
    while (place < len) {
        size_t step = json_utf8_seq_len(copy + place, len - place);
        if (step == 0) return false;
        if (step == 1 && (copy[place] < 0x20u || copy[place] == 0x7Fu)) return false;
        if (step > 1 && json_utf8_hidden(copy + place, step) && !json_utf8_in_emoji(copy, len, place)) return false;
        place += step;
    }
    return true;
}

static void lead_gen_check_words(ctest_t *test, const lead_words *words) {
    size_t first_len = strlen(words->first);
    size_t second_len = strlen(words->second);
    CHECK(test, lead_gen_text_clean(words->name, sizeof words->name));
    CHECK(test, lead_gen_text_clean(words->first, sizeof words->first));
    CHECK(test, lead_gen_text_clean(words->second, sizeof words->second));
    if (first_len > 0) CHECK_EQ_U64(test, (uint8_t)words->first[first_len - 1u], (uint8_t)'.');
    if (second_len > 0) CHECK_EQ_U64(test, (uint8_t)words->second[second_len - 1u], (uint8_t)'.');
    if (lead_gen_facts.shift.state != LEAD_SHIFT_NONE) {
        CHECK(test, strstr(words->second, "do not work") == NULL);
    }
}

static void lead_gen_t_twenty_thousand(ctest_t *test) {
    lead_gen_seed = 0x123456789ABCDEF0ULL;
    for (uint32_t run = 0; run < LEAD_GEN_QUESTIONS; run++) {
        lead_gen_fill_facts();
        CHECK_EQ_U64(test, lead_write(&lead_gen_facts, &lead_gen_one), LEAD_DONE);
        CHECK_EQ_U64(test, lead_write(&lead_gen_facts, &lead_gen_two), LEAD_DONE);
        CHECK_EQ_MEM(test, &lead_gen_one, sizeof lead_gen_one, &lead_gen_two, sizeof lead_gen_two);
        lead_gen_check_words(test, &lead_gen_one);
    }
}

static void lead_gen_repeat(const char *piece, size_t piece_len, size_t total) {
    size_t offset = 0;
    while (offset + piece_len <= total) {
        memcpy(lead_gen_hostile + offset, piece, piece_len);
        offset += piece_len;
    }
    lead_gen_hostile[offset] = '\0';
}

static void lead_gen_t_hostile_runs(ctest_t *test) {
    static const char *const marks[6] = {
        "\xE2\x80\x8D", "\xEF\xB8\x8F", "\n", " ",
        "\xF0\x9F\x91\xA8\xE2\x80\x8D", "\xF0\x9F\x87\xA7"
    };
    static const size_t lens[6] = {3, 3, 1, 1, 7, 4};
    static const char *const expects[6] = {"", "", "", "", "\xE2\x80\xA6", NULL};
    for (size_t kind = 0; kind < 6u; kind++) {
        lead_gen_repeat(marks[kind], lens[kind], LEAD_GEN_HOSTILE_LEN);
        memset(&lead_gen_facts, 0, sizeof lead_gen_facts);
        lead_gen_facts.events_known = true;
        lead_gen_facts.count = 1;
        lead_gen_facts.shift.event = LEAD_NO_EVENT;
        lead_gen_facts.events[0].name = core_str_from_cstr(lead_gen_hostile);
        lead_gen_facts.events[0].from = core_str_from_cstr("22:00");
        lead_gen_facts.events[0].until = core_str_from_cstr("05:00");
        lead_gen_facts.events[0].is_running = true;
        CHECK_EQ_U64(test, lead_write(&lead_gen_facts, &lead_gen_one), LEAD_DONE);
        lead_gen_check_words(test, &lead_gen_one);
        if (expects[kind] != NULL) CHECK_EQ_STR(test, lead_gen_one.name, expects[kind]);
        else CHECK_EQ_U64(test, strlen(lead_gen_one.name), 195);
    }
}

CTEST_SUITE(
    "lead_gen",
    {"twenty_thousand_generated", lead_gen_t_twenty_thousand},
    {"hostile_runs", lead_gen_t_hostile_runs})
