#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/club_pages.h"
#include "apps/club/clubd/tests/page_frames_same_kit.h"
#include "apps/club/clubd/tests/posts_kit.h"
#include "ctest/ctest.h"
#include "lib/base/core/hash.h"

enum { SAME_WIDTHS = 2, SAME_TOKENS = 2, SAME_POOL_BYTES = 12582912, SAME_TARGET_BYTES = 256, SAME_KIND_BYTES = 64, SAME_BEFORE = 40, SAME_SHOWN = 120 };

typedef struct same_look {
    const char *kind;
    const char *addresses[SAME_KIT_SETS];
    uint32_t articles[SAME_KIT_SETS];
    uint32_t posts[SAME_KIT_SETS];
} same_look;

typedef struct same_right {
    const char *why;
    const char *address;
    const char *other;
    uint32_t width;
    uint32_t other_width;
    bool other_is_bare;
    uint8_t reserved[7];
} same_right;

static const same_look same_looks[] = {
    {.kind = "/", .addresses = {"/", "/"}},
    {.kind = "/nights", .addresses = {"/nights", "/nights"}},
    {.kind = "/night/*", .addresses = {"/night/2027-01-12", "/night/2027-03-13"}},
    {.kind = "/night/*", .addresses = {"/night/2027-01-15", "/night/2027-03-16"}},
    {.kind = "/night/*", .addresses = {"/night/2027-01-16", "/night/2027-03-18"}},
    {.kind = "/night/*", .addresses = {"/night/2027-01-23", "/night/2027-03-27"}},
    {.kind = "/night/*", .addresses = {"/night/2027-02-05", "/night/2027-04-09"}},
    {.kind = "/night/*", .addresses = {"/night/2027-01-09", "/night/2027-03-11"}},
    {.kind = "/money", .addresses = {"/money", "/money"}},
    {.kind = "/money/*", .addresses = {"/money/2027-01", "/money/2027-03"}},
    {.kind = "/money/*", .addresses = {"/money/2026-12", "/money/2027-02"}},
    {.kind = "/bar", .addresses = {"/bar", "/bar"}},
    {.kind = "/bar/group/*", .addresses = {"/bar/group/10", "/bar/group/37"}},
    {.kind = "/bar/group/*", .addresses = {"/bar/group/20", "/bar/group/48"}},
    {.kind = "/bar/*", .addresses = {"/bar/101", "/bar/208"}},
    {.kind = "/bar/*", .addresses = {"/bar/104", "/bar/209"}},
    {.kind = "/bar/*", .addresses = {"/bar/501", "/bar/612"}},
    {.kind = "/menu", .addresses = {"/menu", "/menu"}},
    {.kind = "/knowhow", .addresses = {"/knowhow", "/knowhow"}},
    {.kind = "/knowhow/*", .articles = {1, 2}},
    {.kind = "/knowhow/*", .articles = {2, 1}},
    {.kind = "/shifts", .addresses = {"/shifts", "/shifts"}},
    {.kind = "/posts", .addresses = {"/posts", "/posts"}},
    {.kind = "/posts/*", .posts = {POSTS_KIT_WAITING + 1, POSTS_KIT_PLANNED + 1}},
    {.kind = "/posts/*", .posts = {POSTS_KIT_PLANNED + 1, POSTS_KIT_NOT_SENT + 1}},
    {.kind = "/posts/*", .posts = {POSTS_KIT_NOT_SENT + 1, POSTS_KIT_REFUSED + 1}},
    {.kind = "/posts/*", .posts = {POSTS_KIT_REFUSED + 1, POSTS_KIT_WAITING + 1}},
    {.kind = "/system", .addresses = {"/system", "/system"}}};

static const same_right same_rights[] = {
    {.why = "a wide screen has other columns", .address = "/", .other = "/", .other_width = 1},
    {.why = "before the first night there is no way back", .address = "/night/2027-01-16", .other = "/night/2027-01-09"},
    {.why = "after the last night there is no way on", .address = "/night/2027-01-16", .other = "/night/2027-02-05"},
    {.why = "on a wide screen an empty card gives its place away: no change waits", .address = "/bar", .other = "/bar",
     .width = 1, .other_width = 1, .other_is_bare = true},
    {.why = "on a wide screen an empty card gives its place away: there is no post", .address = "/posts", .other = "/posts",
     .width = 1, .other_width = 1, .other_is_bare = true}};

enum { SAME_LOOKS = sizeof same_looks / sizeof same_looks[0] };
enum { SAME_RIGHTS = sizeof same_rights / sizeof same_rights[0], SAME_PAGES = SAME_LOOKS * SAME_WIDTHS * SAME_TOKENS };

static const char *const same_widths[SAME_WIDTHS] = {"412&line=38", "1200&line=80"};
static const char *const same_tokens[SAME_TOKENS] = {"page01", "page02"};
static char same_pool[SAME_POOL_BYTES];
static size_t same_places[SAME_PAGES];
static uint32_t same_values[SAME_PAGES];
static size_t same_used;
static const char *same_parts = "\0";

static const char *same_address(const same_look *look, uint32_t set) {
    static char address[SAME_TARGET_BYTES];
    if (look->addresses[set] != NULL) return look->addresses[set];
    if (look->articles[set] > 0) (void)snprintf(address, sizeof address, "/knowhow/%u", page_frames_same_articles[look->articles[set] - 1]);
    else (void)snprintf(address, sizeof address, "/posts/%s", posts_kit_numbers[look->posts[set] - 1]);
    return address;
}

