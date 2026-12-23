#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/clubd_root.h"
#include "apps/club/clubd/keys_page.h"
#include "apps/club/clubd/keys_script.h"
#include "apps/club/clubd/keys_style.h"
#include "apps/club/clubd/media_page.h"
#include "apps/club/clubd/media_script.h"
#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/drv/keyserve/keyserve.h"

static bool has(mserve_text text, const char *words) {
    size_t len = strlen(words);
    for (size_t place = 0; place + len <= text.len; place++) {
        if (memcmp(text.bytes + place, words, len) == 0) return true;
    }
    return false;
}

static void t_the_whole_page_and_script_are_served(ctest_t *test) {
    CHECK_EQ_U64(test, clubd_root_config.media_page.len, clubd_media_page_len);
    CHECK_EQ_U64(test, clubd_root_config.media_script.len, clubd_media_script_len);
    CHECK(test, clubd_root_config.media_page.bytes == clubd_media_page);
    CHECK(test, clubd_root_config.media_script.bytes == clubd_media_script);
}

static const char *const never[] = {"<style", "style=", "onclick", "http:", "https:", "innerHTML", "eval(", "location.", " download", "blob:"};

static void t_the_page_loads_only_its_own_script(ctest_t *test) {
    CHECK(test, has(clubd_root_config.media_page, "<script src=\"/media/app.js\" defer></script>"));
    for (size_t index = 0; index < sizeof never / sizeof never[0]; index++) {
        CHECK(test, !has(clubd_root_config.media_page, never[index]));
        CHECK(test, !has(clubd_root_config.media_script, never[index]));
    }
}

static const char brands[] = "[\"isom\", \"iso2\", \"iso3\", \"iso4\", \"iso5\", \"iso6\", \"mp41\", \"mp42\", \"avc1\", \"M4V \", "
                             "\"MSNV\", \"3gp4\", \"3gp5\", \"qt  \"]";

static void t_the_script_knows_the_stores_video_brands(ctest_t *test) {
    CHECK(test, has(clubd_root_config.media_script, brands));
}

static mserve_text keys_page_text(void) {
    return (mserve_text){.bytes = clubd_keys_page, .len = clubd_keys_page_len};
}

static mserve_text keys_script_text(void) {
    return (mserve_text){.bytes = clubd_keys_script, .len = clubd_keys_script_len};
}

static mserve_text keys_style_text(void) {
    return (mserve_text){.bytes = clubd_keys_style, .len = clubd_keys_style_len};
}

static size_t keys_count(mserve_text text, const char *words) {
    size_t len = strlen(words);
    size_t found = 0;
    for (size_t place = 0; place + len <= text.len; place++) {
        if (memcmp(text.bytes + place, words, len) == 0) found++;
    }
    return found;
}

static void t_the_key_page_files_stay_small(ctest_t *test) {
    CHECK(test, clubd_keys_page_len > 0 && clubd_keys_page_len <= 4096);
    CHECK(test, clubd_keys_script_len > 0 && clubd_keys_script_len <= 24576);
    CHECK(test, clubd_keys_style_len > 0 && clubd_keys_style_len <= 8192);
}

static const char *const keys_never[] = {"http:", "https:", "\"//", "url(", "@import", "<style", "style=", "onclick", "onload", "innerHTML",
                                         "outerHTML", "insertAdjacentHTML", "document.write", "eval(", "new Function", "localStorage",
                                         "sessionStorage", "indexedDB", "document.cookie", "clipboard", "console.", "location", "history."};

static void t_the_key_page_names_no_other_address_and_keeps_nothing(ctest_t *test) {
    for (size_t index = 0; index < sizeof keys_never / sizeof keys_never[0]; index++) {
        CHECK(test, !has(keys_page_text(), keys_never[index]));
        CHECK(test, !has(keys_script_text(), keys_never[index]));
        CHECK(test, !has(keys_style_text(), keys_never[index]));
    }
}

static void t_the_key_page_has_no_inline_script(ctest_t *test) {
    CHECK_EQ_U64(test, keys_count(keys_page_text(), "<script"), 1);
    CHECK(test, has(keys_page_text(), "<script src=\"/keys/app.js\" defer></script>"));
    CHECK(test, has(keys_page_text(), "<link rel=\"stylesheet\" href=\"/keys/app.css\">"));
    CHECK_EQ_U64(test, keys_count(keys_page_text(), "href=\""), 2);
    CHECK_EQ_U64(test, keys_count(keys_page_text(), "src=\""), 1);
}

