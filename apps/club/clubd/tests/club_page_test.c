#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/club_page.h"
#include "apps/club/clubd/club_script.h"
#include "apps/club/clubd/club_style.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"

enum { CLUB_VERSION_SIGNS = 12, CLUB_PRELOADS = 3 };

static core_str_t club_html(void) {
    return (core_str_t){.ptr = (const char *)clubd_club_page, .len = clubd_club_page_len};
}

static core_str_t club_js(void) {
    return (core_str_t){.ptr = (const char *)clubd_club_script, .len = clubd_club_script_len};
}

static core_str_t club_css(void) {
    return (core_str_t){.ptr = (const char *)clubd_club_style, .len = clubd_club_style_len};
}

static size_t club_next(core_str_t text, const char *words, size_t from) {
    size_t len = strlen(words);
    for (size_t place = from; place + len <= text.len; place++) {
        if (memcmp(text.ptr + place, words, len) == 0) return place;
    }
    return text.len;
}

static uint32_t club_count(core_str_t text, const char *words) {
    uint32_t found = 0;
    for (size_t place = club_next(text, words, 0); place < text.len; place = club_next(text, words, place + 1)) found++;
    return found;
}

static void t_the_files_of_the_club_page_stay_small(ctest_t *test) {
    CHECK(test, clubd_club_page_len > 0 && clubd_club_page_len <= 4096);
    CHECK(test, clubd_club_script_len > 0 && clubd_club_script_len <= 24576);
    CHECK(test, clubd_club_style_len > 0 && clubd_club_style_len <= 8192);
}

static const char *const club_never[] = {"http:", "https:", "\"//", "url(", "@import", "<style", "style=", "onclick", "onload", "innerHTML",
                                         "outerHTML", "insertAdjacentHTML", "document.write", "eval(", "new Function", "localStorage",
                                         "sessionStorage", "indexedDB", "document.cookie", "serviceWorker", "caches", "clipboard", "console."};

static void t_the_club_page_names_no_other_address_and_keeps_nothing(ctest_t *test) {
    for (size_t index = 0; index < sizeof club_never / sizeof club_never[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_html(), club_never[index]), 0);
        CHECK_EQ_U64(test, club_count(club_js(), club_never[index]), 0);
        CHECK_EQ_U64(test, club_count(club_css(), club_never[index]), 0);
    }
}

static void t_the_club_page_loads_only_its_own_script_and_style(ctest_t *test) {
    CHECK_EQ_U64(test, club_count(club_html(), "<script"), 1);
    CHECK_EQ_U64(test, club_count(club_html(), "<script type=\"module\" src=\"/app/000000000000/club.js\"></script>"), 1);
    CHECK_EQ_U64(test, club_count(club_html(), "<link rel=\"stylesheet\" href=\"/app/000000000000/club.css\">"), 1);
    CHECK_EQ_U64(test, club_count(club_html(), "src=\""), 1);
    CHECK_EQ_U64(test, club_count(club_html(), "href=\""), 1 + CLUB_PRELOADS);
    CHECK_EQ_U64(test, club_count(club_html(), "000000000000"), 2);
}

static bool club_version_same(core_str_t first, core_str_t text, size_t place) {
    return place + first.len < text.len && memcmp(first.ptr, text.ptr + place, first.len) == 0 && text.ptr[place + first.len] == '/';
}

static void t_the_version_of_the_renderer_stands_in_one_file(ctest_t *test) {
    core_str_t page = club_html();
    size_t first = club_next(page, "<meta name=\"jui\" content=\"/ui/", 0);
    uint32_t named = 0;
    CHECK(test, first < page.len);
    core_str_t version = {.ptr = page.ptr + club_next(page, "/ui/", first) + 4, .len = CLUB_VERSION_SIGNS};
    for (size_t place = club_next(page, "/ui/", 0); place < page.len; place = club_next(page, "/ui/", place + 1)) {
        CHECK(test, club_version_same(version, page, place + 4));
        named++;
    }
    CHECK_EQ_U64(test, named, 1 + CLUB_PRELOADS);
    CHECK_EQ_U64(test, club_count(page, "rel=\"modulepreload\" href=\"/ui/"), CLUB_PRELOADS);
    CHECK_EQ_U64(test, club_count(club_js(), "/ui/") + club_count(club_css(), "/ui/"), 0);
}

typedef struct club_part {
    const char *asked;
    const char *marked;
} club_part;

static const club_part club_parts[] = {{"byId(\"stage\")", " id=\"stage\""},
                                       {"byId(\"screen\")", " id=\"screen\""},
                                       {"byId(\"notice\")", " id=\"notice\""},
                                       {"byId(\"notice-text\")", " id=\"notice-text\""},
                                       {"byId(\"notice-link\")", " id=\"notice-link\""}};

static void t_every_part_the_script_looks_for_is_on_the_page(ctest_t *test) {
    uint32_t asked = 0;
    for (size_t index = 0; index < sizeof club_parts / sizeof club_parts[0]; index++) {
        asked += club_count(club_js(), club_parts[index].asked);
        CHECK_EQ_U64(test, club_count(club_html(), club_parts[index].marked), 1);
    }
    CHECK_EQ_U64(test, club_count(club_js(), "byId("), asked);
    CHECK_EQ_U64(test, club_count(club_js(), "getElementById("), 1);
}

static const char *const club_words[] = {"\"Loading\"",
                                         "\"Still loading. Keep this page open.\"",
                                         "\"Your sign-in is over.\"",
                                         "\"Sign in again\"",
                                         "\"Connecting again.\"",
                                         "\"No connection.\"",
                                         "` You see how it was at ${clock}.`",
                                         "\"The picture was lost. Tap the page to bring it back, or load it again.\"",
                                         "\"Some of this page could not be shown. Load it again. If it stays like this, ask Claude.\""};