static bool same_get(const char *address, uint32_t width, uint32_t token) {
    static char target[SAME_TARGET_BYTES];
    static const char model[] = ",\"dataModel\":";
    (void)snprintf(target, sizeof target, "/look?at=%s&wide=%s", address, same_widths[width]);
    clubd_kit_sim.client_count = 0;
    same_parts = "\0";
    if (page_kit_get(target, same_tokens[token]) != 200) return false;
    char *line = strchr(page_kit_reply, '\n');
    char *values = line == NULL ? NULL : strstr(line, model);
    if (values == NULL) return false;
    *values = '\0';
    same_parts = line;
    return true;
}

static uint32_t same_mark_of_values(void) {
    const char *values = same_parts + strlen(same_parts) + 1;
    return core_fnv1a32((const unsigned char *)values, strlen(values));
}

static const char *same_page(uint32_t page, uint32_t set) {
    const char *address = same_address(&same_looks[page / (SAME_WIDTHS * SAME_TOKENS)], set);
    return same_get(address, page / SAME_TOKENS % SAME_WIDTHS, page % SAME_TOKENS) ? "" : address;
}

static bool same_keep(size_t *place) {
    size_t bytes = strlen(same_parts) + 1;
    if (same_used + bytes > sizeof same_pool) return false;
    memcpy(same_pool + same_used, same_parts, bytes);
    *place = same_used;
    same_used += bytes;
    return true;
}

static void same_or_told(ctest_t *test, const char *before) {
    static char told[SAME_KIT_SETS][SAME_SHOWN];
    size_t place = 0;
    while (before[place] != '\0' && before[place] == same_parts[place]) place++;
    if (before[place] == same_parts[place]) return;
    size_t from = place < SAME_BEFORE ? 0 : place - SAME_BEFORE;
    (void)snprintf(told[0], SAME_SHOWN, "%s", before + from);
    (void)snprintf(told[1], SAME_SHOWN, "%s", same_parts + from);
    CHECK_EQ_STR(test, told[0], told[1]);
}

static void t_two_clubs_that_share_nothing_have_the_same_frames(ctest_t *test) {
    same_used = 0;
    CHECK(test, page_frames_same_club(0));
    for (uint32_t page = 0; page < SAME_PAGES; page++) {
        CHECK_EQ_STR(test, same_page(page, 0), "");
        CHECK(test, same_keep(&same_places[page]));
        same_values[page] = same_mark_of_values();
    }
    CHECK(test, page_frames_same_club(1));
    for (uint32_t page = 0; page < SAME_PAGES; page++) {
        CHECK_EQ_STR(test, same_page(page, 1), "");
        same_or_told(test, same_pool + same_places[page]);
        CHECK_EQ_STR(test, same_mark_of_values() != same_values[page] ? "" : same_looks[page / (SAME_WIDTHS * SAME_TOKENS)].kind, "");
    }
}

static void same_others_kept(ctest_t *test, size_t *others, bool is_bare) {
    for (uint32_t index = 0; index < SAME_RIGHTS; index++) {
        const same_right *right = &same_rights[index];
        if (right->other_is_bare != is_bare) continue;
        CHECK(test, same_get(right->other, right->other_width, 0) && same_keep(&others[index]));
    }
}

static void t_what_differs_by_right_is_named(ctest_t *test) {
    static size_t others[SAME_RIGHTS];
    same_used = 0;
    CHECK(test, page_kit_start("PAGE_BLOCKS=on\n"));
    same_others_kept(test, others, true);
    CHECK(test, page_frames_same_club(0));
    same_others_kept(test, others, false);
    for (uint32_t index = 0; index < SAME_RIGHTS; index++) {
        const same_right *right = &same_rights[index];
        CHECK(test, same_get(right->address, right->width, 0));
        CHECK_EQ_STR(test, strcmp(same_parts, same_pool + others[index]) != 0 ? "" : right->why, "");
    }
}

static bool same_looks_at(core_str_t kind) {
    for (uint32_t index = 0; index < SAME_LOOKS; index++) {
        if (core_str_eq(core_str_from_cstr(same_looks[index].kind), kind)) return true;
    }
    return false;
}

static void t_every_kind_that_the_phone_stores_is_compared(ctest_t *test) {
    static char missing[SAME_KIND_BYTES];
    const core_str_t script = {.ptr = (const char *)clubd_club_pages, .len = clubd_club_pages_len};
    core_str_t before = {0};
    core_str_t rest = {0};
    core_str_t kind = {0};
    uint32_t kinds = 0;
    CHECK(test, core_str_split_once(script, core_str_from_cstr("const KINDS = [\""), &before, &rest));
    CHECK(test, core_str_split_once(rest, core_str_from_cstr("\"];"), &before, &rest));
    for (bool more = true; more; kinds++) {
        more = core_str_split_once(before, core_str_from_cstr("\", \""), &kind, &rest);
        if (!more) kind = before;
        (void)snprintf(missing, sizeof missing, "%.*s", (int)kind.len, kind.ptr);
        CHECK_EQ_STR(test, same_looks_at(kind) ? "" : missing, "");
        before = rest;
    }
    CHECK(test, kinds > 1);
}

CTEST_SUITE("page_frames_same", {"two_clubs_that_share_nothing_have_the_same_frames", t_two_clubs_that_share_nothing_have_the_same_frames},
            {"what_differs_by_right_is_named", t_what_differs_by_right_is_named},
            {"every_kind_that_the_phone_stores_is_compared", t_every_kind_that_the_phone_stores_is_compared})
