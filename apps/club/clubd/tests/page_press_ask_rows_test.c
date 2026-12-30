#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/press_ask/src/press_ask_internal.h"
#include "apps/club/clubd/tests/page_press_ask_sheet_kit.h"
#include "ctest/ctest.h"

enum { KINDS_SHOWN_BYTES = 1024, KINDS_DAY_S = 86400, KINDS_SOON_S = 600 };

typedef struct kinds_case {
    const char *row;
    const char *words;
    const char *shown;
} kinds_case;

static const char kinds_settle[] = "Something about this post has to be settled first. Look at the post.";
static const char kinds_online[] = "An earlier text of this post is online, or may still be. Look at the post.";

static const kinds_case kinds_shown[] = {
    {"online: the post was withdrawn and its message is being taken down. What you approve now goes out as a new post.", NULL, NULL},
    {"online: this post was withdrawn and is wanted again since the text approved on 16 January 2027 at 10:30. To take it down after all, call "
     "withdraw.", NULL, "online: this post was withdrawn and is wanted again since the text approved on 16 January 2027 at 10:30."},
    {"online: this post was to be taken down and is wanted again since the text approved on 16 January 2027 at 10:30. To take it down after "
     "all, call withdraw.", NULL,
     "online: this post was to be taken down and is wanted again since the text approved on 16 January 2027 at 10:30."},
    {"online: this post is live. After the approval the message online changes to the text below; until the change has gone out, it stays as "
     "it is. If the text online is right, refuse this one. Changed since then: the event was moved. If the text online names the old time, "
     "it is wrong now.", NULL,
     "online: this post is live. After the approval the message online changes to the text below; until the change has gone out, it stays as "
     "it is. If the text online is right, do not approve this one. Changed since then: the event was moved. If the text online names the old "
     "time, it is wrong now."},
    {"online: this post is live. After the approval the message online changes to the text below; until the change has gone out, it stays as "
     "it is. If the text online is right, do not approve this one.", NULL, NULL},
    {"online: this post is live. After the approval the message online changes to the text below; the change goes out by itself at once. If "
     "the text online is right, refuse this one. The text below is not online. It waits for a new yes: if it is right, approve it again; if it "
     "is wrong, call edit, then approve.", NULL,
     "online: this post is live. After the approval the message online changes to the text below; the change goes out by itself at once. If "
     "the text online is right, do not approve this one. The text below is not online. It waits for a new yes."},
    {"not sent: after this post was approved, an event that it follows was changed. To post it after all, approve it again; `schedule` is not "
     "needed.", NULL, "not sent: after this post was approved, an event that it follows was changed."},
    {"not sent: after this post was approved, an event that it follows was changed. To post it after all, approve it again; every day left before "
     "the event is a quiet day.", NULL,
     "not sent: after this post was approved, an event that it follows was changed. Every day left before the event is a quiet day."},
    {"plan lost, it was planned for 2027-01-17 10:30: a rule of the plan changed after the approval.", NULL, NULL},
    {"plan lost, it was planned for 2027-01-17 10:30: a person writes a new text.", NULL, NULL},
    {"hidden: the event is hidden in the calendar, but this post is still online. To take it down, call withdraw.", NULL,
     "hidden: the event is hidden in the calendar, but this post is still online."},
    {"proposed: no free time is left before the start; after the approval, call schedule with at \"now\"", NULL,
     "proposed: no free time is left before the start"},
    {"picture: stays as it is online: this channel cannot change the picture of a live post. The pictures named below are not sent. To "
     "replace the picture too, withdraw the post and send it as a new one.", NULL,
     "picture: stays as it is online: this channel cannot change the picture of a live post. The pictures named below are not sent."},
    {"picture: stays as it is online: this channel cannot change it. To replace the picture too, write a new post with compose.", NULL,
     "picture: stays as it is online: this channel cannot change it."},
    {"place: is not sent until it is certain that the old post is gone", NULL, NULL},
    {"week: Last call party: was Friday at 22:00, now cancelled; To refuse: now called `Withdraw`", NULL, NULL},
    {"week: Red Thread: on Friday at 22:00, not watched any more: look at it in the calendar", NULL,
     "week: Red Thread: on Friday at 22:00, not watched any more"},
    {"week: Simple follows the events from Wednesday, 20 January 2027 to Tuesday, 26 January 2027 for this post, no others.", NULL, NULL},
    {"week: Simple follows the events from Wednesday, 20 January 2027 to Tuesday, 26 January 2027 for this post, no others. "
     "It is planned for after these days: read its text again before it goes.", NULL,
     "week: Simple follows the events from Wednesday, 20 January 2027 to Tuesday, 26 January 2027 for this post, no others. "
     "It is planned for after these days."},
    {"after approve: nothing goes out while the old message of this post may still be online, `alerts` says what to do, and while no place is "
     "set for this post, `route_ids_set` sets one; when all of this has changed in time, it still has to be scheduled", NULL,
     "after approve: nothing goes out while the old message of this post may still be online, and while no place is set for this post; when all "
     "of this has changed in time, it still has to be scheduled"},
};

