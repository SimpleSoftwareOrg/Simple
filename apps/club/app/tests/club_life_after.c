#include "apps/club/app/tests/club_life_after.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"

enum { AFTER_SETTLE_S = 300, AFTER_LONG_S = 2700, AFTER_STEPS = 5, AFTER_ALERTS = 4, AFTER_JUST_SENT_S = 125 };

static const char after_first_text[] = "Person wrote Band 02";
static const char after_last_text[] = "Last word Band 02";
static const char *after_text;
static bool after_was_refused;

static bool after_live(void) {
    return club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(AFTER_SETTLE_S) &&
           club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 1u && club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live");
}

static bool after_corrected(void) {
    if (!after_live() || !club_life_twins_move(CLUB_LIFE_THIS_WEEK)) return false;
    if (!club_life_twins_edit(CLUB_LIFE_THIS_WEEK, after_first_text) || !club_life_pass(AFTER_SETTLE_S)) return false;
    after_text = after_first_text;
    return club_life_twins_text(after_first_text) == 1u;
}

static void after_lose_the_answer(void) {
    club_life_telegram.side = CLUB_LIFE_SIDE_LOST;
    club_life_google.lose_posts = 1;
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.lose_posts = 1;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
}

static bool after_unclear(void) {
    after_lose_the_answer();
    if (!club_life_twins_plan(CLUB_LIFE_THIS_WEEK) || !club_life_pass(AFTER_LONG_S)) return false;
    club_life_twins_well();
    return club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 1u && club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=waits_person");
}

static bool after_withdraw(void) {
    char post[CLUB_LIFE_POST_CHARS];
    return club_life_twins_id(CLUB_LIFE_THIS_WEEK, post) && club_life_withdraw(post);
}

static bool after_deleting(void) {
    if (!after_live()) return false;
    club_life_telegram.side = CLUB_LIFE_SIDE_LOST_BEFORE;
    club_life_google.not_reached = 1;
    club_life_facebook.not_reached = 1;
    if (!after_withdraw() || !club_life_pass(CLUB_LIFE_TWINS_MINUTE_S / 6u)) return false;
    club_life_twins_well();
    return club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 1u;
}

static void after_lose_the_change(void) {
    club_life_telegram.side = CLUB_LIFE_SIDE_LOST;
    club_life_google.lose_changes = 1;
    club_life_facebook.lose_changes = 1;
}

static bool after_edit_lost(void) {
    if (!after_live() || !club_life_twins_move(CLUB_LIFE_THIS_WEEK)) return false;
    after_lose_the_change();
    if (!club_life_twins_edit(CLUB_LIFE_THIS_WEEK, after_first_text) || !club_life_pass(AFTER_LONG_S)) return false;
    club_life_twins_well();
    after_text = after_first_text;
    return club_life_twins_text(after_first_text) == 1u;
}

static bool after_delete_lost(void) {
    if (!after_live()) return false;
    after_lose_the_change();
    if (!after_withdraw() || !club_life_pass(CLUB_LIFE_TWINS_MINUTE_S / 6u)) return false;
    club_life_twins_well();
    return club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 0u;
}

