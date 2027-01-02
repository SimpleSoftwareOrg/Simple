#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/club_later.h"
#include "apps/club/clubd/club_line.h"
#include "apps/club/clubd/club_form.h"
#include "apps/club/clubd/club_notes.h"
#include "apps/club/clubd/club_page.h"
#include "apps/club/clubd/club_pages.h"
#include "apps/club/clubd/club_press.h"
#include "apps/club/clubd/club_script.h"
#include "apps/club/clubd/club_style.h"
#include "apps/club/clubd/club_style_wide.h"
#include "apps/club/clubd/club_try.h"
#include "apps/club/clubd/club_typed.h"
#include "apps/club/clubd/clubd_keys.h"
#include "apps/club/clubd/clubd_page.h"
#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/clubd_root.h"
#include "apps/club/clubd/keys_page.h"
#include "apps/club/clubd/keys_script.h"
#include "apps/club/clubd/keys_shell.h"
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

static void t_the_keys_page_is_served_whole(ctest_t *test) {
    CHECK_EQ_U64(test, clubd_key_page.page.len, clubd_keys_page_len);
    CHECK_EQ_U64(test, clubd_key_page.script.len, clubd_keys_script_len);
    CHECK_EQ_U64(test, clubd_key_page.style.len, clubd_keys_style_len);
    CHECK_EQ_U64(test, clubd_key_page.shell.len, clubd_keys_shell_len);
    CHECK(test, clubd_key_page.page.bytes == clubd_keys_page && clubd_key_page.script.bytes == clubd_keys_script);
    CHECK(test, clubd_key_page.style.bytes == clubd_keys_style && clubd_key_page.shell.bytes == clubd_keys_shell);
}

static bool page_test_has_later(const root_club_page *page) {
    const pageserve_file *file = &page->files[2];
    return strcmp(file->name, "later.js") == 0 && file->bytes == clubd_club_later && file->len == clubd_club_later_len;
}

static bool page_test_has_form(const root_club_page *page) {
    const pageserve_file *file = &page->files[3];
    return strcmp(file->name, "form.js") == 0 && file->bytes == clubd_club_form && file->len == clubd_club_form_len;
}

static bool page_test_has_try(const root_club_page *page) {
    const pageserve_file *file = &page->files[4];
    return strcmp(file->name, "try.js") == 0 && file->bytes == clubd_club_try && file->len == clubd_club_try_len;
}

static bool page_test_has_press(const root_club_page *page, size_t place) {
    const pageserve_file *file = &page->files[place];
    return strcmp(file->name, "press.js") == 0 && file->bytes == clubd_club_press && file->len == clubd_club_press_len;
}

static bool page_test_has_notes(const root_club_page *page, size_t place) {
    const pageserve_file *file = &page->files[place];
    return strcmp(file->name, "notes.js") == 0 && file->bytes == clubd_club_notes && file->len == clubd_club_notes_len;
}

static bool page_test_has_pages(const root_club_page *page, size_t place) {
    const pageserve_file *file = &page->files[place];
    return strcmp(file->name, "pages.js") == 0 && file->bytes == clubd_club_pages && file->len == clubd_club_pages_len;
}

static bool page_test_has_line(const root_club_page *page, size_t place) {
    const pageserve_file *file = &page->files[place];
    return strcmp(file->name, "line.js") == 0 && file->bytes == clubd_club_line && file->len == clubd_club_line_len;
}

static bool page_test_has_typed(const root_club_page *page, size_t place) {
    const pageserve_file *file = &page->files[place];
    return strcmp(file->name, "typed.js") == 0 && file->bytes == clubd_club_typed && file->len == clubd_club_typed_len;
}

static void t_the_club_page_is_served_whole(ctest_t *test) {
    CHECK(test, clubd_root_config.club_page == &clubd_app_page);
    CHECK_EQ_U64(test, clubd_app_page.shell.len, clubd_club_page_len);
    CHECK_EQ_U64(test, clubd_app_page.file_count, 8);
    CHECK(test, page_test_has_later(&clubd_app_page));
    CHECK(test, page_test_has_press(&clubd_app_page, 3));
    CHECK(test, page_test_has_notes(&clubd_app_page, 4));
    CHECK(test, page_test_has_pages(&clubd_app_page, 5));
    CHECK(test, page_test_has_line(&clubd_app_page, 6));
    CHECK(test, page_test_has_typed(&clubd_app_page, 7));
    CHECK_EQ_U64(test, clubd_app_page.files[0].len, clubd_club_script_len);
    CHECK_EQ_U64(test, clubd_app_page.files[1].len, clubd_club_style_len);
    CHECK(test, clubd_app_page.shell.bytes == clubd_club_page);
    CHECK(test, clubd_app_page.files[0].bytes == clubd_club_script && clubd_app_page.files[1].bytes == clubd_club_style);
}