static const kinds_case kinds_closed[] = {
    {"online: this post is live and stays online as it is. Changed since then: after this post was approved, an event that it follows was changed. "
     "The text below is not online. To correct it, change it by hand in the channel.", kinds_online, NULL},
    {"not sent: after this post was approved, an event that it follows was changed. Then approve it.", kinds_settle, NULL},
    {"online: this post is live and stays online as it is, also after the approval.", kinds_online, NULL},
    {"online: this post was withdrawn and its message is still online.", kinds_online, NULL},
    {"online: this post is live. After the approval the message online changes to the text below; call withdraw. If the text online is right, "
     "refuse this one.", kinds_online, NULL},
    {"online: this post is live. After the approval the message online changes to the text below; it stays. Changed since then: the event was "
     "cancelled. Now withdraw this post, which takes it down.", kinds_online, NULL},
    {"refused: still online, to be deleted there by hand: the channel refused to delete it action=resolve", kinds_settle, NULL},
    {"refused: the channel refused to change it: the old text is still online, unless the message is gone action=show", kinds_settle, NULL},
    {"hidden: the event is hidden in the calendar, but this post is still online. To take it down, delete it there by hand, then call withdraw "
     "and do what its answer says.", kinds_settle, NULL},
    {"after approve: nothing, `approve` refuses this post now: it is over", kinds_settle, NULL},
    {"after approve: nothing goes out while this channel is stopped, `alerts` says how to go on", kinds_settle, NULL},
    {"place: is not decided yet, settle the post that is online first", kinds_settle, NULL},
    {"plan lost, it was planned for 2027-01-17 10:30: something. Look first at it, then reject it.", kinds_settle, NULL},
    {"plan lost, it was planned for 2027-01-17 10:30: the button has no usable address. Check the event's page name.", kinds_settle, NULL},
    {"plan lost, it was planned for 2027-01-17 10:30: the event is not published in the calendar. Publish it there first.", kinds_settle, NULL},
    {"picture: the format of a picture could not be judged, because its address has no known ending. Open it and look before you approve.",
     "Look at the picture with Claude first.", NULL},
    {"something new: 1", kinds_settle, NULL},
};

static char kinds_text[KINDS_SHOWN_BYTES];
static char kinds_post[POSTS_KIT_DIGITS + 1];

static const char *kinds_joined(const char *row) {
    press_ask_piece piece;
    size_t place = 0;
    size_t used = 0;
    while (press_ask_next_piece(core_str_from_cstr(row), &place, &piece)) {
        const int written = snprintf(kinds_text + used, sizeof kinds_text - used, "%.*s%s", (int)piece.words.len, piece.words.ptr, piece.instead);
        if (written < 0 || (size_t)written >= sizeof kinds_text - used) return "";
        used += (size_t)written;
    }
    return kinds_text;
}

static const char *kinds_words(const char *row) {
    const char *words = press_ask_step_words(core_str_from_cstr(row));
    return words == NULL ? "" : words;
}

