#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_reads.h"
#include "apps/club/clubd/tests/posts_kit.h"
#include "apps/club/clubd/tests/till_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { OFF_ADDRESSES = 13, OFF_ARTICLE = 9, OFF_BAR = 10, OFF_SETTINGS = 4, OFF_TURNS = 10, OFF_ON = 3, OFF_PEOPLE = 5, OFF_WIDTHS = 2,
       OFF_ADDRESS_BYTES = 96, OFF_LINES_BYTES = 1536, OFF_MINUTE_MS = 61000 };

static const char OFF_BLOCKS[] = "PAGE_BLOCKS=on\nPAGE_NOTE=Practice run\n"
                                 "PAGE_LINKS=keys=https://keys.example.org;staff:everyone=https://staff.example.org\n";
static const char *const off_settings[OFF_SETTINGS] = {"", "PAGE_PRESS= \n", "PAGE_PRESS=bar, nothing\n", "PAGE_PRESS=knowhow\n"};
static const char *const off_people[OFF_PEOPLE] = {"page01", "page02", "page04", "page05", "page06"};
static const char *const off_widths[OFF_WIDTHS] = {"412", "1200"};
static const char *const off_fixed[OFF_ADDRESSES] = {"/", "/nights", "/night/2027-01-16", "/shifts", "/menu", "/bar", "/bar/group/10",
                                                     "/bar/101", "/knowhow", NULL, "/posts", NULL, NULL};
static uint8_t off_kept[OFF_SETTINGS][OFF_ADDRESSES][SHA256_BYTES];
static uint8_t off_parts[OFF_PEOPLE * OFF_WIDTHS][SHA256_BYTES];
static uint32_t off_opened[OFF_ADDRESSES];
static uint32_t off_article;

static void off_address(size_t place, char address[OFF_ADDRESS_BYTES]) {
    const char *post = posts_kit_numbers[place == OFF_ADDRESSES - 1 ? POSTS_KIT_PLANNED : POSTS_KIT_WAITING];
    if (off_fixed[place] != NULL) (void)snprintf(address, OFF_ADDRESS_BYTES, "%s", off_fixed[place]);
    if (off_fixed[place] == NULL) (void)snprintf(address, OFF_ADDRESS_BYTES, "/posts/%s", post);
    if (place == OFF_ARTICLE) (void)snprintf(address, OFF_ADDRESS_BYTES, "/knowhow/%u", off_article);
}

static bool off_ask(const char *address, const char *width, const char *person) {
    char target[OFF_ADDRESS_BYTES * 2];
    (void)snprintf(target, sizeof target, "/look?at=%s&wide=%s&line=38", address, width);
    clubd_kit_sim.client_count = 0;
    const uint32_t client = page_kit_ask(target, person);
    if (client == 0 || !page_kit_wait()) return false;
    for (uint32_t turn = 0; turn < OFF_TURNS && page_kit_status(client) == 0; turn++) {
        if (!page_kit_wait()) return false;
    }
    if (page_kit_status(client) != 200) return false;
    return hostsim_client_end(&clubd_kit_sim, client, hostsim_now(&clubd_kit_sim)) && page_kit_wait();
}

static void off_without_mark(void) {
    char *mark = strstr(page_kit_reply, ",\"me\":\"");
    const char *end = mark == NULL ? NULL : strchr(mark + strlen(",\"me\":\""), '"');
    if (end != NULL) memmove(mark, end + 1, strlen(end + 1) + 1);
}

static bool off_one(const char *address, size_t part) {
    if (!off_ask(address, off_widths[part % OFF_WIDTHS], off_people[part / OFF_WIDTHS])) return false;
    off_without_mark();
    return sha256_of(page_kit_reply, strlen(page_kit_reply), off_parts[part]);
}

