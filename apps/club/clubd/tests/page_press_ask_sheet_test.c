#include <string.h>

#include "apps/club/clubd/tests/page_press_ask_sheet_kit.h"
#include "ctest/ctest.h"

enum { SHEET_EVENT, SHEET_ALONE, SHEET_CORRECTION, SHEET_SWITCHED_OFF, SHEET_BY_HAND, SHEET_CASES };

typedef bool (*build_fn)(char out_id[POSTS_KIT_DIGITS + 1]);

typedef struct sheet_case {
    build_fn build;
    const char *head;
    const char *place;
    const char *tail;
} sheet_case;

typedef struct sheet_label {
    const char *row;
    const char *says;
} sheet_label;

static const char sheet_usual_place[] =
    "Goes to: Tg main, goes to the channel's main place, no place is set for brand 1 (chat ending in 7776), "
    "as a feed post (mark 9A5D)|Bot: the REAL bot|"
    "Destination: the same as for all 3 earlier approved posts on this channel.|";

static const char sheet_hand_place[] =
    "Goes to: Tg main, goes to the channel's main place, no place is set for brand 1 (chat ending in 7776), "
    "as a feed post (mark 9A5D)|Bot: none, a person posts it by hand|"
    "Destination: the same as for all 3 earlier approved posts on this channel.|";

static const char sheet_live_place[] =
    "Goes to: Tg main, changes the post that is live (mark 9A5D)|Bot: the REAL bot|"
    "Destination: the same as for all 4 earlier approved posts on this channel.|";

static bool build_event(char out_id[POSTS_KIT_DIGITS + 1]) {
    return clubd_sheet_kit_start() && sheet_kit_event(out_id);
}

static bool build_alone(char out_id[POSTS_KIT_DIGITS + 1]) {
    return clubd_sheet_kit_start() && sheet_kit_compose("alone", "A quiet word about Fridays.", out_id);
}

static bool build_correction(char out_id[POSTS_KIT_DIGITS + 1]) {
    return clubd_sheet_kit_start() && sheet_kit_live_correction(out_id);
}

static bool build_switched_off(char out_id[POSTS_KIT_DIGITS + 1]) {
    return clubd_sheet_kit_start() && sheet_kit_compose("off", "Cloakroom is free tonight.", out_id) &&
           sheet_kit_call("\"action\":\"switch_set\",\"channel\":1,\"enabled\":false,\"old_publisher_stopped\":true");
}

static bool build_by_hand(char out_id[POSTS_KIT_DIGITS + 1]) {
    return clubd_sheet_kit_start() &&
           sheet_kit_call("\"action\":\"channel_set\",\"channel\":1,\"mode\":2,\"enabled\":true,\"lang_count\":1,"
                          "\"name\":\"tg_main\"") &&
           sheet_kit_compose("hand", "Ask at the bar for the list.", out_id);
}