static void t_what_is_so_is_shown_without_the_step(ctest_t *test) {
    for (size_t index = 0; index < sizeof kinds_shown / sizeof kinds_shown[0]; index++) {
        const kinds_case *one = &kinds_shown[index];
        CHECK_EQ_STR(test, kinds_words(one->row), "");
        CHECK_EQ_STR(test, kinds_joined(one->row), one->shown != NULL ? one->shown : one->row);
    }
}

static void t_what_has_to_be_settled_opens_no_question(ctest_t *test) {
    for (size_t index = 0; index < sizeof kinds_closed / sizeof kinds_closed[0]; index++) {
        CHECK_EQ_STR(test, kinds_words(kinds_closed[index].row), kinds_closed[index].words);
    }
}

static bool kinds_move(const char *from, const char *other) {
    sheet_kit_feed_now.from = from;
    sheet_kit_feed_now.other = other;
    return keys_kit_call("caller01", "sync", "\"action\":\"run\"") && sheet_kit_run(SHEET_KIT_HOUR_MS);
}

static bool kinds_plan(int64_t after_s) {
    char more[64];
    const int written = snprintf(more, sizeof more, ",\"due_utc\":%lld", (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000 + after_s));
    if (written <= 0 || (size_t)written >= sizeof more) return false;
    return sheet_kit_approve(kinds_post) && sheet_kit_on_post("schedule", kinds_post, more);
}

static bool kinds_edit(const char *more) {
    return sheet_kit_on_post("edit", kinds_post, more);
}

static bool kinds_channel(const char *flags) {
    static char words[SHEET_KIT_ARGS_BYTES];
    const int written = snprintf(words, sizeof words,
                                 "\"action\":\"channel_desc_set\",\"channel\":1,\"mode\":1,\"outcome_class\":2,\"service\":1,\"enabled\":true,"
                                 "\"text_max_chars\":8192,\"image_rule\":1,\"flags\":%s,\"langs\":[\"en\"],\"name\":\"tg_main\"", flags);
    return written > 0 && (size_t)written < sizeof words && sheet_kit_call(words) && sheet_kit_switch_on();
}

static bool kinds_live_event(void) {
    if (!clubd_sheet_kit_start() || !sheet_kit_event(kinds_post) || !kinds_channel("3")) return false;
    if (!kinds_edit(",\"text\":\"Lanterns at nine.\",\"images\":[]") || !kinds_plan(KINDS_SOON_S)) return false;
    return sheet_kit_run(SHEET_KIT_HOUR_MS) && kinds_edit(",\"text\":\"Lanterns at ten.\"");
}

static void t_the_event_of_a_live_post_moved(ctest_t *test) {
    const bool is_live = kinds_live_event();
    CHECK_EQ_STR(test, is_live ? "" : keys_kit_reply, "");
    CHECK(test, kinds_move("T19:30", "T20:30") && !sheet_kit_ask(kinds_post));
    CHECK(test, strstr(page_kit_reply, "This post cannot be approved as it is now.") != NULL);
    CHECK(test, kinds_edit(",\"text\":\"Lanterns at eleven.\"") && sheet_kit_ask(kinds_post));
    CHECK(test, strstr(sheet_kit_lines, "|After your yes: the change goes out by itself at once|") != NULL);
    CHECK(test, strstr(sheet_kit_lines, " If the text online is right, do not approve this one.|") != NULL);
}

static void t_a_lost_plan_is_said(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_event(kinds_post) && kinds_plan(KINDS_DAY_S) && kinds_move("T19:30", "T20:30"));
    CHECK(test, kinds_edit(",\"text\":\"Lanterns at ten.\"") && sheet_kit_ask(kinds_post));
    CHECK(test, strstr(sheet_kit_lines, "|Plan lost, it was planned for ") != NULL);
}

