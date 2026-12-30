#include "apps/club/app/tests/club_life_pairs.h"

#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"

enum { PAIRS_TURN_S = 5, PAIRS_TURNS = 60, PAIRS_LONG_S = 2700, PAIRS_STEPS = 6, PAIRS_HOURS = 40, PAIRS_START_HOUR = 20, PAIRS_LEAD_S = 180,
       PAIRS_ARGUMENTS = 128 };

static const char pairs_first_text[] = "Person wrote Band 02";
static const char pairs_last_text[] = "Last word Band 02";
static const char pairs_by_hand[] = "By hand";
static const char *const pairs_numbers[] = {
    [CLUB_LIFE_TWINS_GOOGLE] = ",\"message\":\"live3\"",
    [CLUB_LIFE_TWINS_FACEBOOK] = ",\"message\":\"300003_9003\"",
    [CLUB_LIFE_TWINS_TELEGRAM] = ",\"message\":\"44\"",
};
static const char *pairs_text;
static bool pairs_online;
static bool pairs_has_hand;
static bool pairs_said_no;
static uint32_t pairs_moves;
static bool pairs_is_renamed;
static bool pairs_is_over;

static void pairs_rename(char *text) {
    char *place = strstr(text, "Band 02");
    if (place != NULL) memcpy(place, pairs_by_hand, sizeof pairs_by_hand - 1u);
}

static void pairs_write_by_hand(uint8_t channel) {
    if (channel == CLUB_LIFE_TWINS_TELEGRAM) {
        club_life_telegram.asked[club_life_telegram.sends] = club_life_telegram.asked[club_life_telegram.sends - 1u];
        pairs_rename(club_life_telegram.asked[club_life_telegram.sends].body);
        club_life_telegram.sends++;
    } else if (channel == CLUB_LIFE_TWINS_GOOGLE) {
        club_life_google.made[club_life_google.posts] = club_life_google.made[club_life_google.posts - 1u];
        pairs_rename(club_life_google.made[club_life_google.posts].body);
        club_life_google.posts++;
    } else {
        club_life_facebook.made[club_life_facebook.posts] = club_life_facebook.made[club_life_facebook.posts - 1u];
        pairs_rename(club_life_facebook.made[club_life_facebook.posts].text);
        club_life_facebook.posts++;
    }
}

static bool pairs_until_called(uint32_t before) {
    for (uint32_t turn = 0; turn < PAIRS_TURNS; turn++) {
        if (club_life_change.calls > before) return club_life_pass(PAIRS_TURN_S);
        if (!club_life_pass(PAIRS_TURN_S)) return false;
    }
    return false;
}

bool club_life_pairs_typed(uint8_t channel) {
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_change.next = CLUB_LIFE_CHANGE_LOST;
    if (!club_life_twins_plan(CLUB_LIFE_THIS_WEEK) || !club_life_pass(PAIRS_LONG_S)) return false;
    club_life_twins_well();
    pairs_write_by_hand(channel);
    pairs_has_hand = true;
    pairs_online = true;
    return club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", pairs_numbers[channel]);
}

static bool pairs_send(void) {
    char post[CLUB_LIFE_POST_CHARS];
    if (!club_life_twins_id(CLUB_LIFE_THIS_WEEK, post)) return false;
    if (!club_life_approve(post) && pairs_online) return false;
    if (!pairs_online && !club_life_twins_now(CLUB_LIFE_THIS_WEEK)) return false;
    pairs_online = true;
    return true;
}

static bool pairs_withdraw(void) {
    char post[CLUB_LIFE_POST_CHARS];
    if (!club_life_twins_id(CLUB_LIFE_THIS_WEEK, post) || !club_life_withdraw(post)) return false;
    pairs_text = NULL;
    pairs_online = false;
    return true;
}

static bool pairs_again(const char *text) {
    if (!pairs_withdraw() || !club_life_pass(CLUB_LIFE_TWINS_MINUTE_S)) return false;
    if (!club_life_twins_edit(CLUB_LIFE_THIS_WEEK, text) || !club_life_twins_now(CLUB_LIFE_THIS_WEEK)) return false;
    pairs_text = text;
    pairs_online = true;
    return true;
}