static bool after_overtaken(bool (*change)(uint32_t number)) {
    club_life_google.lose_posts = 1;
    club_life_google.late_looks = 1;
    club_life_facebook.lose_posts = 1;
    club_life_facebook.late_looks = 1;
    if (!club_life_twins_plan(CLUB_LIFE_THIS_WEEK) || !club_life_pass(AFTER_JUST_SENT_S)) return false;
    if (club_life_twins_online(CLUB_LIFE_THIS_WEEK) != 1u || club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live")) return false;
    return change(CLUB_LIFE_THIS_WEEK) && club_life_pass(AFTER_LONG_S);
}

static bool after_bring(club_life_after_state state) {
    if (state == CLUB_LIFE_AFTER_CORRECTED) return after_corrected();
    if (state == CLUB_LIFE_AFTER_UNCLEAR) return after_unclear();
    if (state == CLUB_LIFE_AFTER_DELETING) return after_deleting();
    if (state == CLUB_LIFE_AFTER_OVERTAKEN) return after_overtaken(club_life_twins_move);
    if (state == CLUB_LIFE_AFTER_RENAMED) return after_overtaken(club_life_twins_rename);
    if (state == CLUB_LIFE_AFTER_EDIT_LOST) return after_edit_lost();
    if (state == CLUB_LIFE_AFTER_DELETE_LOST) return after_delete_lost();
    return after_live();
}

static bool after_the_named_way(void) {
    bool named = strstr(club_life_reply(), "this post is live. To correct it, call withdraw") != NULL;
    if (!named || !club_life_twins_again(CLUB_LIFE_THIS_WEEK, after_last_text)) {
        (void)fprintf(stderr, "no way named, or it fails: %.300s\n", club_life_reply());
        return false;
    }
    after_text = after_last_text;
    return true;
}

static bool after_edit(club_life_after_state state) {
    if (!club_life_twins_edit(CLUB_LIFE_THIS_WEEK, after_last_text)) {
        (void)fprintf(stderr, "edit refused: %.300s\n", club_life_reply());
        after_was_refused = true;
        if (state == CLUB_LIFE_AFTER_UNCLEAR) return strstr(club_life_reply(), "call resolve with pub_id=") != NULL;
        if (state == CLUB_LIFE_AFTER_LIVE || state == CLUB_LIFE_AFTER_CORRECTED) return after_the_named_way();
        return state != CLUB_LIFE_AFTER_DELETING;
    }
    if (state == CLUB_LIFE_AFTER_UNCLEAR) return false;
    after_text = after_last_text;
    return (state != CLUB_LIFE_AFTER_DELETING && state != CLUB_LIFE_AFTER_DELETE_LOST) || club_life_twins_now(CLUB_LIFE_THIS_WEEK);
}

static bool after_moved_withdrawn(void) {
    if (!club_life_twins_move(CLUB_LIFE_THIS_WEEK) || !after_withdraw()) return false;
    after_text = NULL;
    return true;
}

static bool after_do(const club_life_after_case *story) {
    if (story->act == CLUB_LIFE_AFTER_MOVED_WITHDRAWN) return after_moved_withdrawn();
    if (story->act == CLUB_LIFE_AFTER_MOVED) return club_life_twins_move(CLUB_LIFE_THIS_WEEK);
    if (story->act == CLUB_LIFE_AFTER_CANCELLED) return club_life_twins_cancel(CLUB_LIFE_THIS_WEEK);
    if (story->act == CLUB_LIFE_AFTER_EDIT) return after_edit(story->state);
    if (story->act == CLUB_LIFE_AFTER_WITHDRAW) {
        if (!after_withdraw()) return story->state == CLUB_LIFE_AFTER_DELETING || story->state == CLUB_LIFE_AFTER_DELETE_LOST;
        after_text = NULL;
        return true;
    }
    if (story->act == CLUB_LIFE_AFTER_RESTART) return club_life_twins_restart();
    return club_life_pass(CLUB_LIFE_HOUR_S);
}

static bool after_is_known(const club_life_after_case *story) {
    if (club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 0u || club_life_advice_names(CLUB_LIFE_THIS_WEEK)) return true;
    return story->online > 0u && club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live");
}

static bool after_text_is_kept(void) {
    char post[CLUB_LIFE_POST_CHARS];
    if (after_text == NULL) return true;
    if (club_life_twins_text(after_text) > 0u) return true;
    if (club_life_advice_names(CLUB_LIFE_THIS_WEEK)) return true;
    if (!club_life_twins_show(CLUB_LIFE_THIS_WEEK, after_text) || !club_life_twins_id(CLUB_LIFE_THIS_WEEK, post)) return false;
    return club_life_told("\"action\":\"waiting\"", post);
}

static uint32_t after_expected(const club_life_after_case *story) {
    return story->state == CLUB_LIFE_AFTER_DELETE_LOST && after_was_refused ? 0u : story->online;
}

static uint32_t after_judge(const club_life_after_case *story) {
    uint32_t faults = 0;
    if (!club_life_advice_only(story->alerts, AFTER_ALERTS)) faults |= CLUB_LIFE_AFTER_OTHER_ALERT;
    if (!after_is_known(story)) faults |= CLUB_LIFE_AFTER_UNKNOWN_MESSAGE;
    if (story->act != CLUB_LIFE_AFTER_CANCELLED && !after_text_is_kept()) faults |= CLUB_LIFE_AFTER_TEXT_LOST;
    return faults;
}

static bool after_is_told(const club_life_after_case *story) {
    bool looks = story->act == CLUB_LIFE_AFTER_LOOK || story->act == CLUB_LIFE_AFTER_RESTART;
    bool overtaken = story->state == CLUB_LIFE_AFTER_OVERTAKEN || story->state == CLUB_LIFE_AFTER_RENAMED;
    bool moved = story->act == CLUB_LIFE_AFTER_MOVED || (overtaken && looks);
    return !moved || club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 0u || club_life_advice_names(CLUB_LIFE_THIS_WEEK);
}

static uint32_t after_end(const club_life_after_case *story, bool last_first) {
    uint32_t faults = 0;
    if (!club_life_advice_follow_all(AFTER_STEPS, last_first)) faults |= CLUB_LIFE_AFTER_ADVICE_FAILS;
    if (!club_life_twins_restart() || !club_life_pass(AFTER_LONG_S)) return faults | CLUB_LIFE_AFTER_NOT_REACHED;
    if (club_life_twins_online(CLUB_LIFE_THIS_WEEK) != after_expected(story)) faults |= CLUB_LIFE_AFTER_WRONG_COUNT;
    if (club_life_twins_online(CLUB_LIFE_LAST_WEEK) != 1u) faults |= CLUB_LIFE_AFTER_TWIN_TOUCHED;
    return faults | after_judge(story);
}

uint32_t club_life_after_run(const club_life_after_case *story, bool last_first) {
    uint32_t faults;
    after_text = NULL;
    after_was_refused = false;
    if (!club_life_twins_open(story->channel) || !club_life_twins_last_week() || !after_bring(story->state)) {
        return CLUB_LIFE_AFTER_NOT_REACHED;
    }
    if (!after_do(story)) return CLUB_LIFE_AFTER_NOT_ACTED;
    if (!club_life_pass(AFTER_SETTLE_S) || !club_life_twins_restart() || !club_life_pass(AFTER_LONG_S)) {
        return CLUB_LIFE_AFTER_NOT_REACHED;
    }
    faults = after_judge(story);
    if (!after_is_told(story)) faults |= CLUB_LIFE_AFTER_NOT_TOLD;
    return faults | after_end(story, last_first);
}
