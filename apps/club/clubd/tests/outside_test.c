#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/plan/clubd_page_need.h"
#include "apps/club/clubd/page_outside.h"
#include "apps/club/clubd/tests/kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/parse.h"

enum { OUTSIDE_TEXT_BYTES = 2048, OUTSIDE_LINES = 8, OUTSIDE_NAMES = 10 };

typedef struct outside_seen {
    size_t link_count;
    size_t shortest;
} outside_seen;

static const char OUTSIDE_THREE[] = "PAGE_PORT=18101\nPAGE_ORIGIN=https://club.example.org\n"
                                    "PAGE_AUDIENCE=4af4f55d12dbe7fc2bf819ebf6f420147b1998dcd6d2da85103528d8da44a29c\n";
static const char *const OUTSIDE_KEYS[OUTSIDE_LINES] = {"serving", "off", "link_names", "links_parted_by", "link_bytes", "link_needs", "blocks", "policy"};
static const unsigned char OUTSIDE_SHELL[] = "<!doctype html><script src=/app/000000000000/stand.js></script>";
static const unsigned char OUTSIDE_SCRIPT[] = "'use strict';";
static const pageserve_file OUTSIDE_FILES[] = {{"stand.js", "text/javascript", OUTSIDE_SCRIPT, sizeof OUTSIDE_SCRIPT - 1u}};

static outside_seen outside_book;
static root_config outside_root;
static char outside_text[OUTSIDE_TEXT_BYTES];
static char outside_expected[OUTSIDE_TEXT_BYTES];

static pageserve_person outside_person(void *context, core_str_t email) {
    (void)context;
    (void)email;
    return (pageserve_person){.standing = PAGESERVE_NOBODY};
}

static bool outside_begin(void *context, const pageserve_ask *ask) {
    (void)context;
    (void)ask;
    return false;
}

static pageserve_step outside_step(void *context, core_buf_t *lines) {
    (void)context;
    (void)lines;
    return PAGESERVE_FAILED;
}

static void outside_drop(void *context) {
    (void)context;
}

static core_str_t outside_name(void *context) {
    (void)context;
    return core_str_from_cstr("stand");
}

static bool outside_owned(void *context) {
    return context != NULL;
}

static void outside_told(void *context, const root_page_facts *facts) {
    outside_seen *seen = context;
    seen->link_count = facts->link_count;
    seen->shortest = SIZE_MAX;
    for (size_t index = 0; index < facts->link_count; index++) {
        if (facts->links[index].address.len < seen->shortest) seen->shortest = facts->links[index].address.len;
    }
}

static const pageserve_asks_ops outside_asks_ops = {
    .person = outside_person, .begin = outside_begin, .step = outside_step, .drop = outside_drop, .page_name = outside_name};

static const root_club_page outside_page = {
    .asks = {.context = &outside_book, .ops = &outside_asks_ops},
    .told = outside_told,
    .owned = outside_owned,
    .need_of = clubd_page_need_of,
    .switched = &outside_page,
    .shell = {OUTSIDE_SHELL, sizeof OUTSIDE_SHELL - 1u},
    .files = OUTSIDE_FILES,
    .file_count = 1,
    .files_mark = "000000000000",
    .base_offset_s = 7200};

static core_str_t outside_word(const char *name) {
    core_str_t rest = {(const char *)clubd_page_outside, clubd_page_outside_len};
    core_str_t line;
    core_str_t key;
    core_str_t value = {NULL, 0};
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (core_str_split_once(line, core_str_from_cstr("="), &key, &value) && core_str_eq(key, core_str_from_cstr(name))) return value;
    }
    return (core_str_t){NULL, 0};
}

