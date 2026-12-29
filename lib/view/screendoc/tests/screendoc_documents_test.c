#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/channels_json.h"
#include "lib/view/screendoc/door_json.h"
#include "lib/view/screendoc/mynights_json.h"
#include "lib/view/screendoc/today_json.h"
#include "lib/view/screendoc/week_json.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

typedef struct documents_case {
    const char *old;
    const char *fresh;
    const char *said;
} documents_case;

static const char *documents_today(void) {
    return (const char *)today_json;
}

static void t_the_four_screens_of_the_design_pass(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_kit_reasons(documents_today(), "today"), "");
    CHECK_EQ_U64(test, screendoc_kit_read()->part_count, 65);
    CHECK_EQ_U64(test, screendoc_kit_read()->source_count, 4);
    CHECK_EQ_STR(test, screendoc_kit_reasons((const char *)week_json, "week"), "");
    CHECK_EQ_STR(test, screendoc_kit_reasons((const char *)channels_json, "channels"), "");
    CHECK_EQ_STR(test, screendoc_kit_reasons((const char *)mynights_json, "mynights"), "");
    CHECK(test, core_str_eq(screendoc_kit_read()->title, core_str_from_cstr("My nights")));
    CHECK(test, core_str_eq(screendoc_kit_read()->icon, core_str_from_cstr("star")));
}

static void t_a_screen_of_a_closed_read_is_refused_with_its_reason(ctest_t *test) {
    const char *said = screendoc_kit_reasons((const char *)door_json, "door");
    CHECK(test, screendoc_kit_holds(said, "source guests, read: \"bookings.list\" cannot be used: nobody decided yet who may see this.\n"));
}

static const documents_case documents_wrong[] = {
    {"\"url\":{\"@path\":\"picture\"}", "\"url\":\"https://evil.example/p.png\"", "part post_image, url: a picture comes only from the data"},
    {"\"url\":{\"@path\":\"picture\"}", "\"url\":{\"@call\":\"formatString\",\"args\":{\"value\":\"https://evil.example/${post}\"}}",
     "part post_image, url: a picture comes only from the data"},
    {"\"url\":{\"@path\":\"picture\"}", "\"url\":{\"@path\":\"picture_words\"}", "part post_image, url: this column is no picture."},
    {"{\"surfaceId\"", "{\"dataModel\":{\"x\":\"https://evil.example\"},\"surfaceId\"", "screen: \"dataModel\" is not known. Possible: surfaceId, "},
    {"{\"id\":\"alerts_calm_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\"",
     "{\"id\":\"alerts_calm_t\",\"component\":\"TextField\",\"variant\":\"obscured\",\"label\":\"Key\",\"value\"",
     "part alerts_calm_t, variant: is chosen by name in the screen, never taken from the data. Possible: shortText, longText, number."},
    {"{\"id\":\"alerts_calm_t\",\"component\":\"Text\"", "{\"id\":\"alerts_calm_t\",\"component\":\"Slider\"",
     "part alerts_calm_t: \"Slider\" cannot be used. Possible parts: Text, Image, "},
    {"{\"id\":\"post\",\"component\":\"Card\"", "{\"id\":\"post\",\"component\":\"Dialog\"", "part post: \"Dialog\" cannot be used."},
    {"\"context\":{\"post\":{\"@path\":\"post\"}", "\"context\":{\"post\":\"b2\"",
     "part post_look, post: its value must come from the data, from the column \"post\"."},
    {"\"context\":{\"post\":{\"@path\":\"post\"}", "\"context\":{\"post\":{\"@path\":\"words\"}",
     "part post_look, post: must be the column \"post\" of the row, no other."},
    {"\"context\":{\"post\":{\"@path\":\"post\"}", "\"context\":{\"post\":{\"@path\":\"content_hash\"}",
     "part post_look, post: must be the column \"post\" of the row, no other."},
    {"\"shifts\",\"nights\"]},", "\"shifts\",\"nights\",\"_yes\"]},{\"id\":\"_yes\",\"component\":\"Divider\"},",
     "part _yes: needs an id of at most 48 small letters, digits and _, a letter first."},
    {"\"name\":\"desk.approve\"", "\"name\":\"desk.aprove\"",
     "part post_look, action: \"desk.aprove\" is not an action a button can start. Close to it: desk.approve.\n"},
    {"\"action\":{\"event\":{\"name\":\"desk.approve\"", "\"action\":{\"functionCall\":{\"@call\":\"openUrl\"},\"event\":{\"name\":\"desk.approve\"",
     "part post_look, action: \"functionCall\" is not known. Possible: event."},
    {"[\"alert_top\",\"alert_why\",\"alert_steps\"]", "[\"alert_top\",\"alert_why\",\"alert_steps\",\"alerts\"]",
     "part alert_b, children: \"alerts\" already stands somewhere else. A part has one place."},
    {"{\"id\":\"post_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}",
     "{\"id\":\"post_title\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"name\"}}",
     "part post_title, text: the row has no \"name\". It has: post, content_hash, channel, channel_name, title, beginning, goes_out, id, pictures, "},
};