static const char *const keys_needed[] = {"field.type = \"password\"", "field.autocomplete = \"off\"", "referrerPolicy: \"same-origin\"",
                                          "redirect: \"manual\"", "\"Content-Type\": \"text/plain\"", "addEventListener(\"pagehide\", emptyAll)",
                                          "body.unknown === true", "body.logged", "answer.status === 409"};

static void t_the_key_script_sends_what_the_driver_takes(ctest_t *test) {
    for (size_t index = 0; index < sizeof keys_needed / sizeof keys_needed[0]; index++) {
        CHECK(test, has(keys_script_text(), keys_needed[index]));
    }
}

static const char *const keys_answers[] = {"  400: ", "  401: ", "  403: ", "  404: ", "  405: ", "  411: ",
                                           "  413: ", "  415: ", "  422: ", "  429: ", "  431: ", "body && Object.keys(body).length === 0"};

static void t_the_key_script_has_words_for_every_refusal(ctest_t *test) {
    for (size_t index = 0; index < sizeof keys_answers / sizeof keys_answers[0]; index++) {
        CHECK(test, has(keys_script_text(), keys_answers[index]));
    }
}

static void t_the_key_script_waits_as_long_as_the_driver_counts(ctest_t *test) {
    char words[64] = {0};
    core_buf_t line;
    CHECK(test, core_buf_init(&line, words, sizeof words - 1u));
    core_buf_put_str(&line, core_str_from_cstr("Wait "));
    core_buf_put_u64(&line, KEYSERVE_WINDOW_MS / 60000);
    core_buf_put_str(&line, core_str_from_cstr(" minutes, then try again."));
    CHECK(test, !core_buf_overflow(&line));
    CHECK(test, has(keys_script_text(), words));
}

static void t_the_key_script_warns_of_what_the_page_cannot_do(ctest_t *test) {
    CHECK(test, has(keys_script_text(), "This does not cancel the key at the service itself."));
    CHECK(test, has(keys_script_text(), "If your browser offers to save it, say no."));
    CHECK(test, has(keys_script_text(), "Posts stop. To start again, set a new key and switch the channel on again in Claude."));
    CHECK(test, !has(keys_script_text(), "until a new key is set"));
}

static void t_the_key_script_says_when_a_channel_must_be_switched_on(ctest_t *test) {
    CHECK(test, has(keys_script_text(), "The next post uses it. If the channel was stopped, switch it on again in Claude."));
    CHECK(test, has(keys_script_text(), "Posts that need a key from this page stop until then."));
    CHECK_EQ_U64(test, keys_count(keys_script_text(), "stop until a working key is set and the channel is switched on again."), 2);
    CHECK_EQ_U64(test, keys_count(keys_script_text(), "until a working key is set"), 2);
    CHECK(test, !has(keys_script_text(), "In use now"));
}

enum { PAGE_NAME_BYTES = 64, PAGE_CALLS_MIN = 100, PAGE_IDS_MIN = 10, PAGE_CLASSES_MIN = 10 };

typedef struct page_name {
    size_t end;
    char text[PAGE_NAME_BYTES];
} page_name;

static const char *const browser_names[] = {"Boolean", "Date", "Event", "Number", "Set", "String", "fetch"};