static void t_the_script_has_words_for_every_trouble(ctest_t *test) {
    for (size_t index = 0; index < sizeof club_words / sizeof club_words[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_js(), club_words[index]), 1);
    }
    CHECK_EQ_U64(test, club_count(club_html(), ">Loading</p>"), 1);
}

static const char *const club_asks[] = {"`/look?at=${goal.at}${holding()}&wide=${wide}&line=${line}&ground=",
                                        "[page.surface, page.stamp, ...page.weight].join(\".\")",
                                        "\"X-Requested-With\": \"XMLHttpRequest\"",
                                        "redirect: \"manual\"",
                                        "cache: \"no-store\"",
                                        "{ signs: 1, unsent: 2, left: 3, other: 4, refused: 5, lost: 6, broken: 7, package: 8 }",
                                        "document.querySelector(\"meta[name=\\\"jui\\\"]\").content"};

static void t_the_script_asks_as_the_server_reads(ctest_t *test) {
    for (size_t index = 0; index < sizeof club_asks / sizeof club_asks[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_js(), club_asks[index]), 1);
    }
    CHECK_EQ_U64(test, club_count(club_js(), "fetch("), 1);
}

static const char *const club_buttons[] = {"if (action?.name === \"_again\") look();",
                                           "if (action?.name === \"_signin\") reload();",
                                           "if (action?.name === \"_next\" || action?.name === \"_first\") listed(action);",
                                           "(action.name === \"_next\" ? `?after=${list ?? source}.${after}` : \"\");",
                                           "if (action?.name.startsWith(\"_go\")) go(action.name.slice(4) || action.context.to);",
                                           "if (action?.name.startsWith(\"_back\")) goBack(action.name.slice(6));"};

static void t_every_button_of_the_server_does_something(ctest_t *test) {
    for (size_t index = 0; index < sizeof club_buttons / sizeof club_buttons[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_js(), club_buttons[index]), 1);
    }
}

static const char *const club_steps[] = {"  settled();\n  const mine = asking = new AbortController();\n",
                                         "  const answer = await request(address(), mine);\n  if (mine !== asking) return;\n  settled();\n",
                                         "function settled() {\n  asking?.abort();\n  asking = null;\n  clearTimeout(retry);\n"};

static void t_a_press_during_a_look_ends_it_and_a_late_answer_is_dropped(ctest_t *test) {
    for (size_t index = 0; index < sizeof club_steps / sizeof club_steps[0]; index++) {
        CHECK_EQ_U64(test, club_count(club_js(), club_steps[index]), 1);
    }
}

static void t_the_renderer_gets_no_address_it_could_send_its_recording_to(ctest_t *test) {
    CHECK_EQ_U64(test, club_count(club_js(), "replay:") + club_count(club_js(), "actions:") + club_count(club_js(), "stream:"), 0);
    CHECK_EQ_U64(test, club_count(club_js(), "startJui("), 1);
    CHECK_EQ_U64(test, club_count(club_js(), "page: false"), 1);
}

static void t_the_script_asks_about_emoji(ctest_t *test) {
    core_str_t script = club_js();
    size_t start = club_next(script, "function colours()", 0);
    size_t end = club_next(script, "\nfunction ", start);
    core_str_t body = {.ptr = script.ptr + start, .len = end > start ? end - start : 0};
    CHECK_EQ_U64(test, club_count(script, "&emoji=1"), 1);
    CHECK(test, club_next(script, "&ground=", 0) < club_next(script, "&emoji=1", 0));
    CHECK(test, club_next(script, "&emoji=1", 0) < club_next(script, "&trouble=", 0));
    CHECK_EQ_U64(test, club_count(script, "const emoji = colours();"), 1);
    CHECK(test, start < script.len && start < end);
    CHECK_EQ_U64(test, club_count(body, "\"A\""), 1);
    CHECK_EQ_U64(test, club_count(body, "\"\\u{1F600}\""), 1);
    CHECK_EQ_U64(test, club_count(script, "navigator.userAgent"), 0);
    CHECK_EQ_U64(test, club_count(script, "document.fonts"), 0);
    CHECK_EQ_U64(test, club_count(script, "queryLocalFonts"), 0);
}

CTEST_SUITE("clubd_club_page", {"the_files_of_the_club_page_stay_small", t_the_files_of_the_club_page_stay_small},
            {"the_club_page_names_no_other_address_and_keeps_nothing", t_the_club_page_names_no_other_address_and_keeps_nothing},
            {"the_club_page_loads_only_its_own_script_and_style", t_the_club_page_loads_only_its_own_script_and_style},
            {"the_version_of_the_renderer_stands_in_one_file", t_the_version_of_the_renderer_stands_in_one_file},
            {"every_part_the_script_looks_for_is_on_the_page", t_every_part_the_script_looks_for_is_on_the_page},
            {"the_script_has_words_for_every_trouble", t_the_script_has_words_for_every_trouble},
            {"the_script_asks_as_the_server_reads", t_the_script_asks_as_the_server_reads},
            {"every_button_of_the_server_does_something", t_every_button_of_the_server_does_something},
            {"a_press_during_a_look_ends_it_and_a_late_answer_is_dropped", t_a_press_during_a_look_ends_it_and_a_late_answer_is_dropped},
            {"the_renderer_gets_no_address_it_could_send_its_recording_to", t_the_renderer_gets_no_address_it_could_send_its_recording_to},
            {"the_script_asks_about_emoji", t_the_script_asks_about_emoji})