static void t_every_wrong_document_is_told_what_to_write(ctest_t *test) {
    for (size_t index = 0; index < sizeof documents_wrong / sizeof *documents_wrong; index++) {
        const documents_case *one = &documents_wrong[index];
        const char *document = screendoc_kit_edited(documents_today(), (screendoc_kit_edit){.old = one->old, .fresh = one->fresh});
        const char *said = screendoc_kit_reasons(document, "today");
        CHECK(test, screendoc_kit_holds(said, one->said));
        if (!screendoc_kit_holds(said, one->said)) CHECK_EQ_STR(test, said, one->said);
    }
}

static void t_moving_and_hiding_are_small_changes_that_pass(ctest_t *test) {
    screendoc_kit_edit move = {"[\"alerts_may\",\"waiting_may\",\"shifts\",\"nights\"]", "[\"waiting_may\",\"alerts_may\",\"nights\",\"shifts\"]"};
    screendoc_kit_edit hide = {"{\"read\":\"desk.status\"}", "{\"read\":\"desk.status\",\"hide\":{\"channel\":[\"2\"]}}"};
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_edited(documents_today(), move), "today"), "");
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_edited((const char *)channels_json, hide), "channels"), "");
}

static bool documents_exact(const char *document) {
    static const char open[] = "\"context\":{", path[] = "{\"@path\":\"";
    static const char *const exact[] = {"post\"", "content_hash\"", "step\"", "channel\"", "enabled\""};
    for (const char *place = strstr(document, open); place != NULL; place = strstr(place + 1, open)) {
        const char *end = strstr(place, "}}}");
        for (const char *value = strstr(place, path); end != NULL && value != NULL && value < end; value = strstr(value + 1, path)) {
            bool found = false;
            for (size_t index = 0; index < sizeof exact / sizeof *exact; index++) {
                found = found || strncmp(value + sizeof path - 1, exact[index], strlen(exact[index])) == 0;
            }
            if (!found) return false;
        }
    }
    return true;
}

static void t_a_button_carries_only_what_does_not_change_by_itself(ctest_t *test) {
    const char *counted = "\"context\":{\"post\":{\"@path\":\"goes_out\"}}}";
    CHECK(test, documents_exact(documents_today()));
    CHECK(test, documents_exact((const char *)week_json));
    CHECK(test, documents_exact((const char *)channels_json));
    CHECK(test, documents_exact((const char *)mynights_json));
    CHECK(test, documents_exact((const char *)door_json));
    CHECK(test, !documents_exact(counted));
}

CTEST_SUITE("screendoc_documents", {"the_four_screens_of_the_design_pass", t_the_four_screens_of_the_design_pass},
            {"a_screen_of_a_closed_read_is_refused_with_its_reason", t_a_screen_of_a_closed_read_is_refused_with_its_reason},
            {"every_wrong_document_is_told_what_to_write", t_every_wrong_document_is_told_what_to_write},
            {"a_button_carries_only_what_does_not_change_by_itself", t_a_button_carries_only_what_does_not_change_by_itself},
            {"moving_and_hiding_are_small_changes_that_pass", t_moving_and_hiding_are_small_changes_that_pass})