static bool name_byte(unsigned char byte) {
    static const char bytes[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_$-";
    return byte != 0 && strchr(bytes, byte) != NULL;
}

static bool name_kept(mserve_text text, size_t start, size_t end, page_name *name) {
    if (start == end || end - start >= sizeof name->text) return false;
    memset(name, 0, sizeof *name);
    memcpy(name->text, text.bytes + start, end - start);
    name->end = end;
    return true;
}

static bool is_method(mserve_text text, size_t start) {
    if (start == 0 || text.bytes[start - 1] != '.') return false;
    return start < 3 || memcmp(text.bytes + start - 3, "...", 3) != 0;
}

static bool next_call(mserve_text text, page_name *name) {
    for (size_t place = name->end + 1; place < text.len; place++) {
        size_t start = place;
        if (text.bytes[place] != '(') continue;
        while (start > 0 && name_byte(text.bytes[start - 1])) start--;
        if (!is_method(text, start) && name_kept(text, start, place, name)) return true;
    }
    return false;
}

static bool next_after(mserve_text text, const char *words, page_name *name) {
    size_t len = strlen(words);
    for (size_t start = name->end + len; start < text.len; start++) {
        size_t end = start;
        if (memcmp(text.bytes + start - len, words, len) != 0) continue;
        while (end < text.len && name_byte(text.bytes[end])) end++;
        if (name_kept(text, start, end, name)) return true;
    }
    return false;
}

static bool has_around(mserve_text text, const char *before, const char *name, const char *after) {
    char words[PAGE_NAME_BYTES * 2];
    int wrote = snprintf(words, sizeof words, "%s%s%s", before, name, after);
    return wrote > 0 && (size_t)wrote < sizeof words && has(text, words);
}

static bool is_defined(mserve_text script, const char *name) {
    for (size_t index = 0; index < sizeof browser_names / sizeof browser_names[0]; index++) {
        if (strcmp(browser_names[index], name) == 0) return true;
    }
    return has_around(script, "function ", name, "(") || has_around(script, "const ", name, " = (");
}

static void t_the_key_script_calls_only_what_it_defines(ctest_t *test) {
    page_name name = {0};
    size_t calls = 0;
    while (next_call(keys_script_text(), &name)) {
        calls++;
        if (!is_defined(keys_script_text(), name.text)) CHECK_EQ_STR(test, name.text, "a name that is defined");
    }
    CHECK(test, calls >= PAGE_CALLS_MIN);
}

static void t_the_key_script_asks_only_for_ids_of_the_page(ctest_t *test) {
    page_name name = {0};
    size_t asked = 0;
    while (next_after(keys_script_text(), "byId(\"", &name)) {
        asked++;
        if (!has_around(keys_page_text(), " id=\"", name.text, "\"")) CHECK_EQ_STR(test, name.text, "an id of the page");
    }
    CHECK(test, asked >= PAGE_IDS_MIN);
    CHECK_EQ_U64(test, keys_count(keys_script_text(), "byId("), asked);
    CHECK_EQ_U64(test, keys_count(keys_script_text(), "getElementById("), 1);
    CHECK(test, !has(keys_script_text(), "querySelector(\"#"));
}

static bool is_drawn(const char *name) {
    mserve_text script = keys_script_text();
    if (has_around(keys_page_text(), "class=\"", name, "\"")) return true;
    return has_around(script, ", \"", name, "\"") || has_around(script, ", `", name, " $");
}

static void t_the_key_script_asks_only_for_classes_that_are_drawn(ctest_t *test) {
    static const char *const askers[] = {"querySelector(\".", "querySelectorAll(\"."};
    size_t asked = 0;
    for (size_t index = 0; index < sizeof askers / sizeof askers[0]; index++) {
        page_name name = {0};
        while (next_after(keys_script_text(), askers[index], &name)) {
            asked++;
            if (!is_drawn(name.text)) CHECK_EQ_STR(test, name.text, "a class that is drawn");
        }
    }
    CHECK(test, asked >= PAGE_CLASSES_MIN);
}

CTEST_SUITE("clubd_page",
            {"the_key_script_calls_only_what_it_defines", t_the_key_script_calls_only_what_it_defines},
            {"the_key_script_asks_only_for_ids_of_the_page", t_the_key_script_asks_only_for_ids_of_the_page},
            {"the_key_script_asks_only_for_classes_that_are_drawn", t_the_key_script_asks_only_for_classes_that_are_drawn},
            {"the_key_script_says_when_a_channel_must_be_switched_on", t_the_key_script_says_when_a_channel_must_be_switched_on},
            {"the_key_script_warns_of_what_the_page_cannot_do", t_the_key_script_warns_of_what_the_page_cannot_do},
            {"the_whole_page_and_script_are_served", t_the_whole_page_and_script_are_served},
            {"the_page_loads_only_its_own_script", t_the_page_loads_only_its_own_script},
            {"the_script_knows_the_stores_video_brands", t_the_script_knows_the_stores_video_brands},
            {"the_key_page_files_stay_small", t_the_key_page_files_stay_small},
            {"the_key_page_names_no_other_address_and_keeps_nothing", t_the_key_page_names_no_other_address_and_keeps_nothing},
            {"the_key_page_has_no_inline_script", t_the_key_page_has_no_inline_script},
            {"the_key_script_sends_what_the_driver_takes", t_the_key_script_sends_what_the_driver_takes},
            {"the_key_script_has_words_for_every_refusal", t_the_key_script_has_words_for_every_refusal},
            {"the_key_script_waits_as_long_as_the_driver_counts", t_the_key_script_waits_as_long_as_the_driver_counts})