static void t_the_new_pages_are_served_whole_with_the_same_shell(ctest_t *test) {
    CHECK(test, clubd_app_page.switched == &clubd_blocks_page && clubd_blocks_page.switched == NULL);
    CHECK(test, clubd_blocks_page.asks.places == PAGESERVE_CONNECTIONS && clubd_blocks_page.viewers);
    CHECK(test, clubd_blocks_page.shell.bytes == clubd_club_page);
    CHECK_EQ_U64(test, clubd_blocks_page.shell.len, clubd_club_page_len);
}

static void t_the_new_pages_bring_the_files_of_the_shell_and_the_form(ctest_t *test) {
    CHECK_EQ_U64(test, clubd_blocks_page.file_count, 10);
    CHECK(test, page_test_has_try(&clubd_blocks_page));
    CHECK(test, page_test_has_form(&clubd_blocks_page));
    CHECK(test, page_test_has_later(&clubd_blocks_page));
    CHECK(test, page_test_has_press(&clubd_blocks_page, 5));
    CHECK(test, page_test_has_notes(&clubd_blocks_page, 6));
    CHECK(test, page_test_has_pages(&clubd_blocks_page, 7));
    CHECK(test, page_test_has_line(&clubd_blocks_page, 8));
    CHECK(test, page_test_has_typed(&clubd_blocks_page, 9));
    CHECK(test, clubd_blocks_page.files[0].bytes == clubd_club_script && clubd_blocks_page.files[1].bytes == clubd_club_style_wide);
    CHECK_EQ_U64(test, clubd_blocks_page.files[0].len, clubd_club_script_len);
    CHECK_EQ_U64(test, clubd_blocks_page.files[1].len, clubd_club_style_wide_len);
}

static void page_style_lines(ctest_t *test, core_str_t line, core_str_t other) {
    static const char width[] = "  --columnMax: 1440px;";
    static const char above[] = "  padding: max(min(1.5rem, 2vw), env(safe-area-inset-top)) ";
    if (core_str_eq(line, other)) return;
    CHECK(test, core_str_eq(line, core_str_from_cstr(width)) || core_str_starts_with(line, core_str_from_cstr(above)));
}