static bool outside_started(const char *lines, core_str_t links) {
    static hostsim_config given;
    core_buf_t text;
    given = (hostsim_config){.root = &outside_root, .credentials = outside_text};
    outside_root = clubd_root_config;
    outside_root.club_page = &outside_page;
    memset(&outside_book, 0, sizeof outside_book);
    memset(outside_text, 0, sizeof outside_text);
    if (!core_buf_init(&text, outside_text, sizeof outside_text - 1u)) return false;
    core_buf_put_str(&text, core_str_from_cstr("ACCESS_ISSUER="));
    core_buf_put_str(&text, hostsim_setting("issuer"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_AUDIENCE="));
    core_buf_put_str(&text, hostsim_setting("audience"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_MODE=enforce\n"));
    core_buf_put_str(&text, core_str_from_cstr(lines));
    core_buf_put_str(&text, links);
    if (core_buf_overflow(&text) || !club_disk_ready(&given) || !hostsim_init(&clubd_kit_sim, &given)) return false;
    return hostsim_serve_keys(&clubd_kit_sim) == 1 && hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING;
}

static const char *outside_joined(const char *before, core_str_t word, const char *after) {
    core_buf_t text;
    memset(outside_expected, 0, sizeof outside_expected);
    if (!core_buf_init(&text, outside_expected, sizeof outside_expected - 1u)) return "";
    core_buf_put_str(&text, core_str_from_cstr(before));
    core_buf_put_str(&text, word);
    core_buf_put_str(&text, core_str_from_cstr(after));
    return outside_expected;
}

static uint32_t outside_said_whole(const char *whole, bool error) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < hostsim_line_count(&clubd_kit_sim); index++) {
        const hostsim_line *line = hostsim_line_at(&clubd_kit_sim, index);
        if (line->error == error && strcmp(line->text, whole) == 0) found++;
    }
    return found;
}

static core_str_t outside_links(size_t address_bytes) {
    static char room[OUTSIDE_TEXT_BYTES];
    core_buf_t text;
    core_str_t names = outside_word("link_names");
    core_str_t name;
    core_str_t rest;
    bool more = names.len > 0;
    memset(room, 0, sizeof room);
    if (!core_buf_init(&text, room, sizeof room - 1u)) return names;
    core_buf_put_str(&text, core_str_from_cstr("PAGE_LINKS="));
    while (more) {
        more = core_str_split_once(names, core_str_from_cstr(" "), &name, &rest);
        if (!more) name = names;
        core_buf_put_str(&text, name);
        core_buf_put_str(&text, core_str_from_cstr("=https://d.example/"));
        for (size_t sign = 18; sign < address_bytes; sign++) core_buf_put_str(&text, core_str_from_cstr("a"));
        if (more) core_buf_put_str(&text, outside_word("links_parted_by"));
        names = rest;
    }
    core_buf_put_str(&text, core_str_from_cstr("\n"));
    return core_buf_str(&text);
}

static void t_the_file_has_eight_lines_in_their_order(ctest_t *test) {
    core_str_t rest = {(const char *)clubd_page_outside, clubd_page_outside_len};
    core_str_t line;
    uint32_t count = 0;
    while (count < OUTSIDE_NAMES && core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        core_str_t key = {NULL, 0};
        core_str_t value = {NULL, 0};
        CHECK(test, core_str_split_once(line, core_str_from_cstr("="), &key, &value) && value.len > 0);
        CHECK(test, count < OUTSIDE_LINES && core_str_eq(key, core_str_from_cstr(OUTSIDE_KEYS[count % OUTSIDE_LINES])));
        count++;
    }
    CHECK_EQ_U64(test, count, OUTSIDE_LINES);
    CHECK_EQ_U64(test, rest.len, 0);
}

static void t_good_lines_say_the_words_of_the_file(ctest_t *test) {
    CHECK(test, outside_started(OUTSIDE_THREE, (core_str_t){NULL, 0}));
    CHECK_EQ_U64(test, outside_said_whole(outside_joined("", outside_word("serving"), "18101/"), false), 1);
    CHECK_EQ_U64(test, kit_said("page server"), 0);
    CHECK(test, clubd_kit_stopped());
}

static void t_bad_lines_say_the_words_of_the_file(ctest_t *test) {
    CHECK(test, outside_started("PAGE_PORT=80\nPAGE_ORIGIN=https://club.example.org\nPAGE_AUDIENCE=00\n", (core_str_t){NULL, 0}));
    CHECK_EQ_U64(test, outside_said_whole(outside_joined("clubd: ", outside_word("off"),
                                                         "PAGE_PORT is used by another part of this server or is no port"), true), 1);
    CHECK_EQ_U64(test, kit_said("serving pages"), 0);
    CHECK(test, clubd_kit_stopped());
}

static void t_every_link_name_of_the_file_is_taken(ctest_t *test) {
    uint64_t most = 0;
    CHECK(test, core_parse_u64(outside_word("link_bytes"), &most));
    CHECK(test, outside_started(OUTSIDE_THREE, outside_links(most)));
    CHECK_EQ_U64(test, outside_book.link_count, 4);
    CHECK_EQ_U64(test, outside_book.shortest, most);
    CHECK_EQ_U64(test, kit_said("is left out"), 0);
    CHECK(test, clubd_kit_stopped());
    CHECK(test, outside_started(OUTSIDE_THREE, outside_links(most + 1u)));
    CHECK_EQ_U64(test, outside_book.link_count, 0);
    CHECK_EQ_U64(test, kit_said("clubd: PAGE_LINKS: the link shift_sheet is left out"), 1);
    CHECK_EQ_U64(test, kit_said("is left out"), 4);
    CHECK(test, clubd_kit_stopped());
}

static void t_the_needs_and_the_switch_of_the_file_are_taken(ctest_t *test) {
    CHECK(test, core_str_eq(outside_word("link_needs"), core_str_from_cstr("everyone owner")));
    CHECK(test, core_str_eq(outside_word("blocks"), core_str_from_cstr("on off")));
    CHECK(test, outside_started(OUTSIDE_THREE, core_str_from_cstr("PAGE_BLOCKS=on\nPAGE_LINKS=site:everyone=https://a.example/;"
                                                                  "keys:owner=https://b.example/\n")));
    CHECK_EQ_U64(test, outside_book.link_count, 2);
    CHECK_EQ_U64(test, kit_said("is left out") + kit_said("no page server"), 0);
    CHECK(test, clubd_kit_stopped());
    CHECK(test, outside_started(OUTSIDE_THREE, core_str_from_cstr("PAGE_BLOCKS=off\n")));
    CHECK_EQ_U64(test, kit_said("is left out"), 0);
    CHECK(test, clubd_kit_stopped());
}

static void t_the_policy_of_the_file_is_the_one_sent(ctest_t *test) {
    CHECK(test, core_str_eq(outside_word("policy"), pageserve_policy()));
}

CTEST_SUITE("clubd_outside",
            {"the_file_has_eight_lines_in_their_order", t_the_file_has_eight_lines_in_their_order},
            {"good_lines_say_the_words_of_the_file", t_good_lines_say_the_words_of_the_file},
            {"bad_lines_say_the_words_of_the_file", t_bad_lines_say_the_words_of_the_file},
            {"every_link_name_of_the_file_is_taken", t_every_link_name_of_the_file_is_taken},
            {"the_needs_and_the_switch_of_the_file_are_taken", t_the_needs_and_the_switch_of_the_file_are_taken},
            {"the_policy_of_the_file_is_the_one_sent", t_the_policy_of_the_file_is_the_one_sent})