static bool off_keep(size_t setting, size_t place) {
    char address[OFF_ADDRESS_BYTES];
    off_address(place, address);
    off_opened[place] = 0;
    for (size_t part = 0; part < OFF_PEOPLE * OFF_WIDTHS; part++) {
        if (!off_one(address, part)) return false;
        off_opened[place] += page_kit_says("There is no such page for you.") || page_kit_says("\"error\"") ? 0U : 1U;
    }
    return sha256_of(off_parts, sizeof off_parts, off_kept[setting][place]);
}

static bool off_shelf(void) {
    char words[OFF_ADDRESS_BYTES];
    if (!keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Closing the bar\",\"body\":\"Wipe the counter.\"")) return false;
    const knowhow_book *book = clubd_page_state(&clubd_kit_sim.memory.pages.ports, "knowhow.book", sizeof(knowhow_book));
    if (book == NULL || book->count != 1) return false;
    off_article = book->articles[0].article;
    (void)snprintf(words, sizeof words, "\"action\":\"require\",\"everyone\":true,\"article\":%u", off_article);
    return keys_kit_call("caller01", "knowhow", words);
}

static bool off_bar(size_t setting) {
    static char lines[OFF_LINES_BYTES];
    (void)snprintf(lines, sizeof lines, "%s%s", off_settings[setting], OFF_BLOCKS);
    return till_kit_club(lines) && off_shelf();
}

static bool off_look(size_t setting) {
    static char lines[OFF_LINES_BYTES];
    if (!off_bar(setting)) return false;
    for (size_t place = 0; place < OFF_BAR; place++) {
        if (place == OFF_BAR / 2 && hostsim_run_for(&clubd_kit_sim, OFF_MINUTE_MS) != HOSTSIM_RUNNING) return false;
        if (!off_keep(setting, place)) return false;
    }
    (void)snprintf(lines, sizeof lines, "%s%s%s", off_settings[setting], OFF_BLOCKS, keys_kit_lines);
    if (!posts_kit_club(lines)) return false;
    for (size_t place = OFF_BAR; place < OFF_ADDRESSES; place++) {
        if (!off_keep(setting, place)) return false;
    }
    return true;
}

static void t_without_the_switch_every_page_keeps_its_bytes(ctest_t *test) {
    CHECK(test, off_look(0));
    for (size_t place = 0; place < OFF_ADDRESSES; place++) CHECK(test, off_opened[place] > 0);
    for (size_t setting = 1; setting < OFF_ON; setting++) {
        CHECK(test, off_look(setting));
        CHECK_EQ_MEM(test, off_kept[setting], sizeof off_kept[setting], off_kept[0], sizeof off_kept[0]);
    }
}

static void t_with_the_switch_only_the_know_how_changes(ctest_t *test) {
    CHECK(test, off_look(0) && off_look(OFF_ON));
    for (size_t place = 0; place < OFF_ADDRESSES; place++) {
        const bool same = memcmp(off_kept[OFF_ON][place], off_kept[0][place], SHA256_BYTES) == 0;
        CHECK_EQ_U64(test, same, place != OFF_ARTICLE && place != OFF_ARTICLE - 1);
    }
}

static void t_must_read_says_how_a_person_says_so(ctest_t *test) {
    CHECK(test, off_bar(0) && off_ask("/knowhow", "412", "page01"));
    CHECK(test, page_kit_says("until you have said that you read it.") && !page_kit_says("until you press"));
    CHECK(test, off_bar(OFF_ON) && off_ask("/knowhow", "412", "page01"));
    CHECK(test, page_kit_says("until you press \\\"I have read this\\\".") && !page_kit_says("until you tell Claude"));
}

CTEST_SUITE("clubd_page_press_off",
            {"without_the_switch_every_page_keeps_its_bytes", t_without_the_switch_every_page_keeps_its_bytes},
            {"must_read_says_how_a_person_says_so", t_must_read_says_how_a_person_says_so},
            {"with_the_switch_only_the_know_how_changes", t_with_the_switch_only_the_know_how_changes})