static bool pairs_edit(const char *text) {
    bool done = club_life_twins_edit(CLUB_LIFE_THIS_WEEK, text);
    if (!done && pairs_has_hand && strstr(club_life_reply(), "Or, for a new post, call withdraw") != NULL) return pairs_again(text);
    if (done && !pairs_online) done = club_life_twins_now(CLUB_LIFE_THIS_WEEK);
    if (!done) return false;
    pairs_text = text;
    pairs_online = true;
    return true;
}

static bool pairs_move(void) {
    pairs_moves++;
    return club_life_twins_move(CLUB_LIFE_THIS_WEEK);
}

static bool pairs_do(club_life_pairs_act act, const char *text) {
    if (act == CLUB_LIFE_PAIRS_SEND) return pairs_send();
    if (act == CLUB_LIFE_PAIRS_EDIT) return pairs_edit(text);
    if (act == CLUB_LIFE_PAIRS_WITHDRAW) return pairs_withdraw();
    if (act == CLUB_LIFE_PAIRS_MOVE) return pairs_move();
    pairs_is_renamed = true;
    return club_life_twins_rename(CLUB_LIFE_THIS_WEEK);
}

static bool pairs_look(uint8_t channel) {
    uint32_t before = club_life_twins_looks();
    if (!club_life_twins_quiet(CLUB_LIFE_DAY_S) || !club_life_pass(PAIRS_LONG_S)) return false;
    return channel == CLUB_LIFE_TWINS_TELEGRAM || club_life_twins_looks() > before;
}

static bool pairs_is_event(club_life_pairs_act act) {
    return act == CLUB_LIFE_PAIRS_MOVE || act == CLUB_LIFE_PAIRS_RENAME;
}

static bool pairs_live(club_life_pairs_act first) {
    if (first == CLUB_LIFE_PAIRS_SEND) return true;
    return pairs_send() && club_life_pass(CLUB_LIFE_TWINS_SOON_S) && (first != CLUB_LIFE_PAIRS_EDIT || pairs_move());
}

static bool pairs_event_goes_out(const club_life_pairs_case *story, uint32_t before) {
    if (!club_life_pass(CLUB_LIFE_TWINS_MINUTE_S)) return false;
    return story->gap == CLUB_LIFE_PAIRS_AT_ONCE || (pairs_send() && pairs_until_called(before));
}

static bool pairs_reject(void) {
    char post[CLUB_LIFE_POST_CHARS];
    char arguments[PAIRS_ARGUMENTS];
    if (!club_life_twins_draft(CLUB_LIFE_THIS_WEEK, pairs_first_text) || !club_life_twins_id(CLUB_LIFE_THIS_WEEK, post)) return false;
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"reject\",\"post_id\":\"%s\"", post);
    return club_life_call("posting", arguments) && club_life_pass(PAIRS_LONG_S);
}

static bool pairs_first(const club_life_pairs_case *story) {
    uint32_t before;
    if (story->first == CLUB_LIFE_PAIRS_TYPED) return club_life_pairs_typed(story->channel);
    if (!pairs_live(story->first)) return false;
    if (story->first == CLUB_LIFE_PAIRS_REJECTED) return pairs_reject();
    before = club_life_change.calls;
    club_life_change.next = story->gap == CLUB_LIFE_PAIRS_AT_ONCE ? CLUB_LIFE_CHANGE_WELL : CLUB_LIFE_CHANGE_LOST;
    if (!pairs_do(story->first, pairs_first_text)) return false;
    return pairs_is_event(story->first) ? pairs_event_goes_out(story, before) : pairs_until_called(before);
}

static bool pairs_wait(club_life_pairs_clock clock) {
    if (clock == CLUB_LIFE_PAIRS_BEFORE) return true;
    pairs_is_over = clock == CLUB_LIFE_PAIRS_OVER;
    if (pairs_is_over) return club_life_begun_go_to(CLUB_LIFE_BEGUN_OVER_S);
    return club_life_begun_go_to(clock == CLUB_LIFE_PAIRS_ACROSS ? -PAIRS_LEAD_S : (int32_t)CLUB_LIFE_BEGUN_AFTER_S);
}

static bool pairs_is_left_alone(const char *row) {
    return strstr(row, "othing to do") != NULL;
}