static void t_a_message_on_its_way_down_is_said(ctest_t *test) {
    static const char off[] = "\"action\":\"switch_set\",\"channel\":1,\"enabled\":false,\"old_publisher_stopped\":true";
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_live_correction(kinds_post) && sheet_kit_call(off));
    CHECK(test, sheet_kit_on_post("withdraw", kinds_post, ""));
    CHECK(test, kinds_edit(",\"text\":\"Doors open at eleven.\""));
    CHECK(test, sheet_kit_ask(kinds_post));
    CHECK(test, strstr(sheet_kit_lines, "being taken down. What you approve now goes out as a new post.|") != NULL);
}

static bool kinds_is_offered(const char *words) {
    return strstr(sheet_kit_show, words) != NULL && strstr(sheet_kit_lines, "call ") == NULL && strstr(sheet_kit_lines, "approve it again") == NULL;
}

static void t_a_held_post_can_be_approved_again(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_event(kinds_post) && sheet_kit_compose("held", "Lanterns at seven.", kinds_post));
    CHECK(test, kinds_plan(KINDS_DAY_S) && kinds_move("T19:30", "T20:30") && sheet_kit_ask(kinds_post));
    CHECK(test, kinds_is_offered("To post it after all, approve it again, then call schedule."));
    CHECK(test, strstr(sheet_kit_lines, "|In the week: Simple follows the events from Wednesday, 20 January 2027 to ") != NULL);
    CHECK(test, strstr(sheet_kit_lines, "|Not sent: after this post was approved, an event that it follows was changed.|") != NULL);
}

static void t_a_held_correction_can_be_approved_again(ctest_t *test) {
    static const char off[] = "\"action\":\"switch_set\",\"channel\":1,\"enabled\":false,\"old_publisher_stopped\":true";
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_live_correction(kinds_post) && sheet_kit_call(off) && sheet_kit_approve(kinds_post));
    CHECK(test, kinds_move("T19:30", "T20:30") && sheet_kit_ask(kinds_post));
    CHECK(test, kinds_is_offered("It waits for a new yes: if it is right, approve it again; if it is wrong, call edit, then approve."));
    CHECK(test, strstr(sheet_kit_lines, "The text below is not online. It waits for a new yes.|") != NULL);
}

static bool kinds_wanted_again(void) {
    if (!clubd_sheet_kit_start() || !sheet_kit_live_correction(kinds_post) || !kinds_channel("1")) return false;
    if (!sheet_kit_on_post("withdraw", kinds_post, "") || !kinds_edit(",\"text\":\"Doors open at eleven.\"")) return false;
    return sheet_kit_approve(kinds_post) && sheet_kit_run(SHEET_KIT_HOUR_MS) && kinds_edit(",\"text\":\"Doors open at twelve.\"");
}

static void t_a_post_wanted_again_is_said(ctest_t *test) {
    CHECK(test, kinds_wanted_again() && sheet_kit_ask(kinds_post));
    CHECK(test, strstr(sheet_kit_lines, " is wanted again since the text approved on ") != NULL);
    CHECK(test, strstr(sheet_kit_lines, "call withdraw") == NULL);
}

static void t_a_late_post_says_that_no_time_is_left(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_event(kinds_post) && kinds_move("01-18T19:30", "01-15T14:30"));
    CHECK(test, sheet_kit_ask(kinds_post));
    CHECK(test, strstr(sheet_kit_lines, "|Proposed: no free time is left before the start|") != NULL);
}

CTEST_SUITE("clubd_page_press_ask_rows", {"what_is_so_is_shown_without_the_step", t_what_is_so_is_shown_without_the_step},
            {"what_has_to_be_settled_opens_no_question", t_what_has_to_be_settled_opens_no_question},
            {"the_event_of_a_live_post_moved", t_the_event_of_a_live_post_moved}, {"a_lost_plan_is_said", t_a_lost_plan_is_said},
            {"a_message_on_its_way_down_is_said", t_a_message_on_its_way_down_is_said},
            {"a_held_post_can_be_approved_again", t_a_held_post_can_be_approved_again},
            {"a_held_correction_can_be_approved_again", t_a_held_correction_can_be_approved_again},
            {"a_post_wanted_again_is_said", t_a_post_wanted_again_is_said},
            {"a_late_post_says_that_no_time_is_left", t_a_late_post_says_that_no_time_is_left})
