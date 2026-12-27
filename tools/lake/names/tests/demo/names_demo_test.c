#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/app/demo_app.h"
#include "ctest/ctest.h"
#include "tools/lake/names/demo_ask_names.h"
#include "tools/lake/names/lakenames.h"
#include "tools/lake/names/lakenames_program.h"
#include "tools/lake/names/names_demo.h"
#include "tools/lake/names/tests/lakenames_kit.h"

enum { DEMO_SYSTEMS = 3, KIND_WORD_BYTES = 5 };

static lakenames_capture listing;

static const lakenames_request request = {
    &demo_served_application, names_demo_places, NAMES_DEMO_PLACES, lakenames_capture_write, &listing,
};

static void print_demo(ctest_t *test) {
    memset(&listing, 0, sizeof listing);
    CHECK_EQ_I64(test, lakenames_print(&request), LAKENAMES_OK);
    CHECK(test, listing.used < sizeof listing.text);
}

static const char *line_after(const char *line) {
    const char *end = strchr(line, '\n');
    return end == NULL ? line + strlen(line) : end + 1;
}

static uint32_t number_at(const char **text) {
    uint32_t value = 0;
    for (; **text >= '0' && **text <= '9'; (*text)++) value = value * 10u + (uint32_t)(**text - '0');
    (*text)++;
    return value;
}

static void t_every_scope_has_a_folder(ctest_t *test) {
    const ev_catalog *missing = lakenames_without_folder(&request);
    CHECK_EQ_STR(test, missing == NULL ? "" : missing->name, "");
}

static void t_an_application_without_a_table_is_printed(ctest_t *test) {
    CHECK_EQ_I64(test, lakenames_program_plain(&demo_served_application, "apps/demo/app"), 0);
}

static void t_every_entry_appears_once(ctest_t *test) {
    uint32_t counts[DEMO_SYSTEMS + 1] = {0};
    uint32_t before = 0;
    print_demo(test);
    for (const char *line = listing.text; *line != '\0'; line = line_after(line)) {
        const char *word = line + KIND_WORD_BYTES;
        uint32_t system;
        uint32_t place;
        if (strncmp(line, "kind\t", KIND_WORD_BYTES) != 0) continue;
        system = number_at(&word);
        place = system * 65536u + number_at(&word);
        CHECK(test, place > before);
        before = place;
        counts[system <= DEMO_SYSTEMS ? system : 0]++;
    }
    CHECK_EQ_U64(test, counts[0], 0);
    CHECK_EQ_U64(test, counts[1], 10);
    CHECK_EQ_U64(test, counts[2], 20);
    CHECK_EQ_U64(test, counts[3], 53);
}

static void t_the_first_line_names_the_application(ctest_t *test) {
    static const char line[] = "lakenames\t1\tdemo\n";
    print_demo(test);
    CHECK(test, strncmp(listing.text, line, sizeof line - 1) == 0);
}

static void t_the_ask_of_the_demo_is_as_written_down(ctest_t *test) {
    static char ask[512];
    const char *found;
    print_demo(test);
    CHECK(test, lakenames_demo_ask_len < sizeof ask);
    memcpy(ask, lakenames_demo_ask, lakenames_demo_ask_len < sizeof ask ? lakenames_demo_ask_len : 0);
    found = strstr(listing.text, line_after(ask));
    CHECK(test, found != NULL);
    CHECK(test, found != NULL && strstr(found + 1, line_after(ask)) == NULL);
}

CTEST_SUITE("names_demo",
            {"every_scope_has_a_folder", t_every_scope_has_a_folder},
            {"an_application_without_a_table_is_printed", t_an_application_without_a_table_is_printed},
            {"every_entry_appears_once", t_every_entry_appears_once},
            {"the_first_line_names_the_application", t_the_first_line_names_the_application},
            {"the_ask_of_the_demo_is_as_written_down", t_the_ask_of_the_demo_is_as_written_down})