static void t_the_wide_frame_differs_only_in_its_width_and_the_room_above(ctest_t *test) {
    core_str_t wide = {(const char *)clubd_club_style_wide, clubd_club_style_wide_len};
    core_str_t plain = {(const char *)clubd_club_style, clubd_club_style_len};
    core_str_t line;
    core_str_t other;
    while (core_str_split_once(wide, core_str_from_cstr("\n"), &line, &wide) && core_str_split_once(plain, core_str_from_cstr("\n"), &other, &plain)) {
        page_style_lines(test, line, other);
    }
    CHECK(test, core_str_eq(wide, plain));
    CHECK_EQ_U64(test, CLUBD_BLOCKS_WIDEST, 1440);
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

static mserve_text keys_shell_text(void) {
    return (mserve_text){.bytes = clubd_keys_shell, .len = clubd_keys_shell_len};
}

static void t_the_key_page_files_stay_small(ctest_t *test) {
    CHECK(test, clubd_keys_page_len > 0 && clubd_keys_page_len <= 4096);
    CHECK(test, clubd_keys_script_len > 0 && clubd_keys_script_len <= 24576);
    CHECK(test, clubd_keys_shell_len > 0 && clubd_keys_shell_len <= 8192);
    CHECK(test, clubd_keys_style_len > 0 && clubd_keys_style_len <= 8192);
}

static const char *const keys_never[] = {"http:", "https:", "\"//", "url(", "@import", "<style", "style=", "onclick", "onload", "innerHTML",
                                         "outerHTML", "insertAdjacentHTML", "document.write", "eval(", "new Function", "localStorage",
                                         "sessionStorage", "indexedDB", "document.cookie", "clipboard", "console.", "location", "history."};

static void t_the_key_page_names_no_other_address_and_keeps_nothing(ctest_t *test) {
    for (size_t index = 0; index < sizeof keys_never / sizeof keys_never[0]; index++) {
        CHECK(test, !has(keys_page_text(), keys_never[index]));
        CHECK(test, !has(keys_script_text(), keys_never[index]));
        CHECK(test, !has(keys_shell_text(), keys_never[index]));
        CHECK(test, !has(keys_style_text(), keys_never[index]));
    }
}

static void t_the_key_page_has_no_inline_script(ctest_t *test) {
    CHECK_EQ_U64(test, keys_count(keys_page_text(), "<script"), 1);
    CHECK(test, has(keys_page_text(), "<script type=\"module\" src=\"/keys/app.js\"></script>"));
    CHECK(test, has(keys_page_text(), "<link rel=\"stylesheet\" href=\"/keys/app.css\">"));
    CHECK(test, has(keys_page_text(), "<a id=\"notice-link\" href=\"/keys\" hidden>"));
    CHECK_EQ_U64(test, keys_count(keys_page_text(), "href=\""), 5);
    CHECK_EQ_U64(test, keys_count(keys_page_text(), "src=\""), 1);
}

static void t_the_key_field_is_the_browsers_own(ctest_t *test) {
    CHECK(test, has(keys_page_text(), "<input id=\"value\" type=\"password\" autocomplete=\"off\""));
    CHECK(test, has(keys_page_text(), "<dialog id=\"sheet\""));
    CHECK_EQ_U64(test, keys_count(keys_page_text(), "<input"), 1);
    CHECK(test, has(keys_script_text(), "byId(\"sheet\").showModal()"));
    CHECK(test, has(keys_script_text(), "await openShell(\"keys\", deeds, byId(\"value\"), [\"keys\", \"ask\"])"));
}

static void t_jui_gets_no_address_it_could_send_its_recording_to(ctest_t *test) {
    CHECK(test, !has(keys_shell_text(), "replay:"));
    CHECK(test, !has(keys_shell_text(), "actions:"));
    CHECK(test, !has(keys_shell_text(), "stream:"));
    CHECK(test, has(keys_shell_text(), "page: false,"));
    CHECK(test, has(keys_shell_text(), "layout: `${base}catalogs/site.json`"));
    CHECK(test, has(keys_shell_text(), "window.addEventListener(\"paste\", guard, true)"));
    CHECK(test, has(keys_shell_text(), "window.addEventListener(\"drop\", guard, true)"));
    CHECK(test, has(keys_page_text(), "<meta name=\"jui\" content=\"/ui/542d5c7fcc2a/\">"));
    CHECK_EQ_U64(test, keys_count(keys_page_text(), "<link rel=\"modulepreload\" href=\"/ui/542d5c7fcc2a/js/"), 3);
    CHECK_EQ_U64(test, keys_count(keys_page_text(), "rel=\"modulepreload\""), 3);
    CHECK(test, !has(keys_shell_text(), "keys"));
}

static void t_a_sign_without_a_font_does_not_close_the_key_page(ctest_t *test) {
    CHECK(test, has(keys_shell_text(), "const SIGNS = \"Signs no font has\";"));
    CHECK(test, has(keys_shell_text(), "if (error && !error.message?.startsWith(SIGNS)) partly();"));
}

static const char *const keys_needed[] = {"\"Content-Type\": \"text/plain\"", "addEventListener(\"pagehide\", leave)",
                                          "body.unknown === true", "body.logged", "answer.status === 409",
                                          "request(`/keys/${sent.run}/${sent.number}/${sent.change}${tail}`"};

static void t_the_key_script_sends_what_the_driver_takes(ctest_t *test) {
    for (size_t index = 0; index < sizeof keys_needed / sizeof keys_needed[0]; index++) {
        CHECK(test, has(keys_script_text(), keys_needed[index]));
    }
    CHECK(test, has(keys_shell_text(), "referrerPolicy: \"same-origin\""));
    CHECK(test, has(keys_shell_text(), "redirect: \"manual\""));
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

static void t_the_key_page_warns_of_what_it_cannot_do(ctest_t *test) {
    CHECK(test, has(keys_page_text(), "If your browser offers to save it, say no."));
    CHECK(test, has(keys_script_text(), "Posts stop. To start again, set a new key and switch the channel on again in Claude."));
    CHECK(test, !has(keys_script_text(), "until a new key is set"));
}

static void t_the_key_script_has_own_words_for_the_staff_key(ctest_t *test) {
    CHECK(test, has(keys_script_text(), "const ACCOUNTS = [\"test\", \"live\", \"staff\", \"none\"];"));
    CHECK(test, has(keys_script_text(), "The next message to your staff group uses it."));
    CHECK(test, has(keys_script_text(), "Messages to your staff group stop. Set a new key, then ask Claude whether they are on. Posts go on."));
    CHECK(test, has(keys_script_text(), "412: \"The live bot, the test bot and the staff bot must be three different bots."));
}

static void t_the_key_script_says_when_a_channel_must_be_switched_on(ctest_t *test) {
    CHECK(test, has(keys_script_text(), "The next post uses it. If the channel was stopped, switch it on again in Claude."));
    CHECK(test, has(keys_script_text(), "Posts that need a key from this page stop until then."));
    CHECK_EQ_U64(test, keys_count(keys_script_text(), "stop until a working key is set and the channel is switched on again."), 1);
    CHECK_EQ_U64(test, keys_count(keys_script_text(), "until a working key is set"), 1);
    CHECK(test, !has(keys_script_text(), "In use now"));
}

enum { PAGE_NAME_BYTES = 64, PAGE_CALLS_MIN = 80, PAGE_SHELL_CALLS_MIN = 20, PAGE_IDS_MIN = 10 };

typedef struct page_name {
    size_t end;
    char text[PAGE_NAME_BYTES];
} page_name;

static const char *const browser_names[] = {"Blob", "Boolean", "Date", "Map", "Number", "Promise", "Set", "String", "fetch", "import",
                                            "matchMedia", "setTimeout", "clearTimeout"};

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
    return has_around(script, "function ", name, "(") || has_around(script, "const ", name, " = (") || has_around(script, " ", name, ", ")
        || has_around(script, " ", name, " }") || has_around(script, "const { ", name, " }")
        || has_around(script, "let ", name, " = ") || has_around(script, "((", name, ") => ");
}

static void check_calls(ctest_t *test, mserve_text script, size_t least) {
    page_name name = {0};
    size_t calls = 0;
    while (next_call(script, &name)) {
        calls++;
        if (!is_defined(script, name.text)) CHECK_EQ_STR(test, name.text, "a name that is defined");
    }
    CHECK(test, calls >= least);
}

static void t_the_key_scripts_call_only_what_they_define(ctest_t *test) {
    check_calls(test, keys_script_text(), PAGE_CALLS_MIN);
    check_calls(test, keys_shell_text(), PAGE_SHELL_CALLS_MIN);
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
    CHECK(test, !has(keys_script_text(), "querySelector"));
}

CTEST_SUITE("clubd_page",
            {"a_sign_without_a_font_does_not_close_the_key_page", t_a_sign_without_a_font_does_not_close_the_key_page},
            {"the_key_scripts_call_only_what_they_define", t_the_key_scripts_call_only_what_they_define},
            {"the_key_script_asks_only_for_ids_of_the_page", t_the_key_script_asks_only_for_ids_of_the_page},
            {"the_key_script_has_own_words_for_the_staff_key", t_the_key_script_has_own_words_for_the_staff_key},
            {"the_key_script_says_when_a_channel_must_be_switched_on", t_the_key_script_says_when_a_channel_must_be_switched_on},
            {"the_key_page_warns_of_what_it_cannot_do", t_the_key_page_warns_of_what_it_cannot_do},
            {"the_key_field_is_the_browsers_own", t_the_key_field_is_the_browsers_own},
            {"jui_gets_no_address_it_could_send_its_recording_to", t_jui_gets_no_address_it_could_send_its_recording_to},
            {"the_whole_page_and_script_are_served", t_the_whole_page_and_script_are_served},
            {"the_club_page_is_served_whole", t_the_club_page_is_served_whole},
            {"the_new_pages_are_served_whole_with_the_same_shell", t_the_new_pages_are_served_whole_with_the_same_shell},
            {"the_new_pages_bring_the_files_of_the_shell_and_the_form", t_the_new_pages_bring_the_files_of_the_shell_and_the_form},
            {"the_wide_frame_differs_only_in_its_width_and_the_room_above", t_the_wide_frame_differs_only_in_its_width_and_the_room_above},
            {"the_keys_page_is_served_whole", t_the_keys_page_is_served_whole},
            {"the_page_loads_only_its_own_script", t_the_page_loads_only_its_own_script},
            {"the_script_knows_the_stores_video_brands", t_the_script_knows_the_stores_video_brands},
            {"the_key_page_files_stay_small", t_the_key_page_files_stay_small},
            {"the_key_page_names_no_other_address_and_keeps_nothing", t_the_key_page_names_no_other_address_and_keeps_nothing},
            {"the_key_page_has_no_inline_script", t_the_key_page_has_no_inline_script},
            {"the_key_script_sends_what_the_driver_takes", t_the_key_script_sends_what_the_driver_takes},
            {"the_key_script_has_words_for_every_refusal", t_the_key_script_has_words_for_every_refusal},
            {"the_key_script_waits_as_long_as_the_driver_counts", t_the_key_script_waits_as_long_as_the_driver_counts})