static const sheet_case sheet_cases[SHEET_CASES] = {
    [SHEET_EVENT] = {build_event, "Channel: tg_main|Event: Paper Lanterns|After your yes: it still has to be scheduled|", sheet_usual_place,
     "Paper Lanterns|Language: en|Version: 2|State: draft|"
     "Proposed: Sunday, 17 January 2027 at 10:30, when it is approved and then scheduled|"
     "Button: https://club.example/events/paper-lanterns-01-18/|Starts: Monday, 18 January 2027 at 21:30|"
     "Ends: Tuesday, 19 January 2027 at 01:30|Event date: 2027-01-18 21:30|Picture: poster (mark BED9)|"
     "Picture: wide (mark 19D3)|"},
    [SHEET_ALONE] = {build_alone, "Channel: tg_main|Event: (written by a person)|After your yes: it still has to be scheduled|",
     sheet_usual_place,
     "A quiet word about Fridays.|Language: en|Version: 1|State: draft|In the week: Simple follows the events from Wednesday, "
     "20 January 2027 to Tuesday, 26 January 2027 for this post, no others.|Button: none|Event date: 2027-01-20 10:25|Picture: none|"},
    [SHEET_CORRECTION] = {build_correction, "Channel: tg_main|Event: (written by a person)|After your yes: the change goes out by itself at once|"
     "Online now: this post is live. After the approval the message online changes to the text below; until the change has gone out, "
     "it stays as it is. If the text online is right, do not approve this one.|",
     sheet_live_place,
     "Doors open at ten.|Language: en|Version: 2|State: draft|In the week: Simple follows the events from Wednesday, "
     "20 January 2027 to Tuesday, 26 January 2027 for this post, no others.|Button: none|Event date: 2027-01-20 10:25|Picture: none|"},
    [SHEET_SWITCHED_OFF] = {build_switched_off,
     "Channel: tg_main|Event: (written by a person)|After your yes: nothing goes out while publishing is switched off; "
     "when it is switched on in time, it still has to be scheduled|", sheet_usual_place,
     "Cloakroom is free tonight.|Language: en|Version: 1|State: draft|In the week: Simple follows the events from Wednesday, "
     "20 January 2027 to Tuesday, 26 January 2027 for this post, no others.|Button: none|Event date: 2027-01-20 10:25|Picture: none|"},
    [SHEET_BY_HAND] = {build_by_hand,
     "Channel: tg_main|Event: (written by a person)|After your yes: it still has to be scheduled; this channel is not "
     "posted through its API, so somebody has to put it up there|", sheet_hand_place,
     "Ask at the bar for the list.|Language: en|Version: 1|State: draft|In the week: Simple follows the events from Wednesday, "
     "20 January 2027 to Tuesday, 26 January 2027 for this post, no others.|Button: none|Event date: 2027-01-20 10:25|Picture: none|"},
};

static const char *const sheet_left_out[] = {
    "post: ", "event: ", "channel: ", "text_blob: ", "written: ", "content_hash: ", "do: ", "images: ",
    "publications:", "pub ", "more_publications=", "cut: none"};

static const sheet_label sheet_labels[] = {
    {"channel_name: ", "Channel: "}, {"title: ", "Event: "},   {"after approve: ", "After your yes: "},
    {"online: ", "Online now: "},
    {"button: ", "Button: "},        {"starts: ", "Starts: "}, {"ends: ", "Ends: "},
    {"date: ", "Event date: "},      {"lang: ", "Language: "}, {"revision: ", "Version: "},
    {"state: ", "State: "},          {"needs: ", "Needs: "},   {"proposed: ", "Proposed: "},
    {"week: ", "In the week: "},
    {"place: ", ", "},               {"image: ", "|Picture: "}, {"images: ", "|Picture: "},
};

static char sheet_wanted[SHEET_KIT_SHOW_BYTES];

static bool sheet_want(const char *says, const char *value, const char *tail) {
    size_t used = 0;
    const char *const pieces[] = {says, value, tail};
    for (size_t index = 0; index < sizeof pieces / sizeof pieces[0]; index++) {
        size_t len = strlen(pieces[index]);
        if (len >= sizeof sheet_wanted - used) return false;
        memcpy(sheet_wanted + used, pieces[index], len);
        used += len;
    }
    sheet_wanted[used] = '\0';
    return true;
}

static void sheet_check_lines(ctest_t *test, const sheet_case *one) {
    CHECK(test, sheet_want(one->head, one->place, one->tail));
    CHECK_EQ_STR(test, sheet_kit_lines, sheet_wanted);
}

static bool sheet_is_left_out(const char *row) {
    if (strcmp(row, "images: none") == 0) return false;
    for (size_t index = 0; index < sizeof sheet_left_out / sizeof sheet_left_out[0]; index++) {
        if (strncmp(row, sheet_left_out[index], strlen(sheet_left_out[index])) == 0) return true;
    }
    return false;
}

