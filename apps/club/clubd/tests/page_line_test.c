#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/line_kit.h"
#include "ctest/ctest.h"

enum { LINE_PAGES = 3, LINE_TEXT_BYTES = 1024, LINE_FILE_BYTES = 33554432, LINE_MINUTE_MS = 61000, LINE_TAIL = 100, LINE_PARTS = 5 };

static const char line_blocks[] = "PAGE_BLOCKS=on\n";
static const char *const line_pages[LINE_PAGES] = {"/bar", "/nights", "/knowhow"};
static const char line_create[] = "\"action\":\"create\",\"title\":\"Closing the bar\",\"body\":\"Wipe the counter.\"";
static const char line_nights_for_owners[] =
    "{\"name\":\"nights\",\"title\":\"Nights\",\"address\":\"/nights\",\"says\":\"The month and every night\","
    "\"need\":[\"owner\"],\"menu\":{\"place\":2,\"icon\":\"calendarToday\"},\"blocks\":[%s]}";

static char line_marks[LINE_PAGES][LINE_KIT_MARK_BYTES];
static char line_text[LINE_TEXT_BYTES];
static char line_later[LINE_KIT_MARK_BYTES];
static char line_kept[PAGE_KIT_REPLY_BYTES];
static unsigned char line_file[LINE_FILE_BYTES];

static const char *line_hello(void) {
    const int written = snprintf(line_text, sizeof line_text,
                                 "{\"v\":1,\"hello\":{\"mark\":\"%s\",\"held\":[{\"at\":\"/bar\",\"mark\":\"%s\"},{\"at\":\"/nights\",\"mark\":\"%s\"},"
                                 "{\"at\":\"/knowhow\",\"mark\":\"%s\"}]}}",
                                 line_marks[2], line_marks[0], line_marks[1], line_marks[2]);
    return written > 0 && (size_t)written < sizeof line_text ? line_text : "";
}

static bool line_looked(const char *token) {
    for (size_t page = 0; page < LINE_PAGES; page++) {
        if (!line_kit_look(line_pages[page], token, line_marks[page])) return false;
    }
    return true;
}

static bool line_ready(const char *token) {
    return line_kit_start(&clubd_root_config, line_blocks) && line_looked(token) && line_kit_open(token, line_hello()) &&
           !line_kit_hears("changed") && line_kit_listen(LINE_KIT_WAIT_MS) && !line_kit_hears("changed") && !line_kit_hears("gone");
}

static bool line_hears_only_the_article(void) {
    return line_kit_hears("\"changed\":[\"/knowhow\"],\"mark\":\"") && !line_kit_hears("/bar") && !line_kit_hears("/nights") && !line_kit_hears("gone");
}

static bool line_quiet(uint64_t millis) {
    return line_kit_listen(millis) && !line_kit_hears("changed") && !line_kit_hears("gone") && !line_kit_hears("closed");
}

static bool line_later_than(const char *mark) {
    return strlen(line_later) == strlen(mark) && strcmp(line_later, mark) > 0;
}

static void t_a_page_says_its_mark_and_the_line_names_what_changed(ctest_t *test) {
    CHECK(test, line_ready("page02"));
    CHECK(test, keys_kit_call("caller01", "knowhow", line_create));
    CHECK(test, line_kit_listen(LINE_KIT_WAIT_MS));
    CHECK(test, line_hears_only_the_article());
    CHECK(test, line_kit_look("/knowhow", "page02", line_later));
    CHECK(test, line_later_than(line_marks[2]));
    CHECK(test, line_quiet(LINE_KIT_WAIT_MS));
}

static void t_minutes_that_pass_change_nothing(ctest_t *test) {
    CHECK(test, line_ready("page02"));
    for (uint32_t part = 0; part < LINE_PARTS; part++) {
        CHECK(test, line_kit_say("{\"ask\":true}") && line_quiet(LINE_MINUTE_MS / 2));
        CHECK(test, line_kit_hears("\"alive\":true"));
    }
}

static bool line_screens(const char *words) {
    return keys_kit_call("caller01", "screens", words);
}

static bool line_nights_closed(void) {
    static char arguments[2 * LINE_TEXT_BYTES];
    static char document[LINE_TEXT_BYTES];
    int written = snprintf(document, sizeof document, line_nights_for_owners, "{\"block\":\"month\",\"width\":\"full\"}");
    if (written <= 0 || (size_t)written >= sizeof document) return false;
    written = snprintf(arguments, sizeof arguments,
                       "\"action\":\"try\",\"kind\":\"page\",\"name\":\"nights\",\"reason\":\"A test\",\"made_from\":0,\"document\":%s", document);
    if (written <= 0 || (size_t)written >= sizeof arguments || !line_screens(arguments)) return false;
    return line_screens("\"action\":\"keep\",\"number\":1,\"confirm\":true,\"seen\":0");
}

static void t_a_right_that_is_taken_away_is_gone(ctest_t *test) {
    CHECK(test, line_ready("page02"));
    CHECK(test, line_nights_closed());
    CHECK(test, line_kit_listen(LINE_KIT_WAIT_MS));
    CHECK(test, line_kit_hears("\"gone\":[\"/nights\"]"));
    CHECK(test, line_kit_hears("\"changed\":[\"/bar\",\"/knowhow\"]"));
    CHECK(test, page_kit_get("/look?at=/nights&wide=412&line=38", "page02") == 200 && page_kit_says("There is no such page for you."));
    CHECK(test, !line_kit_live(line_later));
    CHECK(test, line_kit_look("/nights", "page01", line_later));
}