static bool pairs_nothing_is_true(void) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    uint32_t alone = 0;
    uint32_t steps = 0;
    for (uint32_t index = 0; club_life_advice_row(index, row); index++) {
        if (pairs_is_left_alone(row)) alone++;
        else steps++;
    }
    if (alone == 0u) return true;
    return steps == 0u && !(pairs_is_renamed && club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
}

static bool pairs_one_step(void) {
    static char row[CLUB_LIFE_ADVICE_BYTES];
    static char waits[CLUB_LIFE_ADVICE_BYTES];
    waits[0] = '\0';
    for (uint32_t index = 0; club_life_advice_row(index, row); index++) {
        if (pairs_is_left_alone(row)) continue;
        if (strstr(row, "kind=pub_wait ") == NULL) return club_life_advice_follow(row);
        if (waits[0] == '\0') memcpy(waits, row, sizeof waits);
    }
    return waits[0] == '\0' || club_life_advice_follow(waits);
}

static bool pairs_second(const club_life_pairs_case *story, club_life_pairs_seen *seen) {
    uint32_t before = club_life_change.calls;
    club_life_change.next = story->answer;
    if (!pairs_do(story->second, pairs_last_text)) {
        seen->simple_refused = true;
        (void)fprintf(stderr, "simple says no: %.420s\n", club_life_reply());
    }
    club_life_advice_wants(pairs_online);
    if (!pairs_until_called(before) && club_life_advice_open() > 0u) {
        if (!pairs_nothing_is_true()) pairs_said_no = true;
        if (!pairs_one_step()) pairs_said_no = true;
        if (!pairs_until_called(before) && club_life_change.calls > before) pairs_said_no = true;
    }
    seen->no_call = club_life_change.calls == before;
    club_life_change.next = CLUB_LIFE_CHANGE_WELL;
    return club_life_pass(PAIRS_LONG_S) && !(seen->simple_refused && story->second == CLUB_LIFE_PAIRS_WITHDRAW);
}

static bool pairs_is_known(void) {
    if (club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 0u || club_life_advice_names(CLUB_LIFE_THIS_WEEK)) return true;
    return pairs_online && club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live");
}

static bool pairs_text_is_kept(void) {
    char post[CLUB_LIFE_POST_CHARS];
    if (pairs_text == NULL || club_life_twins_text(pairs_text) > 0u || club_life_advice_names(CLUB_LIFE_THIS_WEEK)) return true;
    if (!club_life_twins_show(CLUB_LIFE_THIS_WEEK, pairs_text) || !club_life_twins_id(CLUB_LIFE_THIS_WEEK, post)) return false;
    return club_life_told("\"action\":\"waiting\"", post);
}

static bool pairs_time_is_right(void) {
    char hours[PAIRS_HOURS];
    (void)snprintf(hours, sizeof hours, "\"startTime\":{\"hours\":%u,", (unsigned)(PAIRS_START_HOUR + pairs_moves));
    for (uint32_t index = 1; index < club_life_google.posts && index < CLUB_LIFE_GOOGLE_POSTS; index++) {
        const club_life_google_post *made = &club_life_google.made[index];
        bool is_ours = strstr(made->body, "Band 02") != NULL;
        if (!made->gone && is_ours && strstr(made->body, hours) == NULL) return false;
    }
    return true;
}

static uint32_t pairs_judge_others(void) {
    uint32_t faults = 0;
    if (club_life_twins_online(CLUB_LIFE_LAST_WEEK) != 1u) faults |= CLUB_LIFE_PAIRS_TWIN_TOUCHED;
    if (pairs_has_hand && club_life_twins_text(pairs_by_hand) != 1u) faults |= CLUB_LIFE_PAIRS_HAND_TOUCHED;
    return faults;
}

static uint32_t pairs_judge_event(void) {
    uint32_t faults = 0;
    if (pairs_is_over || club_life_advice_names(CLUB_LIFE_THIS_WEEK)) return faults;
    if (!pairs_time_is_right()) faults |= CLUB_LIFE_PAIRS_OLD_TIME;
    if (pairs_is_renamed && club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK)) faults |= CLUB_LIFE_PAIRS_OLD_TITLE;
    return faults;
}