static bool sheet_cut_step(char *row) {
    char *step = strstr(row, "refuse this one.");
    if (step != NULL) *step = '\0';
    return step != NULL;
}

static const char *sheet_tail_of(const sheet_label *label, bool is_cut) {
    if (strcmp(label->row, "image: ") == 0 || strcmp(label->row, "place: ") == 0) return " (mark ";
    return is_cut ? "do not approve this one.|" : "|";
}

static bool sheet_row_is_said(char *row) {
    const bool is_cut = sheet_cut_step(row);
    for (size_t index = 0; index < sizeof sheet_labels / sizeof sheet_labels[0]; index++) {
        const sheet_label *label = &sheet_labels[index];
        if (strncmp(row, label->row, strlen(label->row)) != 0) continue;
        char *value = row + strlen(label->row);
        bool is_picture = strcmp(label->row, "image: ") == 0;
        if (is_picture && strchr(value, ' ') != NULL) *strchr(value, ' ') = '\0';
        return sheet_want(label->says, value, sheet_tail_of(label, is_cut)) && strstr(sheet_kit_lines, sheet_wanted) != NULL;
    }
    return sheet_want("|", row, "|") && strstr(sheet_kit_lines, sheet_wanted) != NULL;
}

static uint32_t sheet_rows_lost(ctest_t *test) {
    char *row = sheet_kit_show;
    uint32_t lost = 0;
    for (char *end = strchr(row, '\n'); end != NULL; row = end + 1, end = strchr(row, '\n')) {
        *end = '\0';
        if (strcmp(row, "text:") == 0) {
            CHECK(test, sheet_want("|", end + 1, "|") && strstr(sheet_kit_lines, sheet_wanted) != NULL);
            return lost;
        }
        lost += sheet_is_left_out(row) || sheet_row_is_said(row) ? 0u : 1u;
    }
    CHECK(test, false);
    return lost;
}

static void sheet_check_never(ctest_t *test, const char *post) {
    static const char *const never[] = {"e1000000", "images.example", "-100999", "person 1"};
    CHECK(test, strstr(sheet_kit_lines, post) == NULL && strstr(sheet_kit_lines, sheet_kit_hash) == NULL);
    for (size_t word = 0; word < sizeof never / sizeof never[0]; word++) {
        CHECK(test, strstr(sheet_kit_lines, never[word]) == NULL);
    }
}

static void sheet_check(ctest_t *test, const sheet_case *one) {
    char post[POSTS_KIT_DIGITS + 1];
    CHECK(test, one->build(post) && sheet_kit_ask(post));
    sheet_check_lines(test, one);
    sheet_check_never(test, post);
    CHECK_EQ_U64(test, sheet_rows_lost(test), 0);
}

static void t_an_event_post(ctest_t *test) {
    sheet_check(test, &sheet_cases[SHEET_EVENT]);
}

static void t_a_post_without_an_event(ctest_t *test) {
    sheet_check(test, &sheet_cases[SHEET_ALONE]);
}

static void t_a_correction_of_a_live_post(ctest_t *test) {
    sheet_check(test, &sheet_cases[SHEET_CORRECTION]);
}

static void t_a_switched_off_channel(ctest_t *test) {
    sheet_check(test, &sheet_cases[SHEET_SWITCHED_OFF]);
}

static void t_a_channel_posted_by_hand(ctest_t *test) {
    sheet_check(test, &sheet_cases[SHEET_BY_HAND]);
}

CTEST_SUITE("clubd_page_press_ask_sheet", {"an_event_post", t_an_event_post},
            {"a_post_without_an_event", t_a_post_without_an_event},
            {"a_correction_of_a_live_post", t_a_correction_of_a_live_post},
            {"a_switched_off_channel", t_a_switched_off_channel},
            {"a_channel_posted_by_hand", t_a_channel_posted_by_hand})