static void t_a_person_who_leaves_loses_the_line(ctest_t *test) {
    CHECK(test, line_ready("page02"));
    CHECK(test, keys_kit_call("caller01", "people", "\"action\":\"remove\",\"person\":2"));
    CHECK(test, line_kit_listen(LINE_KIT_WAIT_MS));
    CHECK(test, line_kit_hears("closed") && !line_kit_hears("\"changed\""));
}

static void t_after_a_start_every_page_is_looked_at_again_once(ctest_t *test) {
    CHECK(test, line_ready("page02"));
    CHECK(test, keys_kit_restart());
    CHECK(test, line_kit_open("page02", line_hello()));
    CHECK(test, line_kit_hears("\"changed\":[\"/bar\",\"/nights\",\"/knowhow\"]"));
    CHECK(test, line_looked("page02"));
    CHECK(test, line_kit_listen(LINE_KIT_WAIT_MS) && !line_kit_hears("changed"));
}

static bool line_spoil_the_end(void) {
    const ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
    const core_str_t name = core_str_from_cstr("events.raw");
    size_t len = 0;
    if (files.ops->read_all(files.ctx, name, (ports_room_t){.buf = line_file, .cap = sizeof line_file}, &len) != PORTS_KFS_OK) return false;
    if (len <= LINE_TAIL || len > sizeof line_file) return false;
    line_file[len - LINE_TAIL] ^= 0x5A;
    return files.ops->replace(files.ctx, name, (ports_bytes_t){line_file, len}, 0600) == PORTS_KFS_OK;
}

static bool line_bar_has_no_mark(void) {
    return page_kit_get("/look?at=/bar&wide=412&line=38", "page02") == 200 && !line_kit_live(line_later);
}

static void t_a_file_with_a_damaged_end_ends_the_marks_until_it_is_sound_again(ctest_t *test) {
    CHECK(test, line_ready("page02"));
    CHECK(test, line_spoil_the_end());
    CHECK(test, keys_kit_call("caller01", "knowhow", line_create));
    CHECK(test, line_kit_listen(LINE_KIT_WAIT_MS));
    CHECK(test, line_kit_hears("\"changed\":[\"/bar\",\"/nights\",\"/knowhow\"],\"mark\":\"0\""));
    CHECK(test, line_bar_has_no_mark());
    CHECK(test, line_kit_listen(LINE_MINUTE_MS));
    CHECK(test, line_kit_look("/bar", "page02", line_later) && line_later_than(line_marks[0]));
}

static void t_an_address_with_a_try_or_of_no_page_has_no_mark(ctest_t *test) {
    CHECK(test, line_kit_start(&clubd_root_config, line_blocks));
    CHECK(test, line_kit_look("/bar", "page01", line_later));
    CHECK(test, page_kit_get("/look?at=/bar?try=1&wide=412&line=38", "page01") == 200 && !page_kit_says("\"live\""));
    CHECK(test, page_kit_get("/look?at=/no/such/page&wide=412&line=38", "page01") == 200 && !page_kit_says("\"live\""));
    CHECK(test, page_kit_get("/look?at=/money&wide=412&line=38", "page02") == 200 && !page_kit_says("\"live\""));
}

static bool line_without_the_mark(void) {
    char *member = strstr(page_kit_reply, "\"live\":\"");
    char *end = member == NULL ? NULL : strstr(member, "\",");
    if (end == NULL) return false;
    end += 2;
    memmove(member, end, strlen(end) + 1u);
    return true;
}

static void t_without_the_port_the_answer_is_what_it_was(ctest_t *test) {
    CHECK(test, page_kit_start(line_blocks) && page_kit_club());
    CHECK(test, page_kit_get("/look?at=/bar&wide=412&line=38", "page02") == 200 && !page_kit_says("\"live\""));
    memcpy(line_kept, page_kit_reply, sizeof line_kept);
    CHECK(test, line_kit_start(&clubd_root_config, line_blocks));
    CHECK(test, page_kit_get("/look?at=/bar&wide=412&line=38", "page02") == 200 && line_without_the_mark());
    CHECK_EQ_STR(test, page_kit_reply, line_kept);
}

static void t_without_the_new_pages_there_is_no_line(ctest_t *test) {
    CHECK(test, line_kit_start(&clubd_root_config, ""));
    CHECK_EQ_U64(test, hostsim_said(&clubd_kit_sim, "--line-port needs a line handler in the application"), 1);
    CHECK(test, page_kit_get("/look?at=/&wide=412&line=38", "page01") == 200 && !page_kit_says("\"live\""));
}

CTEST_SUITE("page_line", {"a_page_says_its_mark_and_the_line_names_what_changed", t_a_page_says_its_mark_and_the_line_names_what_changed},
            {"minutes_that_pass_change_nothing", t_minutes_that_pass_change_nothing},
            {"a_right_that_is_taken_away_is_gone", t_a_right_that_is_taken_away_is_gone},
            {"a_person_who_leaves_loses_the_line", t_a_person_who_leaves_loses_the_line},
            {"after_a_start_every_page_is_looked_at_again_once", t_after_a_start_every_page_is_looked_at_again_once},
            {"a_file_with_a_damaged_end_ends_the_marks_until_it_is_sound_again", t_a_file_with_a_damaged_end_ends_the_marks_until_it_is_sound_again},
            {"an_address_with_a_try_or_of_no_page_has_no_mark", t_an_address_with_a_try_or_of_no_page_has_no_mark},
            {"without_the_port_the_answer_is_what_it_was", t_without_the_port_the_answer_is_what_it_was},
            {"without_the_new_pages_there_is_no_line", t_without_the_new_pages_there_is_no_line})