static uint32_t pairs_judge(void) {
    uint32_t faults = pairs_judge_others() | pairs_judge_event();
    uint32_t online = club_life_twins_online(CLUB_LIFE_THIS_WEEK);
    if (!pairs_is_known()) faults |= CLUB_LIFE_PAIRS_UNKNOWN_MESSAGE;
    if (!pairs_text_is_kept()) faults |= CLUB_LIFE_PAIRS_TEXT_LOST;
    if (online > 1u && !club_life_advice_names(CLUB_LIFE_THIS_WEEK)) faults |= CLUB_LIFE_PAIRS_TOO_MANY;
    return faults;
}

static void pairs_not_sent_in_time(void) {
    if (club_life_wall() < club_life_twins_start(CLUB_LIFE_THIS_WEEK) || club_life_twins_online(CLUB_LIFE_THIS_WEEK) != 0u) return;
    if (!club_life_told("\"action\":\"alerts\"", "reason=the event has already begun")) {
        if (!club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state: failed")) return;
    }
    pairs_online = false;
    pairs_text = NULL;
}

static uint32_t pairs_end(void) {
    uint32_t faults = 0;
    club_life_advice_wants(pairs_online);
    if (!club_life_advice_follow_all(PAIRS_STEPS, false)) faults |= CLUB_LIFE_PAIRS_ADVICE_FAILS;
    if (!club_life_pass(PAIRS_LONG_S)) return faults | CLUB_LIFE_PAIRS_NOT_REACHED;
    if (club_life_advice_left() != 0u) faults |= CLUB_LIFE_PAIRS_STILL_OPEN;
    if (!pairs_nothing_is_true()) faults |= CLUB_LIFE_PAIRS_ADVICE_FAILS;
    pairs_not_sent_in_time();
    if (club_life_twins_online(CLUB_LIFE_THIS_WEEK) != (pairs_online ? 1u : 0u)) faults |= CLUB_LIFE_PAIRS_WRONG_COUNT;
    return faults | pairs_judge();
}

static void pairs_clear(void) {
    pairs_text = NULL;
    pairs_online = false;
    pairs_has_hand = false;
    pairs_said_no = false;
    pairs_moves = 0;
    pairs_is_renamed = false;
    pairs_is_over = false;
    club_life_advice_wants(false);
}

club_life_pairs_seen club_life_pairs_run(const club_life_pairs_case *story) {
    club_life_pairs_seen seen = {0};
    pairs_clear();
    if (!club_life_twins_open(story->channel) || !club_life_twins_last_week() || !pairs_first(story)) {
        seen.faults = CLUB_LIFE_PAIRS_NOT_REACHED;
        return seen;
    }
    if (story->gap == CLUB_LIFE_PAIRS_LOOK && !pairs_look(story->channel)) seen.faults |= CLUB_LIFE_PAIRS_NO_LOOK;
    if (!pairs_wait(story->clock)) seen.faults |= CLUB_LIFE_PAIRS_NOT_REACHED;
    if (!pairs_second(story, &seen)) seen.faults |= CLUB_LIFE_PAIRS_NOT_ACTED;
    pairs_not_sent_in_time();
    seen.faults |= pairs_judge();
    seen.faults |= pairs_end();
    if (pairs_said_no) seen.faults |= CLUB_LIFE_PAIRS_ADVICE_FAILS;
    return seen;
}

uint32_t club_life_pairs_play(uint8_t channel, const club_life_pairs_set *set) {
    static const char *const names[] = {"well", "refused", "done, unheard", "not done, unheard"};
    static const club_life_change_answer answers[] = {CLUB_LIFE_CHANGE_WELL, CLUB_LIFE_CHANGE_REFUSED, CLUB_LIFE_CHANGE_LOST,
                                                      CLUB_LIFE_CHANGE_SILENT};
    uint32_t faults = 0;
    for (uint32_t answer = 0; answer < CLUB_LIFE_CHANGE_ANSWERS; answer++) {
        club_life_pairs_case story = {.first = set->first, .gap = set->gap, .second = set->second, .channel = channel};
        club_life_pairs_seen seen;
        if ((set->answers & (1u << answer)) == 0u) continue;
        story.answer = answers[answer];
        seen = club_life_pairs_run(&story);
        if (seen.no_call && !set->calls_nothing) seen.faults |= CLUB_LIFE_PAIRS_NO_CALL;
        if (seen.faults != 0u) (void)fprintf(stderr, "answer %s: faults %u\n", names[answer], (unsigned)seen.faults);
        faults |= seen.faults;
    }
    return faults;
}
