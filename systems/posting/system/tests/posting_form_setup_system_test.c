#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"
#include "systems/venue/people/catalog/people_catalog.h"

static const char FORM_SET_OWNER[] = "owner@venue-example.test";
static const char FORM_SET_FIELDS[] =
    "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"parts\":[\"title\",\"date\",\"short\"],"
    "\"date_style\":\"short\",\"lang_two\":\"bg\",\"image_max\":1,\"variants\":[\"square\",\"portrait\"]}";
static const char FORM_SET_WORDS[] =
    "title, short date, short text, no prices, English and Bulgarian, at most 1 picture, square before portrait";

static void form_setup_sys_owner(ctest_t *test) {
    static unsigned char room[256];
    people_added person = {.person = APPROVAL_KIT_PERSON, .name_bytes = 8u, .email_bytes = sizeof FORM_SET_OWNER - 1u};
    people_owners_seeded seed = {.count = 1u, .email_1_bytes = sizeof FORM_SET_OWNER - 1u};
    memcpy(room, &person, sizeof person);
    memcpy(room + sizeof person, "Invented", 8u);
    memcpy(room + sizeof person + 8u, FORM_SET_OWNER, sizeof FORM_SET_OWNER - 1u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_ADDED, room,
                                          (uint32_t)(sizeof person + 8u + sizeof FORM_SET_OWNER - 1u)), EVSTEP_DONE);
    memcpy(room, &seed, sizeof seed);
    memcpy(room + sizeof seed, FORM_SET_OWNER, sizeof FORM_SET_OWNER - 1u);
    CHECK_EQ_I64(test, posting_bench_routed(approval_kit_bench(), POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, room,
                                          (uint32_t)(sizeof seed + sizeof FORM_SET_OWNER - 1u)), EVSTEP_DONE);
}

static void form_setup_sys_open(ctest_t *test) {
    approval_kit_open(test, 1, 0);
    form_setup_sys_owner(test);
    CHECK_EQ_I64(test, e2e_set_route(approval_kit_bench(), 3, 1, "en"), EVSTEP_DONE);
    CHECK_EQ_I64(test, e2e_set_route(approval_kit_bench(), 4, 1, "bg"), EVSTEP_DONE);
}

static void form_setup_sys_shown(ctest_t *test, const char *section, const char *needle) {
    char args[48];
    (void)snprintf(args, sizeof args, "{\"section\":\"%s\"}", section);
    CHECK(test, approval_kit_tool(test, 9u, args));
    CHECK(test, approval_kit_says(needle));
}

static void form_setup_sys_shows_both(ctest_t *test) {
    char line[192];
    (void)snprintf(line, sizeof line, "    draft: %s\n", FORM_SET_WORDS);
    form_setup_sys_shown(test, "routes", line);
    CHECK(test, approval_kit_says("    draft: as before\n"));
    form_setup_sys_shown(test, "channels", "  picture prefix ch=1: as=jpeg/\n");
}

static void t_both_settings_are_set_shown_and_kept_over_a_restart(ctest_t *test) {
    char reply[192];
    form_setup_sys_open(test);
    CHECK(test, approval_kit_tool(test, 18u, FORM_SET_FIELDS));
    (void)snprintf(reply, sizeof reply, "Drafts for route 3: %s.\n", FORM_SET_WORDS);
    CHECK_EQ_STR(test, approval_kit_reply(), reply);
    CHECK(test, approval_kit_tool(test, 18u, "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"as=jpeg/\"}"));
    form_setup_sys_shows_both(test);
    approval_kit_restart(test);
    form_setup_sys_shows_both(test);
}

static void t_a_star_is_set_by_an_owner_shown_and_kept(ctest_t *test) {
    form_setup_sys_open(test);
    CHECK(test, approval_kit_tool(test, 18u, "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"jpeg/*.jpeg\"}"));
    CHECK(test, !approval_kit_tool(test, 18u, "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"jpeg/*/\"}"));
    CHECK(test, approval_kit_says("such as jpeg/*.jpeg"));
    form_setup_sys_shown(test, "channels", "  picture prefix ch=1: jpeg/*.jpeg\n");
    approval_kit_restart(test);
    form_setup_sys_shown(test, "channels", "  picture prefix ch=1: jpeg/*.jpeg\n");
}

static void t_a_removed_form_and_a_cleared_prefix_show_as_before(ctest_t *test) {
    form_setup_sys_open(test);
    CHECK(test, approval_kit_tool(test, 18u, FORM_SET_FIELDS));
    CHECK(test, approval_kit_tool(test, 18u, "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"as=jpeg/\"}"));
    CHECK(test, approval_kit_tool(test, 18u, "{\"kind\":\"route_form\",\"route_id\":3,\"channel\":1,\"enabled\":false}"));
    CHECK(test, approval_kit_tool(test, 18u, "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"\"}"));
    form_setup_sys_shown(test, "routes", "    draft: as before\n");
    CHECK(test, !approval_kit_says("English and Bulgarian"));
    form_setup_sys_shown(test, "channels", "channels:\n");
    CHECK(test, !approval_kit_says("picture prefix"));
}

CTEST_SUITE("posting_form_setup_system",
            {"both_settings_are_set_shown_and_kept_over_a_restart", t_both_settings_are_set_shown_and_kept_over_a_restart},
            {"a_star_is_set_by_an_owner_shown_and_kept", t_a_star_is_set_by_an_owner_shown_and_kept},
            {"a_removed_form_and_a_cleared_prefix_show_as_before", t_a_removed_form_and_a_cleared_prefix_show_as_before})
